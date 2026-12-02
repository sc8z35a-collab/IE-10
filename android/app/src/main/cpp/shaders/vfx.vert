#version 460

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inColorUv; // rgb = color, a = effectMode (0=solid/beam, 1=ringSeal, 2=godRay)

layout(std140, set = 0, binding = 0) uniform FrameUBO {
  mat4 viewProj;
} ubo;

layout(push_constant) uniform VfxPush {
  mat4 model;
  vec4 colorAlpha; // rgb = HDR color, w = opacity
} pc;

layout(location = 0) out vec3 vLocalPos;
layout(location = 1) out vec4 vColor;
layout(location = 2) out float vMode;

void main() {
  vLocalPos = inPos;
  vColor = vec4(inColorUv.rgb * pc.colorAlpha.rgb, pc.colorAlpha.w);
  vMode = inColorUv.a;
  gl_Position = ubo.viewProj * pc.model * vec4(inPos, 1.0);
}
