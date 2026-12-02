#version 460

layout(location = 0) in vec3 vWorldPos;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vColorGlow;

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
} ubo;

layout(set = 0, binding = 1) uniform sampler3D uVxgiVolume;

layout(location = 0) out vec4 outHdrColor;

void main() {
  vec3 N = normalize(vNormal);
  vec3 col = vColorGlow.rgb;
  float glow = vColorGlow.w;

  vec3 lit;
  if (glow > 0.1) {
    lit = col * glow;
  } else {
    vec3 sunL = normalize(ubo.sunDirIntensity.xyz);
    float ndl = max(dot(N, sunL), 0.0);
    vec3 uvw = clamp((vWorldPos - vec3(-28.0, 0.0, -28.0)) / vec3(56.0, 24.0, 56.0), vec3(0.01), vec3(0.99));
    vec3 vxgi = texture(uVxgiVolume, uvw).rgb;
    lit = col * (ubo.ambientColorInt.rgb * ubo.ambientColorInt.w * 0.45 + vxgi * 0.8 + ubo.sunColorPhase.rgb * (ubo.sunDirIntensity.w * ndl * 0.48));
  }

  float distCam = length(ubo.cameraPos.xyz - vWorldPos);
  float fogAmt = 1.0 - exp(-pow(distCam * ubo.fogColorDensity.w, 2.0));
  lit = mix(lit, ubo.fogColorDensity.rgb, clamp(fogAmt, 0.0, 0.88));
  outHdrColor = vec4(lit, 1.0);
}
