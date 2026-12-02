#version 460

layout(location = 0) out vec2 vUv;

void main() {
  // Fullscreen triangle drawn at far plane depth z = 1.0
  vec2 pos = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
  vUv = pos;
  gl_Position = vec4(pos * 2.0 - 1.0, 0.99999, 1.0);
}
