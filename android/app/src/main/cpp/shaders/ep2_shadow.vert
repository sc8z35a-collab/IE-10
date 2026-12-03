#version 460

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inTangent;
layout(location = 3) in vec2 inUv;
layout(location = 4) in vec4 inColorAo;
layout(location = 5) in vec4 inPbr;

layout(std140, set = 0, binding = 0) uniform FrameUBO {
  mat4 viewProj;
  mat4 invViewProj;
  mat4 lightViewProj;
} ubo;

layout(push_constant) uniform MeshPush {
  mat4 model;
  vec4 tintEmissive;
} pc;

void main() {
  gl_Position = ubo.lightViewProj * pc.model * vec4(inPos, 1.0);
}
