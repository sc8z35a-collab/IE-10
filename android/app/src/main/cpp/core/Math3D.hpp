#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ie10::math {

inline constexpr float PI = 3.14159265358979323846f;
inline constexpr float DEG2RAD = PI / 180.0f;

struct Vec2 {
  float x = 0.0f, y = 0.0f;
};

struct Vec3 {
  float x = 0.0f, y = 0.0f, z = 0.0f;

  constexpr Vec3() = default;
  constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

  Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  Vec3 operator-() const { return {-x, -y, -z}; }
  Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
  Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};

struct Vec4 {
  float x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f;
  constexpr Vec4() = default;
  constexpr Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
  constexpr Vec4(const Vec3& v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
};

inline float dot(const Vec3& a, const Vec3& b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 cross(const Vec3& a, const Vec3& b) {
  return {
    a.y * b.z - a.z * b.y,
    a.z * b.x - a.x * b.z,
    a.x * b.y - a.y * b.x
  };
}

inline float lengthSq(const Vec3& v) { return dot(v, v); }
inline float length(const Vec3& v) { return std::sqrt(std::max(0.0f, dot(v, v))); }

inline Vec3 normalize(const Vec3& v) {
  const float len = length(v);
  if (len <= 1e-6f) return {0.0f, 1.0f, 0.0f};
  return v * (1.0f / len);
}

inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) {
  return a + (b - a) * t;
}

inline float lerpf(float a, float b, float t) {
  return a + (b - a) * t;
}

inline float smoothstep(float t) {
  const float c = std::clamp(t, 0.0f, 1.0f);
  return c * c * (3.0f - 2.0f * c);
}

inline float lerpAngle(float a, float b, float t) {
  float diff = std::fmod(b - a + PI, PI * 2.0f);
  if (diff < 0.0f) diff += PI * 2.0f;
  diff -= PI;
  return a + diff * t;
}

// Convert sRGB 0xRRGGBB hex to linear RGB
inline Vec3 hexToLinear(uint32_t hex) {
  const float sr = static_cast<float>((hex >> 16) & 0xFFu) / 255.0f;
  const float sg = static_cast<float>((hex >> 8) & 0xFFu) / 255.0f;
  const float sb = static_cast<float>(hex & 0xFFu) / 255.0f;
  auto toLin = [](float c) {
    return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
  };
  return {toLin(sr), toLin(sg), toLin(sb)};
}

inline Vec3 lerpHexLinear(uint32_t hexA, uint32_t hexB, float t) {
  return lerp(hexToLinear(hexA), hexToLinear(hexB), std::clamp(t, 0.0f, 1.0f));
}

// Column-major 4x4 matrix (m[col * 4 + row]) matching GLSL mat4
struct Mat4 {
  float m[16] = {
    1, 0, 0, 0,
    0, 1, 0, 0,
    0, 0, 1, 0,
    0, 0, 0, 1
  };

  static Mat4 identity() { return Mat4{}; }

  Mat4 operator*(const Mat4& b) const {
    Mat4 r{};
    for (int col = 0; col < 4; ++col) {
      for (int row = 0; row < 4; ++row) {
        r.m[col * 4 + row] =
          m[0 * 4 + row] * b.m[col * 4 + 0] +
          m[1 * 4 + row] * b.m[col * 4 + 1] +
          m[2 * 4 + row] * b.m[col * 4 + 2] +
          m[3 * 4 + row] * b.m[col * 4 + 3];
      }
    }
    return r;
  }

  Vec3 transformPoint(const Vec3& p) const {
    return {
      m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
      m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
      m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]
    };
  }
};

inline Mat4 translate(float x, float y, float z) {
  Mat4 r = Mat4::identity();
  r.m[12] = x; r.m[13] = y; r.m[14] = z;
  return r;
}

inline Mat4 translate(const Vec3& v) { return translate(v.x, v.y, v.z); }

inline Mat4 scale(float sx, float sy, float sz) {
  Mat4 r = Mat4::identity();
  r.m[0] = sx; r.m[5] = sy; r.m[10] = sz;
  return r;
}

inline Mat4 scale(float s) { return scale(s, s, s); }

inline Mat4 rotateX(float rad) {
  Mat4 r = Mat4::identity();
  const float c = std::cos(rad), s = std::sin(rad);
  r.m[5] = c;  r.m[6] = s;
  r.m[9] = -s; r.m[10] = c;
  return r;
}

inline Mat4 rotateY(float rad) {
  Mat4 r = Mat4::identity();
  const float c = std::cos(rad), s = std::sin(rad);
  r.m[0] = c; r.m[2] = -s;
  r.m[8] = s; r.m[10] = c;
  return r;
}

inline Mat4 rotateZ(float rad) {
  Mat4 r = Mat4::identity();
  const float c = std::cos(rad), s = std::sin(rad);
  r.m[0] = c;  r.m[1] = s;
  r.m[4] = -s; r.m[5] = c;
  return r;
}

// Matches Three.js default Euler 'XYZ' intrinsic order: Rx * Ry * Rz
inline Mat4 eulerXYZ(float rx, float ry, float rz) {
  return rotateX(rx) * rotateY(ry) * rotateZ(rz);
}

inline Mat4 rotateAxis(const Vec3& axisIn, float rad) {
  const Vec3 a = normalize(axisIn);
  const float c = std::cos(rad), s = std::sin(rad), t = 1.0f - c;
  Mat4 r = Mat4::identity();
  r.m[0] = t * a.x * a.x + c;
  r.m[1] = t * a.x * a.y + s * a.z;
  r.m[2] = t * a.x * a.z - s * a.y;
  r.m[4] = t * a.x * a.y - s * a.z;
  r.m[5] = t * a.y * a.y + c;
  r.m[6] = t * a.y * a.z + s * a.x;
  r.m[8] = t * a.x * a.z + s * a.y;
  r.m[9] = t * a.y * a.z - s * a.x;
  r.m[10] = t * a.z * a.z + c;
  return r;
}

inline Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
  const Vec3 f = normalize(center - eye);
  const Vec3 s = normalize(cross(f, up));
  const Vec3 u = cross(s, f);

  Mat4 r = Mat4::identity();
  r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;  r.m[12] = -dot(s, eye);
  r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;  r.m[13] = -dot(u, eye);
  r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] = dot(f, eye);
  return r;
}

// Builds a model matrix positioned at `from` pointing +Y along `(to - from)`
inline Mat4 alignYAxis(const Vec3& from, const Vec3& to, float radiusX, float radiusZ) {
  const Vec3 diff = to - from;
  const float len = std::max(0.001f, length(diff));
  const Vec3 yAxis = diff * (1.0f / len);
  const Vec3 ref = (std::abs(yAxis.y) < 0.95f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
  const Vec3 xAxis = normalize(cross(ref, yAxis));
  const Vec3 zAxis = cross(xAxis, yAxis);
  const Vec3 mid = (from + to) * 0.5f;

  Mat4 r = Mat4::identity();
  r.m[0] = xAxis.x * radiusX; r.m[1] = xAxis.y * radiusX; r.m[2]  = xAxis.z * radiusX;
  r.m[4] = yAxis.x * len;     r.m[5] = yAxis.y * len;     r.m[6]  = yAxis.z * len;
  r.m[8] = zAxis.x * radiusZ; r.m[9] = zAxis.y * radiusZ; r.m[10] = zAxis.z * radiusZ;
  r.m[12] = mid.x;            r.m[13] = mid.y;            r.m[14] = mid.z;
  return r;
}

// Vulkan perspective matrix (depth [0, 1], Y flipped so +Y is up in world space)
inline Mat4 perspectiveVulkan(float fovDeg, float aspect, float nearZ, float farZ) {
  const float f = 1.0f / std::tan(fovDeg * 0.5f * DEG2RAD);
  Mat4 r{};
  for (float& v : r.m) v = 0.0f;
  r.m[0] = f / std::max(0.01f, aspect);
  r.m[5] = -f;
  r.m[10] = farZ / (nearZ - farZ);
  r.m[11] = -1.0f;
  r.m[14] = (nearZ * farZ) / (nearZ - farZ);
  return r;
}

// Vulkan orthographic projection for directional shadow map (depth [0, 1], Y flipped)
inline Mat4 orthoVulkan(float l, float r_, float b, float t, float n, float f) {
  Mat4 m{};
  for (float& v : m.m) v = 0.0f;
  m.m[0] = 2.0f / (r_ - l);
  m.m[5] = -2.0f / (t - b);
  m.m[10] = -1.0f / (f - n);
  m.m[12] = -(r_ + l) / (r_ - l);
  m.m[13] = (t + b) / (t - b);
  m.m[14] = -n / (f - n);
  m.m[15] = 1.0f;
  return m;
}

inline Mat4 invertMat4(const Mat4& in) {
  const float* m = in.m;
  float inv[16];
  inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
  inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
  inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
  inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
  inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
  inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
  inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
  inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
  inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
  inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
  inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
  inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
  inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
  inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
  inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
  inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];

  float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
  if (std::abs(det) < 1e-8f) return Mat4::identity();
  det = 1.0f / det;
  Mat4 out{};
  for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * det;
  return out;
}

} // namespace ie10::math
