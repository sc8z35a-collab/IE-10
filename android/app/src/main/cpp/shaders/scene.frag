#version 460

layout(location = 0) in vec3 vWorldPos;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vColorAo;
layout(location = 3) in vec4 vPbr;
layout(location = 4) in vec4 vShadowCoord;
layout(location = 5) in vec3 vLocalPos;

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
  vec4 ep2EnvParams;
  vec4 pointLightsPos[16];
  vec4 pointLightsCol[16];
} ubo;

layout(set = 0, binding = 1) uniform sampler3D uVxgiVolume;
layout(set = 0, binding = 2) uniform sampler2DShadow uShadowMap;

layout(push_constant) uniform MeshPush {
  mat4 model;
  vec4 tintEmissive; // rgb = dynamic tint/glow boost, w = alpha / emissive override
} pc;

layout(location = 0) out vec4 outHdrColor;

const float PI = 3.14159265359;

// 9-tap rotated Poisson PCF soft shadow sampling
const vec2 POISSON_9[9] = vec2[](
  vec2( 0.0000,  0.0000),
  vec2(-0.6134,  0.6175),
  vec2( 0.7519,  0.4533),
  vec2(-0.8226, -0.3125),
  vec2( 0.3418, -0.8421),
  vec2(-0.2412, -0.5210),
  vec2( 0.2145,  0.4912),
  vec2( 0.8712, -0.1422),
  vec2(-0.1180,  0.8920)
);

float sampleShadowPCF(vec4 sc, vec3 worldPos) {
  vec3 proj = sc.xyz / max(sc.w, 0.0001);
  vec2 uv = proj.xy * 0.5 + 0.5;
  if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || proj.z <= 0.0 || proj.z >= 1.0) {
    return 1.0;
  }
  float angle = fract(sin(dot(floor(worldPos.xz * 20.0), vec2(12.9898, 78.233))) * 43758.5453) * 6.283185;
  float ca = cos(angle);
  float sa = sin(angle);
  mat2 rot = mat2(ca, -sa, sa, ca);
  vec2 texel = vec2(1.0 / 2048.0) * 1.85;
  float bias = 0.0014;
  float sum = 0.0;
  for (int i = 0; i < 9; ++i) {
    vec2 ofs = rot * POISSON_9[i] * texel;
    sum += texture(uShadowMap, vec3(uv + ofs, proj.z - bias));
  }
  return sum / 9.0;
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

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
  return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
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
  vec3 F = fresnelSchlick(HdotV, F0);

  vec3 spec = (D * G * F) / max(4.0 * NdotV * NdotL, 0.001);
  vec3 kD = (vec3(1.0) - F) * (1.0 - metal);
  return (kD * albedo / PI + spec) * lightRad * NdotL;
}

// Sample 32x16x32 GPU-computed 3D VXGI Radiance Volume with hemisphere normal offset
vec3 sampleVXGI(vec3 worldPos, vec3 N) {
  vec3 samplePos = worldPos + N * 0.65;
  vec3 uvw = (samplePos - vec3(-28.0, 0.0, -28.0)) / vec3(56.0, 24.0, 56.0);
  vec3 clamped = clamp(uvw, vec3(0.01), vec3(0.99));
  float inBounds = step(0.0, uvw.x) * step(uvw.x, 1.0)
                 * step(0.0, uvw.y) * step(uvw.y, 1.0)
                 * step(0.0, uvw.z) * step(uvw.z, 1.0);
  vec3 bounce = texture(uVxgiVolume, clamped).rgb;
  return bounce * mix(0.28, 1.0, inBounds);
}

void main() {
  float t = ubo.cameraPos.w;
  vec3 N = normalize(vNormal);
  vec3 V = normalize(ubo.cameraPos.xyz - vWorldPos);
  vec3 albedo = vColorAo.rgb;
  float ao = vColorAo.a;
  float rough = clamp(vPbr.x, 0.08, 0.96);
  float metal = clamp(vPbr.y, 0.0, 1.0);
  float emissive = vPbr.z;
  int matFlag = int(vPbr.w + 0.5);

  // Flowing mountain stream procedural water ripple & shimmer (matFlag == 2)
  float alpha = 1.0;
  if (matFlag == 2) {
    float wave1 = sin(vWorldPos.x * 2.2 - t * 3.8 + vWorldPos.z * 1.4);
    float wave2 = cos(vWorldPos.x * 3.7 - t * 5.2 - vWorldPos.z * 2.6);
    N = normalize(vec3(wave1 * 0.14, 1.0, wave2 * 0.12));
    float foam = smoothstep(0.62, 0.95, wave1 * 0.5 + wave2 * 0.5);
    albedo = mix(albedo, vec3(0.75, 0.90, 0.96), foam * 0.35);
    rough = 0.12;
    metal = 0.45;
    alpha = 0.86;
  } else if (matFlag == 1) {
    alpha = clamp(pc.tintEmissive.w, 0.15, 0.92);
  } else if (matFlag == 3) {
    // Glowing Act IV courtyard molten magma fissures
    float r = length(vWorldPos.xz);
    float ang = atan(vWorldPos.z, vWorldPos.x);
    float crack = abs(sin(ang * 7.0 + sin(r * 0.9) * 1.4));
    float vein = smoothstep(0.16, 0.02, crack) * exp(-r * 0.11);
    float core = exp(-r * r * 0.032);
    float lava = clamp(vein * 1.2 + core * 0.85, 0.0, 1.5) * ubo.skyHorizonColor.w;
    if (lava < 0.02) discard;
    vec3 col = mix(vec3(2.2, 0.28, 0.04), vec3(3.1, 1.5, 0.35), clamp(core + 0.25 * sin(t * 6.0 + r), 0.0, 1.0));
    outHdrColor = vec4(col * lava, clamp(lava, 0.0, 0.95));
    return;
  }

  // Subtle procedural micro-voxel grain & crisp facet edge variation
  vec3 microGrid = fract(vWorldPos * 3.5);
  float edgeDist = min(min(microGrid.x, 1.0 - microGrid.x), min(min(microGrid.y, 1.0 - microGrid.y), min(microGrid.z, 1.0 - microGrid.z)));
  float microGrain = fract(sin(dot(floor(vWorldPos * 16.0), vec3(12.9898, 78.233, 37.719))) * 43758.5453);
  rough = clamp(rough + (microGrain - 0.5) * 0.08, 0.08, 0.96);
  float bevelSheen = mix(0.95, 1.06, smoothstep(0.0, 0.08, edgeDist));
  albedo *= bevelSheen;

  // Emissive Stand cores, eyes, lantern flames, shrine shoji (selective HDR bloom!)
  if (emissive > 0.05) {
    vec3 boost = pc.tintEmissive.rgb;
    float eScale = max(0.2, pc.tintEmissive.w);
    vec3 hdrEmissive = albedo * boost * (emissive * eScale);
    // Keep subtle fog attenuation on distant glowing lanterns
    float distE = length(ubo.cameraPos.xyz - vWorldPos);
    float fogF = exp(-pow(distE * ubo.fogColorDensity.w * 0.65, 2.0));
    outHdrColor = vec4(mix(ubo.fogColorDensity.rgb, hdrEmissive, fogF), alpha);
    return;
  }

  vec3 F0 = mix(vec3(0.04), albedo, metal);
  vec3 Lo = vec3(0.0);

  // 1. Primary Shadow-Casting Directional Sun
  vec3 sunL = normalize(ubo.sunDirIntensity.xyz);
  float shadow = sampleShadowPCF(vShadowCoord, vWorldPos);
  vec3 sunRad = ubo.sunColorPhase.rgb * (ubo.sunDirIntensity.w * (0.14 + 0.86 * shadow));
  Lo += evalCookTorrance(N, V, sunL, sunRad, albedo, rough, metal, F0);

  // 2. Dramatic Anime Counter-Rim Light (separates dark coats/hair crisply!)
  vec3 rimL = normalize(vec3(-0.62, 0.52, -0.58));
  float rimNdotL = max(dot(N, rimL), 0.0);
  float fresnelRim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
  Lo += ubo.rimColorInt.rgb * ubo.rimColorInt.w * (albedo * rimNdotL * 0.42 + fresnelRim * 0.36);

  // 3. Storm / Apocalypse Lightning Flash Directional Burst
  if (ubo.gradeParams1.w > 0.02) {
    vec3 boltL = normalize(vec3(-0.3, 0.92, 0.25));
    Lo += evalCookTorrance(N, V, boltL, vec3(0.78, 0.88, 1.0) * (ubo.gradeParams1.w * 2.8), albedo, rough, metal, F0);
  }

  // 4. Eight Dynamic Real-Time Point Lights (4 Flickering Stone Lanterns + 4 Battle/Stand Lights!)
  for (int i = 0; i < 8; ++i) {
    float intensity = ubo.pointLightsCol[i].w;
    if (intensity <= 0.01) continue;
    vec3 toL = ubo.pointLightsPos[i].xyz - vWorldPos;
    float distSq = dot(toL, toL);
    float range = max(1.0, ubo.pointLightsPos[i].w);
    if (distSq > range * range) continue;
    float dist = sqrt(distSq);
    vec3 L = toL / max(dist, 0.001);
    float atten = pow(clamp(1.0 - dist / range, 0.0, 1.0), 1.8) / (1.0 + distSq * 0.14);
    Lo += evalCookTorrance(N, V, L, ubo.pointLightsCol[i].rgb * (intensity * atten), albedo, rough, metal, F0);
  }

  // 5. Real-Time 3D VXGI Indirect Lighting + Hemisphere Sky/Ground Ambient + Specular IBL Approx
  vec3 vxgiBounce = sampleVXGI(vWorldPos, N);
  float hemi = N.y * 0.5 + 0.5;
  vec3 skyAmb = mix(ubo.fogColorDensity.rgb * 0.55, ubo.ambientColorInt.rgb, hemi) * (ubo.ambientColorInt.w * 0.46);
  vec3 indirectDiffuse = (skyAmb + vxgiBounce * 0.85) * albedo * (1.0 - metal * 0.65) * ao;

  // Analytic metallic environment reflection for Stands, armor, water, golden accents
  vec3 R = reflect(-V, N);
  vec3 envSpec = mix(ubo.skyHorizonColor.rgb * 0.5, ubo.skyTopColor.rgb * 0.9, clamp(R.y * 0.5 + 0.5, 0.0, 1.0)) + vxgiBounce * 0.45;
  vec3 Fenv = fresnelSchlick(max(dot(N, V), 0.0), F0);
  vec3 indirectSpec = envSpec * Fenv * (1.0 - rough * 0.72) * ao * 0.55;

  vec3 color = indirectDiffuse + indirectSpec + Lo * (0.28 + 0.72 * ao);

  // 6. Exponential Atmospheric Depth Fog with Sun In-Scattering
  float distCam = length(ubo.cameraPos.xyz - vWorldPos);
  float fogAmt = 1.0 - exp(-pow(distCam * ubo.fogColorDensity.w, 2.0));
  float sunScatter = pow(max(dot(-V, sunL), 0.0), 6.0) * 0.28;
  vec3 fogCol = ubo.fogColorDensity.rgb + ubo.sunColorPhase.rgb * sunScatter;
  color = mix(color, fogCol, clamp(fogAmt, 0.0, 0.92));

  outHdrColor = vec4(max(color, vec3(0.0)), alpha);
}
