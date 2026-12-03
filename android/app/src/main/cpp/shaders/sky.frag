#version 460

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outHdrColor;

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

float hash21(vec2 p) {
  p = fract(p * vec2(123.34, 456.21));
  p += dot(p, p + 45.32);
  return fract(p.x * p.y);
}

float noise2(vec2 p) {
  vec2 i = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(
    mix(hash21(i), hash21(i + vec2(1.0, 0.0)), f.x),
    mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), f.x),
    f.y
  );
}

float fbm(vec2 p) {
  float v = 0.0;
  float a = 0.5;
  for (int i = 0; i < 4; ++i) {
    v += a * noise2(p);
    p *= 2.03;
    a *= 0.5;
  }
  return v;
}

void main() {
  vec2 ndc = vUv * 2.0 - 1.0;
  vec4 worldFar = ubo.invViewProj * vec4(ndc, 1.0, 1.0);
  vec3 dir = normalize(worldFar.xyz / worldFar.w - ubo.cameraPos.xyz);

  float skyMode = ubo.ep2EnvParams.y;
  float h = clamp(dir.y, -0.35, 1.0);
  vec3 skyCol = mix(ubo.skyHorizonColor.rgb, ubo.skyTopColor.rgb, pow(clamp(h, 0.0, 1.0), 0.52));
  if (h < 0.0) {
    skyCol = mix(ubo.skyHorizonColor.rgb, ubo.fogColorDensity.rgb * 0.65, clamp(-h * 4.5, 0.0, 1.0));
  }

  float t = ubo.cameraPos.w;
  if (skyMode > 10.5 && skyMode < 11.5) {
    // Stage 11: Stratosphere Orbital Elevator — Deep Space Stars + Glowing Curved Blue Earth Limb!
    float earthLimb = exp(-pow((dir.y + 0.04) * 9.5, 2.0));
    skyCol += vec3(0.22, 0.68, 1.45) * earthLimb * 0.95;
    if (dir.y > 0.08) {
      vec2 starCell = floor(dir.xz / max(dir.y, 0.12) * 42.0);
      float star = step(0.992, hash21(starCell));
      skyCol += vec3(0.92, 0.96, 1.0) * (star * smoothstep(0.08, 0.45, dir.y) * 1.45);
    }
    if (dir.y < -0.02) {
      vec2 cloudSea = dir.xz / max(-dir.y + 0.2, 0.15) * 1.6 + vec2(t * 0.012, 0.0);
      float c = fbm(cloudSea);
      skyCol = mix(vec3(0.06, 0.24, 0.56), vec3(0.75, 0.88, 1.0), smoothstep(0.40, 0.78, c) * 0.65);
    }
  } else if (dir.y > 0.02) {
    // Dramatic layered clouds reacting to story time & storm/apocalypse phase
    vec2 cloudUv = dir.xz / (dir.y + 0.18) * 1.45 + vec2(t * 0.024, t * 0.012);
    float c = fbm(cloudUv);
    float cloudMask = smoothstep(0.40, 0.78, c) * smoothstep(0.02, 0.25, dir.y);
    vec3 cloudTint = mix(ubo.skyHorizonColor.rgb * 1.35, ubo.sunColorPhase.rgb * 1.1, 0.45);
    skyCol = mix(skyCol, cloudTint, cloudMask * 0.46);

    // Night skyline stars in clear night biomes (Skyscraper / Rooftop)
    if (skyMode > 0.5 && (skyMode < 1.5 || (skyMode > 2.5 && skyMode < 3.5) || (skyMode > 9.5 && skyMode < 10.5))) {
      vec2 starCell = floor(dir.xz / max(dir.y, 0.2) * 38.0);
      float star = step(0.995, hash21(starCell));
      skyCol += vec3(0.85, 0.92, 1.0) * (star * (1.0 - cloudMask) * smoothstep(0.18, 0.55, dir.y) * 0.9);
    }
  }

  // Glowing HDR Sun / Moon celestial disk & atmospheric corona
  vec3 sunDir = normalize(ubo.sunDirIntensity.xyz);
  float sunDot = max(dot(dir, sunDir), 0.0);
  float sunGlow = pow(sunDot, 10.0) * 0.48 + pow(sunDot, 120.0) * 1.45;
  skyCol += ubo.sunColorPhase.rgb * sunGlow;

  // Act IV / Core Singularity Sky Rift overhead energy veil
  float rift = ubo.gradeParams1.z;
  if (rift > 0.01 && dir.y > 0.15) {
    vec2 riftUv = dir.xz / max(dir.y, 0.15);
    float rDist = length(riftUv - vec2(0.0, -0.18));
    float ring = exp(-abs(rDist - 0.34) * 9.0) * rift;
    float voidCore = smoothstep(0.22, 0.08, rDist) * rift;
    skyCol = mix(skyCol, vec3(0.03, 0.005, 0.015), voidCore * 0.92);
    skyCol += vec3(2.4, 0.32, 0.14) * ring * 1.35;
  }

  // Storm lightning flash brightening upper clouds
  skyCol += vec3(0.55, 0.72, 0.95) * (ubo.gradeParams1.w * 0.45 * clamp(dir.y, 0.0, 1.0));

  outHdrColor = vec4(skyCol, 1.0);
}
