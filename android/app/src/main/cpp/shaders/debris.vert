#version 460

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;

struct DebrisParticle {
  vec4 posScale;
  vec4 velLife;
  vec4 colorGlow;
  vec4 rotSpin;
};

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

layout(std430, set = 0, binding = 3) readonly buffer DebrisBuffer {
  DebrisParticle particles[];
};

layout(location = 0) out vec3 vWorldPos;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec4 vColorGlow;

mat3 eulerXYZ(vec3 r) {
  float cx = cos(r.x), sx = sin(r.x);
  float cy = cos(r.y), sy = sin(r.y);
  float cz = cos(r.z), sz = sin(r.z);
  mat3 rx = mat3(1,0,0, 0,cx,sx, 0,-sx,cx);
  mat3 ry = mat3(cy,0,-sy, 0,1,0, sy,0,cy);
  mat3 rz = mat3(cz,sz,0, -sz,cz,0, 0,0,1);
  return rz * ry * rx;
}

void main() {
  DebrisParticle p = particles[gl_InstanceIndex];
  float camDist = length(p.posScale.xyz - ubo.cameraPos.xyz);
  // Smooth near-camera lens guard so no debris cube can EVER block the camera lens!
  float nearFade = smoothstep(2.6, 5.2, camDist);
  float sc = p.posScale.w * nearFade;

  if (p.posScale.y < -15.0 || sc <= 0.002) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    vWorldPos = vec3(0.0);
    vNormal = vec3(0.0, 1.0, 0.0);
    vColorGlow = vec4(0.0);
    return;
  }

  // Flatten autumn leaves (Ep1) or elongate driving rain streaks (Ep2, velLife.w > 5.0)
  bool isRainStreak = (p.velLife.w > 5.0);
  bool isLeaf = (!isRainStreak) && ((gl_InstanceIndex % 29) == 0);
  vec3 localScaled = isRainStreak
    ? (inPos * vec3(sc * 0.16, sc * 15.0, sc * 0.16))
    : (inPos * vec3(sc, isLeaf ? sc * 0.28 : sc, sc));

  mat3 R = isRainStreak ? mat3(1.0) : eulerXYZ(p.rotSpin.xyz);
  vec3 worldPos = p.posScale.xyz + R * localScaled;
  vWorldPos = worldPos;
  vNormal = normalize(R * inNormal);
  vColorGlow = p.colorGlow;
  gl_Position = ubo.viewProj * vec4(worldPos, 1.0);
}
