#version 460

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inColorAo;
layout(location = 3) in vec4 inPbr; // x=rough, y=metal, z=emissive, w=flags (1=translucent, 2=water, 3=fissure)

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

layout(push_constant) uniform MeshPush {
  mat4 model;
  vec4 tintEmissive; // rgb = multiplier/glow boost, w = alpha or emissiveScale
} pc;

layout(location = 0) out vec3 vWorldPos;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec4 vColorAo;
layout(location = 3) out vec4 vPbr;
layout(location = 4) out vec4 vShadowCoord;
layout(location = 5) out vec3 vLocalPos;

void main() {
  vec4 worldPos = pc.model * vec4(inPos, 1.0);
  mat3 normalMat = mat3(transpose(inverse(pc.model)));
  vec3 worldNormal = normalize(normalMat * inNormal);

  vWorldPos = worldPos.xyz;
  vNormal = worldNormal;
  vColorAo = inColorAo;
  vPbr = inPbr;
  vShadowCoord = ubo.lightViewProj * vec4(worldPos.xyz + worldNormal * 0.045, 1.0);
  vLocalPos = inPos;

  gl_Position = ubo.viewProj * worldPos;
}
