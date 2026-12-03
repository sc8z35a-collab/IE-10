#version 460

layout(location = 0) in vec3 vWorldPos;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vTangent;
layout(location = 3) in vec2 vUv;
layout(location = 4) in vec4 vColorAo;
layout(location = 5) in vec4 vPbr; // x=matLayer, y=roughMul, z=metalMul, w=emissive
layout(location = 6) in vec4 vShadowCoord;

layout(std140, set = 0, binding = 0) uniform FrameUBO {
  mat4 viewProj;
  mat4 invViewProj;
  mat4 lightViewProj;
  vec4 cameraPos;
  vec4 sunDirIntensity;
  vec4 sunColorPhase;
  vec4 skyTopColor;
  vec4 skyHorizonColor;
  vec4 fogColorDensity;
  vec4 ambientColorInt;
  vec4 rimColorInt;
  vec4 gradeParams0;
  vec4 gradeParams1;
  vec4 dofParams;
  vec4 screenParams;
  vec4 shockParams;
  vec4 ep2EnvParams; // x=wetness, y=skyMode, z=rainIntensity, w=cutFade
  vec4 pointLightsPos[16];
  vec4 pointLightsCol[16];
} ubo;

layout(set = 0, binding = 1) uniform sampler3D uVxgiVolume;
layout(set = 0, binding = 2) uniform sampler2DShadow uShadowMap;
layout(set = 0, binding = 4) uniform sampler2DArray uPbrAlbedo;
layout(set = 0, binding = 5) uniform sampler2DArray uPbrNormal;
layout(set = 0, binding = 6) uniform sampler2DArray uPbrOrm;

layout(push_constant) uniform MeshPush {
  mat4 model;
  vec4 tintEmissive;
} pc;

layout(location = 0) out vec4 outHdrColor;

const float PI = 3.14159265359;

// 16-tap rotated Poisson disk for ultra-clean soft architectural & character shadows
const vec2 POISSON_16[16] = vec2[](
  vec2(-0.94201624, -0.39906216), vec2( 0.94558609, -0.76890725),
  vec2(-0.09418410, -0.92938870), vec2( 0.34495938,  0.29387760),
  vec2(-0.91588581,  0.45771432), vec2(-0.81544232, -0.87912464),
  vec2(-0.38277543,  0.27676845), vec2( 0.97484398,  0.75648379),
  vec2( 0.44323325, -0.97511554), vec2( 0.53742981, -0.47373420),
  vec2(-0.26496911, -0.41893023), vec2( 0.79197514,  0.19090188),
  vec2(-0.24188840,  0.99706507), vec2(-0.81409955,  0.91437590),
  vec2( 0.19984126,  0.78641367), vec2( 0.14383161, -0.14100790)
);

float sampleShadowPCF16(vec4 sc, vec3 worldPos) {
  vec3 proj = sc.xyz / max(sc.w, 0.0001);
  vec2 uv = proj.xy * 0.5 + 0.5;
  if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || proj.z <= 0.0 || proj.z >= 1.0) {
    return 1.0;
  }
  float angle = fract(sin(dot(floor(worldPos.xz * 24.0), vec2(12.9898, 78.233))) * 43758.5453) * 6.283185;
  float ca = cos(angle), sa = sin(angle);
  mat2 rot = mat2(ca, -sa, sa, ca);
  vec2 texel = vec2(1.0 / 2048.0) * 2.15;
  float bias = 0.0011;
  float sum = 0.0;
  for (int i = 0; i < 16; ++i) {
    sum += texture(uShadowMap, vec3(uv + (rot * POISSON_16[i]) * texel, proj.z - bias));
  }
  return sum / 16.0;
}

float distributionGGX(float NdotH, float rough) {
  float a = rough * rough;
  float a2 = a * a;
  float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
  return a2 / max(PI * denom * denom, 0.0001);
}

float geometrySchlickGGX(float NdotV, float rough) {
  float r = rough + 1.0;
  float k = (r * r) / 8.0;
  return NdotV / max(NdotV * (1.0 - k) + k, 0.0001);
}

vec3 fresnelSchlickRoughness(float cosTheta, vec3 F0, float rough) {
  return F0 + (max(vec3(1.0 - rough), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 evalCookTorrance(vec3 N, vec3 V, vec3 L, vec3 lightRad, vec3 albedo, float rough, float metal, vec3 F0) {
  float NdotL = max(dot(N, L), 0.0);
  if (NdotL <= 0.0001) return vec3(0.0);
  vec3 H = normalize(V + L);
  float NdotV = max(dot(N, V), 0.001);
  float NdotH = max(dot(N, H), 0.0);
  float HdotV = max(dot(H, V), 0.0);

  float D = distributionGGX(NdotH, rough);
  float G = geometrySchlickGGX(NdotV, rough) * geometrySchlickGGX(NdotL, rough);
  vec3 F = F0 + (1.0 - F0) * pow(clamp(1.0 - HdotV, 0.0, 1.0), 5.0);

  vec3 spec = (D * G * F) / max(4.0 * NdotV * NdotL, 0.001);
  vec3 kD = (vec3(1.0) - F) * (1.0 - metal);
  return (kD * albedo / PI + spec) * lightRad * NdotL;
}

vec3 sampleVXGI(vec3 worldPos, vec3 N) {
  vec3 samplePos = worldPos + N * 0.65;
  vec3 uvw = (samplePos - vec3(-28.0, -2.0, -28.0)) / vec3(56.0, 24.0, 56.0);
  vec3 clamped = clamp(uvw, vec3(0.01), vec3(0.99));
  float inBounds = step(0.0, uvw.x) * step(uvw.x, 1.0)
                 * step(0.0, uvw.y) * step(uvw.y, 1.0)
                 * step(0.0, uvw.z) * step(uvw.z, 1.0);
  return texture(uVxgiVolume, clamped).rgb * mix(0.32, 1.0, inBounds);
}

void main() {
  float t = ubo.cameraPos.w;
  float layer = clamp(floor(vPbr.x + 0.5), 0.0, 11.0);
  vec3 uv3 = vec3(vUv, layer);

  // Sample 512x512 Mipmapped Anisotropic PBR Material Arrays
  vec3 texAlbedo = texture(uPbrAlbedo, uv3).rgb;
  vec3 texNormal = texture(uPbrNormal, uv3).xyz * 2.0 - 1.0;
  vec4 texOrm    = texture(uPbrOrm,    uv3); // R=AO, G=Roughness, B=Metallic, A=EmissiveMask

  vec3 Ngeom = normalize(vNormal);
  vec3 T = normalize(vTangent.xyz);
  vec3 B = cross(Ngeom, T) * vTangent.w;
  vec3 N = normalize(T * texNormal.x + B * texNormal.y + Ngeom * texNormal.z);
  vec3 V = normalize(ubo.cameraPos.xyz - vWorldPos);

  vec3 albedo = vColorAo.rgb * texAlbedo * pc.tintEmissive.rgb;
  float ao    = clamp(vColorAo.a * texOrm.r, 0.18, 1.0);
  float rough = clamp(texOrm.g * vPbr.y, 0.05, 0.96);
  float metal = clamp(texOrm.b * vPbr.z, 0.0, 1.0);
  float emissive = vPbr.w;

  // Stage Wetness & Rain-Puddle Clearcoat Mirror Reflection on Upward Surfaces!
  float wetness = ubo.ep2EnvParams.x;
  float rainAmt = ubo.ep2EnvParams.z;
  float upMask = smoothstep(0.62, 0.95, Ngeom.y);
  float wetFactor = wetness * upMask;
  if (wetFactor > 0.05) {
    // Raindrop ripple perturbation on wet asphalt/concrete/dock decks
    if (rainAmt > 0.15) {
      float rip = sin(vWorldPos.x * 11.0 + t * 8.5) * cos(vWorldPos.z * 11.0 - t * 7.2);
      N = normalize(N + vec3(rip * 0.035 * rainAmt, 0.0, -rip * 0.035 * rainAmt));
    }
    albedo *= mix(1.0, 0.68, wetFactor); // Wet porous surfaces darken optically
    rough = mix(rough, 0.07, wetFactor * 0.85);
  }

  // Selective HDR Emissive Surfaces (neon signs, visors, molten foundry veins, orbital conduits)
  float emissiveTotal = emissive + texOrm.a * max(emissive, (layer == 5.0 || layer == 11.0) ? 1.85 : 0.0);
  if (emissiveTotal > 0.25 && (emissive > 0.45 || texOrm.a > 0.25)) {
    vec3 hdrEmiss = albedo * (emissiveTotal * max(0.45, pc.tintEmissive.w));
    float distE = length(ubo.cameraPos.xyz - vWorldPos);
    float fogF = exp(-pow(distE * ubo.fogColorDensity.w * 0.55, 2.0));
    outHdrColor = vec4(mix(ubo.fogColorDensity.rgb, hdrEmiss, fogF), clamp(pc.tintEmissive.w, 0.18, 1.0));
    return;
  }

  vec3 F0 = mix(vec3(0.04), albedo, metal);
  vec3 Lo = vec3(0.0);

  // 1. Primary Shadow-Casting Directional Sun / Moon with 16-Tap Rotated PCF Soft Shadows
  vec3 sunL = normalize(ubo.sunDirIntensity.xyz);
  float shadow = sampleShadowPCF16(vShadowCoord, vWorldPos);
  vec3 sunRad = ubo.sunColorPhase.rgb * (ubo.sunDirIntensity.w * (0.12 + 0.88 * shadow));
  Lo += evalCookTorrance(N, V, sunL, sunRad, albedo, rough, metal, F0);

  // 2. Sculptural Rim Backlight (crisp silhouette separation during hyper-speed clashes!)
  vec3 rimL = normalize(vec3(-sunL.x * 0.85, 0.48, -sunL.z * 0.85));
  float rimNdotL = max(dot(N, rimL), 0.0);
  float fresnelRim = pow(1.0 - max(dot(N, V), 0.0), 3.2);
  Lo += ubo.rimColorInt.rgb * ubo.rimColorInt.w * (albedo * rimNdotL * 0.34 + fresnelRim * 0.38);

  // 3. Storm Lightning Directional Burst
  if (ubo.gradeParams1.w > 0.02) {
    vec3 boltL = normalize(vec3(-0.28, 0.92, 0.26));
    Lo += evalCookTorrance(N, V, boltL, vec3(0.76, 0.88, 1.0) * (ubo.gradeParams1.w * 3.2), albedo, rough, metal, F0);
  }

  // 4. Sixteen Real-Time Dynamic Point Lights (Neon Signs, Sparks, Molten Steel, Clashes, Beacons!)
  for (int i = 0; i < 16; ++i) {
    float intensity = ubo.pointLightsCol[i].w;
    if (intensity <= 0.01) continue;
    vec3 toL = ubo.pointLightsPos[i].xyz - vWorldPos;
    float distSq = dot(toL, toL);
    float range = max(1.0, ubo.pointLightsPos[i].w);
    if (distSq > range * range) continue;
    float dist = sqrt(distSq);
    vec3 L = toL / max(dist, 0.001);
    float atten = pow(clamp(1.0 - dist / range, 0.0, 1.0), 1.75) / (1.0 + distSq * 0.11);
    Lo += evalCookTorrance(N, V, L, ubo.pointLightsCol[i].rgb * (intensity * atten), albedo, rough, metal, F0);
  }

  // 5. Real-Time 3D VXGI Indirect Color Bleeding + Multi-Layer Specular IBL + Wet Clearcoat
  vec3 vxgiBounce = sampleVXGI(vWorldPos, N);
  float hemi = N.y * 0.5 + 0.5;
  vec3 skyAmb = mix(ubo.fogColorDensity.rgb * 0.52, ubo.ambientColorInt.rgb, hemi) * (ubo.ambientColorInt.w * 0.44);
  vec3 indirectDiffuse = (skyAmb + vxgiBounce * 0.92) * albedo * (1.0 - metal * 0.72) * ao;

  vec3 R = reflect(-V, N);
  float rUp = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);
  vec3 envSpec = mix(ubo.skyHorizonColor.rgb * 0.75, ubo.skyTopColor.rgb * 1.15, pow(rUp, 0.65))
               + ubo.sunColorPhase.rgb * (pow(max(dot(R, sunL), 0.0), mix(180.0, 12.0, rough)) * 0.75)
               + vxgiBounce * (0.65 + wetFactor * 0.95);
  vec3 Fenv = fresnelSchlickRoughness(max(dot(N, V), 0.0), F0, rough);
  vec3 indirectSpec = envSpec * Fenv * (1.0 - rough * 0.78) * ao * (0.72 + wetFactor * 0.85);

  vec3 color = indirectDiffuse + indirectSpec + Lo * (0.24 + 0.76 * ao);

  // Subtle translucent glass fresnel tint & alpha modulation
  float alpha = 1.0;
  if (layer == 3.0 && pc.tintEmissive.w < 0.95) {
    float fres = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    alpha = clamp(pc.tintEmissive.w + fres * 0.35, 0.22, 0.94);
    color += envSpec * fres * 0.65;
  }

  // 6. Height-Aware Exponential Atmospheric Fog + Mie Forward Scattering
  float distCam = length(ubo.cameraPos.xyz - vWorldPos);
  float heightFalloff = exp(-max(0.0, vWorldPos.y) * 0.045);
  float fogAmt = 1.0 - exp(-pow(distCam * ubo.fogColorDensity.w * (0.75 + 0.35 * heightFalloff), 1.85));
  float sunScatter = pow(max(dot(-V, sunL), 0.0), 5.0) * 0.34;
  vec3 fogCol = ubo.fogColorDensity.rgb + ubo.sunColorPhase.rgb * sunScatter;
  color = mix(color, fogCol, clamp(fogAmt, 0.0, 0.90));

  outHdrColor = vec4(max(color, vec3(0.0)), alpha);
}
