#version 460

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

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
  vec4 gradeParams0; // x=hueShift, y=saturation, z=radialBlur, w=chromatic
  vec4 gradeParams1; // x=speedlines, y=flash, z=skyRiftIntensity, w=lightningFlash
  vec4 dofParams;    // x=dofFocus, y=dofBokeh, z=nearPlane, w=farPlane
  vec4 screenParams; // x=renderW, y=renderH, z=preRotateMode, w=exposure
  vec4 shockParams;  // x=shockX, y=shockY, z=shockStrength, w=shockPhase
  vec4 ep2EnvParams; // x=wetness, y=skyMode, z=rainIntensity, w=cutFade
} ubo;

layout(set = 0, binding = 1) uniform sampler2D uHdrColor;
layout(set = 0, binding = 2) uniform sampler2D uBloomAo;
layout(set = 0, binding = 3) uniform sampler2D uSceneDepth;

layout(push_constant) uniform PostPush {
  float preRotateMode; // 0=identity, 1=90deg, 2=180deg, 3=270deg (Android Vulkan swapchain pre-rotation!)
  float pad0;
  float pad1;
  float pad2;
} pc;

float linearizeDepth(float d, float nearP, float farP) {
  return (nearP * farP) / max(farP - d * (farP - nearP), 0.0001);
}

// Filmic ACES Approximation (Narkowicz 2015)
vec3 acesToneMap(vec3 x) {
  const float a = 2.51;
  const float b = 0.03;
  const float c = 2.43;
  const float d = 0.59;
  const float e = 0.14;
  return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

vec3 applyHueSat(vec3 col, float hueRad, float sat) {
  float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));
  vec3 res = mix(vec3(luma), col, sat);
  if (abs(hueRad) > 0.001) {
    float c = cos(hueRad);
    float s = sin(hueRad);
    vec3 k = vec3(0.57735);
    res = res * c + cross(k, res) * s + k * dot(k, res) * (1.0 - c);
  }
  return max(res, vec3(0.0));
}

// Maps swapchain UV (portrait identity panel, top-left=(0,0)) -> logical upright landscape UV.
// Per Khronos VkSurfaceTransformFlagBitsKHR & Android Vulkan Pre-Rotation spec:
//   mode 1 (ROTATE_90_BIT_KHR,  90 deg CW):  x_swap = -y_log, y_swap =  x_log => u_log = v_swap,       v_log = 1 - u_swap
//   mode 2 (ROTATE_180_BIT_KHR, 180 deg CW): x_swap = -x_log, y_swap = -y_log => u_log = 1 - u_swap,   v_log = 1 - v_swap
//   mode 3 (ROTATE_270_BIT_KHR, 270 deg CW): x_swap =  y_log, y_swap = -x_log => u_log = 1 - v_swap,   v_log = u_swap
vec2 applyPreRotation(vec2 uv, int mode) {
  if (mode == 1) return vec2(uv.y, 1.0 - uv.x);
  if (mode == 2) return vec2(1.0 - uv.x, 1.0 - uv.y);
  if (mode == 3) return vec2(1.0 - uv.y, uv.x);
  return uv;
}

void main() {
  int rotMode = int(pc.preRotateMode + 0.5);
  vec2 uv = applyPreRotation(vUv, rotMode);

  // Screen-space Stand impact shockwave refraction ripple
  if (ubo.shockParams.z > 0.005) {
    vec2 d = uv - ubo.shockParams.xy;
    float dist = length(d);
    float ring = exp(-pow((dist - ubo.shockParams.w) * 14.0, 2.0));
    uv += normalize(d + vec2(0.0001)) * (ring * ubo.shockParams.z * 0.018);
  }

  vec2 toCenter = uv - vec2(0.5);
  float distCenter = length(toCenter);

  // 1. Chromatic Aberration + Depth-of-Field Bokeh + Radial Action Blur
  float chrom = ubo.gradeParams0.w * 0.0075 * (0.35 + distCenter);
  float radBlur = ubo.gradeParams0.z;
  vec3 hdr;

  if (radBlur > 0.02) {
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 6; ++i) {
      float f = float(i) / 5.0;
      vec2 sampleUv = uv - toCenter * (f * radBlur * 0.022);
      acc.r += texture(uHdrColor, sampleUv + toCenter * chrom).r;
      acc.g += texture(uHdrColor, sampleUv).g;
      acc.b += texture(uHdrColor, sampleUv - toCenter * chrom).b;
    }
    hdr = acc / 6.0;
  } else {
    hdr.r = texture(uHdrColor, uv + toCenter * chrom).r;
    hdr.g = texture(uHdrColor, uv).g;
    hdr.b = texture(uHdrColor, uv - toCenter * chrom).b;
  }

  // Subtle Cinematic Depth-of-Field (only when bokeh > 0.05)
  float bokeh = ubo.dofParams.y;
  if (bokeh > 0.05) {
    float rawD = texture(uSceneDepth, uv).r;
    float linZ = linearizeDepth(rawD, ubo.dofParams.z, ubo.dofParams.w);
    float coc = clamp(abs(linZ - ubo.dofParams.x) / max(ubo.dofParams.x * 1.4, 4.0), 0.0, 1.0) * bokeh;
    if (coc > 0.04) {
      vec2 invRes = (1.0 / max(ubo.screenParams.xy, vec2(1.0))) * (coc * 4.0);
      vec3 blurCol = (
        texture(uHdrColor, uv + vec2( invRes.x,  invRes.y)).rgb +
        texture(uHdrColor, uv + vec2(-invRes.x,  invRes.y)).rgb +
        texture(uHdrColor, uv + vec2( invRes.x, -invRes.y)).rgb +
        texture(uHdrColor, uv + vec2(-invRes.x, -invRes.y)).rgb
      ) * 0.25;
      hdr = mix(hdr, blurCol, clamp(coc * 0.58, 0.0, 0.65));
    }
  }

  // 2. Apply Depth Screen-Space AO + Selective Filmic HDR Bloom
  vec4 bloomAo = texture(uBloomAo, uv);
  float rawDepth = texture(uSceneDepth, uv).r;
  float aoMask = (rawDepth < 0.999) ? mix(1.0, bloomAo.a, 0.82) : 1.0;
  hdr = hdr * aoMask + bloomAo.rgb * 0.30;

  // 3. Dramatic JoJo Manga Speedlines around screen periphery during Stand clashes!
  float speedAmt = ubo.gradeParams1.x;
  if (speedAmt > 0.02) {
    float ang = atan(toCenter.y, toCenter.x);
    float t = ubo.cameraPos.w;
    float rays = pow(abs(sin(ang * 38.0 + floor(t * 24.0) * 1.7)), 16.0);
    float edgeMask = smoothstep(0.38, 0.78, distCenter);
    hdr += vec3(1.0, 0.96, 0.90) * (rays * edgeMask * speedAmt * 0.24);
  }

  // 4. Impact Flash (strictly capped to prevent whiteout)
  hdr += vec3(1.0, 0.94, 0.85) * min(0.20, ubo.gradeParams1.y);

  // 5. Exposure -> Filmic ACES Tone Mapping -> Controlled JoJo Hue/Saturation Palette Grading
  hdr *= ubo.screenParams.w;
  vec3 ldr = acesToneMap(hdr);
  ldr = clamp(applyHueSat(ldr, ubo.gradeParams0.x * 0.55, clamp(ubo.gradeParams0.y, 0.85, 1.30)), 0.0, 1.0);

  // 6. Subtle Cinematic Vignette + Clean Stage Cut Transition (Ep2 only; 0 in Ep1)
  float vig = smoothstep(0.95, 0.38, distCenter);
  ldr *= mix(0.76, 1.0, vig);
  ldr *= (1.0 - clamp(ubo.ep2EnvParams.w, 0.0, 1.0));

  // Linear -> sRGB encoding (for UNORM swapchain / headless PNG readback consistency)
  vec3 srgb = pow(max(ldr, vec3(0.0)), vec3(1.0 / 2.2));
  outColor = vec4(srgb, 1.0);
}
