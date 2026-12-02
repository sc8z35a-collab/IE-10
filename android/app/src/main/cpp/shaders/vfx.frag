#version 460

layout(location = 0) in vec3 vLocalPos;
layout(location = 1) in vec4 vColor;
layout(location = 2) in float vMode;

layout(location = 0) out vec4 outHdrColor;

void main() {
  float alpha = vColor.a;
  vec3 col = vColor.rgb;
  int mode = int(vMode + 0.5);

  if (mode == 1) {
    // Procedural geometric Stand Aura Seal Ring (crisp runes + soft glow, zero hard square edges!)
    float r = length(vLocalPos.xz) * 2.0; // in [-0.5..0.5] quad => r in [0..1]
    if (r > 1.0) discard;
    float outerRing = exp(-pow((r - 0.78) * 14.0, 2.0));
    float innerRing = exp(-pow((r - 0.60) * 18.0, 2.0)) * 0.7;
    float ang = atan(vLocalPos.z, vLocalPos.x);
    float ticks = smoothstep(0.65, 0.95, abs(cos(ang * 6.0))) * step(0.60, r) * step(r, 0.84) * 0.65;
    float radialGlow = smoothstep(1.0, 0.72, r) * smoothstep(0.35, 0.76, r) * 0.28;
    float mask = clamp(outerRing + innerRing + ticks + radialGlow, 0.0, 1.0);
    alpha *= mask;
    if (alpha < 0.01) discard;
  } else if (mode == 2) {
    // Soft feathered volumetric god-ray light shaft (zero hard plane edges!)
    float hx = 1.0 - abs(vLocalPos.x) * 2.0;
    float hy = vLocalPos.y + 0.5; // 0..1
    float hMask = smoothstep(0.0, 0.45, hx);
    float vMask = smoothstep(0.0, 0.25, hy) * smoothstep(1.0, 0.22, hy);
    alpha *= hMask * vMask;
    if (alpha < 0.005) discard;
  } else if (mode == 3) {
    // Soft spherical / shockwave glow falloff
    float r = length(vLocalPos) * 2.0;
    float mask = smoothstep(1.0, 0.15, r);
    alpha *= mask;
    if (alpha < 0.01) discard;
  }

  outHdrColor = vec4(col * alpha, alpha);
}
