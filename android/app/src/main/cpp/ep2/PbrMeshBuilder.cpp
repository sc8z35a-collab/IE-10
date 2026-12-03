#include "PbrMeshBuilder.hpp"
#include <algorithm>
#include <cmath>

namespace ie10::ep2 {

namespace {

struct MatStyle {
  math::Vec3 tint{1.0f, 1.0f, 1.0f};
  PbrMaterial mat = PbrMaterial::ReinforcedConcrete;
  float uvScale = 0.5f;
  float roughMul = 1.0f;
  float metalMul = 1.0f;
  float emissive = 0.0f;
  float ao = 1.0f;
  bool translucent = false;
};

MatStyle makeStyle(uint32_t hex, PbrMaterial mat, float uvScale = 0.5f,
                   float roughMul = 1.0f, float metalMul = 1.0f,
                   float emissive = 0.0f, float ao = 1.0f, bool translucent = false) {
  return {math::hexToLinear(hex), mat, uvScale, roughMul, metalMul, emissive, ao, translucent};
}

class MeshGen {
public:
  PbrBuiltMesh out;

  void addTri(const PbrVertex& a, const PbrVertex& b, const PbrVertex& c, bool trans) {
    auto& v = trans ? out.transVerts : out.opaqueVerts;
    auto& idx = trans ? out.transIndices : out.opaqueIndices;
    const uint32_t base = static_cast<uint32_t>(v.size());
    v.push_back(a); v.push_back(b); v.push_back(c);
    idx.push_back(base); idx.push_back(base + 1); idx.push_back(base + 2);
  }

  void addQuad(const math::Vec3& p0, const math::Vec3& p1, const math::Vec3& p2, const math::Vec3& p3,
               const math::Vec3& nIn, const math::Vec3& tIn, float u0, float v0, float u1, float v1,
               const MatStyle& st, float aoTop = 1.0f, float aoBot = 1.0f) {
    const math::Vec3 n = math::normalize(nIn);
    const math::Vec3 t = math::normalize(tIn - n * math::dot(tIn, n));
    auto mk = [&](const math::Vec3& p, float u, float vv, float a) {
      return PbrVertex{
        p.x, p.y, p.z, n.x, n.y, n.z, t.x, t.y, t.z, 1.0f,
        u, vv, st.tint.x, st.tint.y, st.tint.z, st.ao * a,
        static_cast<float>(st.mat), st.roughMul, st.metalMul, st.emissive
      };
    };
    auto& verts = st.translucent ? out.transVerts : out.opaqueVerts;
    auto& inds = st.translucent ? out.transIndices : out.opaqueIndices;
    const uint32_t base = static_cast<uint32_t>(verts.size());
    verts.push_back(mk(p0, u0, v0, aoBot));
    verts.push_back(mk(p1, u1, v0, aoBot));
    verts.push_back(mk(p2, u1, v1, aoTop));
    verts.push_back(mk(p3, u0, v1, aoTop));
    inds.push_back(base + 0); inds.push_back(base + 1); inds.push_back(base + 2);
    inds.push_back(base + 0); inds.push_back(base + 2); inds.push_back(base + 3);
  }

  // Smooth chamfered/beveled box with real edge chamfers that catch specular PBR highlights!
  void addBeveledBox(const math::Vec3& center, const math::Vec3& half, float bevel, const MatStyle& st,
                     const math::Mat4& xform = math::Mat4::identity()) {
    const float bx = std::min(bevel, half.x * 0.35f);
    const float by = std::min(bevel, half.y * 0.35f);
    const float bz = std::min(bevel, half.z * 0.35f);
    const float ix = half.x - bx, iy = half.y - by, iz = half.z - bz;

    auto xfP = [&](float x, float y, float z) { return xform.transformPoint({center.x + x, center.y + y, center.z + z}); };
    auto xfN = [&](float x, float y, float z) {
      return math::normalize({
        xform.m[0] * x + xform.m[4] * y + xform.m[8] * z,
        xform.m[1] * x + xform.m[5] * y + xform.m[9] * z,
        xform.m[2] * x + xform.m[6] * y + xform.m[10] * z
      });
    };

    const float uS = st.uvScale;
    const float wx = half.x * 2.0f * uS;
    const float wy = half.y * 2.0f * uS;
    const float wz = half.z * 2.0f * uS;

    // 6 main planar faces (CCW outward)
    // +Z
    addQuad(xfP(-ix, -iy,  half.z), xfP( ix, -iy,  half.z), xfP( ix,  iy,  half.z), xfP(-ix,  iy,  half.z),
            xfN(0, 0, 1), xfN(1, 0, 0), 0, 0, wx, wy, st, 1.0f, 0.88f);
    // -Z
    addQuad(xfP( ix, -iy, -half.z), xfP(-ix, -iy, -half.z), xfP(-ix,  iy, -half.z), xfP( ix,  iy, -half.z),
            xfN(0, 0, -1), xfN(-1, 0, 0), 0, 0, wx, wy, st, 1.0f, 0.88f);
    // +X
    addQuad(xfP( half.x, -iy,  iz), xfP( half.x, -iy, -iz), xfP( half.x,  iy, -iz), xfP( half.x,  iy,  iz),
            xfN(1, 0, 0), xfN(0, 0, -1), 0, 0, wz, wy, st, 1.0f, 0.88f);
    // -X
    addQuad(xfP(-half.x, -iy, -iz), xfP(-half.x, -iy,  iz), xfP(-half.x,  iy,  iz), xfP(-half.x,  iy, -iz),
            xfN(-1, 0, 0), xfN(0, 0, 1), 0, 0, wz, wy, st, 1.0f, 0.88f);
    // +Y
    addQuad(xfP(-ix,  half.y,  iz), xfP( ix,  half.y,  iz), xfP( ix,  half.y, -iz), xfP(-ix,  half.y, -iz),
            xfN(0, 1, 0), xfN(1, 0, 0), 0, 0, wx, wz, st, 1.0f, 1.0f);
    // -Y
    addQuad(xfP(-ix, -half.y, -iz), xfP( ix, -half.y, -iz), xfP( ix, -half.y,  iz), xfP(-ix, -half.y,  iz),
            xfN(0, -1, 0), xfN(1, 0, 0), 0, 0, wx, wz, st, 0.78f, 0.78f);

    if (bevel <= 0.001f) return;

    // 12 beveled chamfer edge strips (45-degree specular rim catchers!)
    // Top 4 chamfers
    addQuad(xfP(-ix,  iy,  half.z), xfP( ix,  iy,  half.z), xfP( ix,  half.y,  iz), xfP(-ix,  half.y,  iz),
            xfN(0, 0.707f, 0.707f), xfN(1, 0, 0), 0, 0, wx, 0.1f, st);
    addQuad(xfP( ix,  iy, -half.z), xfP(-ix,  iy, -half.z), xfP(-ix,  half.y, -iz), xfP( ix,  half.y, -iz),
            xfN(0, 0.707f, -0.707f), xfN(-1, 0, 0), 0, 0, wx, 0.1f, st);
    addQuad(xfP( half.x,  iy,  iz), xfP( half.x,  iy, -iz), xfP( ix,  half.y, -iz), xfP( ix,  half.y,  iz),
            xfN(0.707f, 0.707f, 0), xfN(0, 0, -1), 0, 0, wz, 0.1f, st);
    addQuad(xfP(-half.x,  iy, -iz), xfP(-half.x,  iy,  iz), xfP(-ix,  half.y,  iz), xfP(-ix,  half.y, -iz),
            xfN(-0.707f, 0.707f, 0), xfN(0, 0, 1), 0, 0, wz, 0.1f, st);
    // Bottom 4 chamfers
    addQuad(xfP(-ix, -half.y,  iz), xfP( ix, -half.y,  iz), xfP( ix, -iy,  half.z), xfP(-ix, -iy,  half.z),
            xfN(0, -0.707f, 0.707f), xfN(1, 0, 0), 0, 0, wx, 0.1f, st);
    addQuad(xfP( ix, -half.y, -iz), xfP(-ix, -half.y, -iz), xfP(-ix, -iy, -half.z), xfP( ix, -iy, -half.z),
            xfN(0, -0.707f, -0.707f), xfN(-1, 0, 0), 0, 0, wx, 0.1f, st);
    addQuad(xfP( ix, -half.y,  iz), xfP( ix, -half.y, -iz), xfP( half.x, -iy, -iz), xfP( half.x, -iy,  iz),
            xfN(0.707f, -0.707f, 0), xfN(0, 0, -1), 0, 0, wz, 0.1f, st);
    addQuad(xfP(-ix, -half.y, -iz), xfP(-ix, -half.y,  iz), xfP(-half.x, -iy,  iz), xfP(-half.x, -iy, -iz),
            xfN(-0.707f, -0.707f, 0), xfN(0, 0, 1), 0, 0, wz, 0.1f, st);
    // Vertical 4 chamfers
    addQuad(xfP( ix, -iy,  half.z), xfP( half.x, -iy,  iz), xfP( half.x,  iy,  iz), xfP( ix,  iy,  half.z),
            xfN(0.707f, 0, 0.707f), xfN(0.707f, 0, -0.707f), 0, 0, 0.1f, wy, st);
    addQuad(xfP( half.x, -iy, -iz), xfP( ix, -iy, -half.z), xfP( ix,  iy, -half.z), xfP( half.x,  iy, -iz),
            xfN(0.707f, 0, -0.707f), xfN(-0.707f, 0, -0.707f), 0, 0, 0.1f, wy, st);
    addQuad(xfP(-ix, -iy, -half.z), xfP(-half.x, -iy, -iz), xfP(-half.x,  iy, -iz), xfP(-ix,  iy, -half.z),
            xfN(-0.707f, 0, -0.707f), xfN(-0.707f, 0, 0.707f), 0, 0, 0.1f, wy, st);
    addQuad(xfP(-half.x, -iy,  iz), xfP(-ix, -iy,  half.z), xfP(-ix,  iy,  half.z), xfP(-half.x,  iy,  iz),
            xfN(-0.707f, 0, 0.707f), xfN(0.707f, 0, 0.707f), 0, 0, 0.1f, wy, st);
  }

  // Smooth tapered cylinder between arbitrary world endpoints p0 -> p1
  void addCylinder(const math::Vec3& p0, const math::Vec3& p1, float r0, float r1, int segs,
                   const MatStyle& st, bool caps = true) {
    const math::Vec3 axis = p1 - p0;
    const float len = math::length(axis);
    if (len < 1e-4f) return;
    const math::Vec3 yA = axis * (1.0f / len);
    const math::Vec3 ref = (std::abs(yA.y) < 0.92f) ? math::Vec3{0, 1, 0} : math::Vec3{1, 0, 0};
    const math::Vec3 xA = math::normalize(math::cross(ref, yA));
    const math::Vec3 zA = math::cross(yA, xA);

    auto& verts = st.translucent ? out.transVerts : out.opaqueVerts;
    auto& inds = st.translucent ? out.transIndices : out.opaqueIndices;
    const uint32_t base = static_cast<uint32_t>(verts.size());

    const float dr = (r0 - r1) / len;
    const float vMax = len * st.uvScale;
    const float uCirc = (r0 + r1) * math::PI * st.uvScale;

    for (int i = 0; i <= segs; ++i) {
      const float frac = static_cast<float>(i) / static_cast<float>(segs);
      const float a = frac * math::PI * 2.0f;
      const float ca = std::cos(a), sa = std::sin(a);
      const math::Vec3 radial = xA * ca + zA * sa;
      const math::Vec3 n = math::normalize(radial + yA * dr);
      const math::Vec3 tan = math::normalize(zA * ca - xA * sa);
      const math::Vec3 vBot = p0 + radial * r0;
      const math::Vec3 vTop = p1 + radial * r1;
      const float u = frac * std::max(1.0f, uCirc);
      verts.push_back(PbrVertex{vBot.x, vBot.y, vBot.z, n.x, n.y, n.z, tan.x, tan.y, tan.z, 1.0f,
                                u, 0.0f, st.tint.x, st.tint.y, st.tint.z, st.ao * 0.90f,
                                static_cast<float>(st.mat), st.roughMul, st.metalMul, st.emissive});
      verts.push_back(PbrVertex{vTop.x, vTop.y, vTop.z, n.x, n.y, n.z, tan.x, tan.y, tan.z, 1.0f,
                                u, vMax, st.tint.x, st.tint.y, st.tint.z, st.ao,
                                static_cast<float>(st.mat), st.roughMul, st.metalMul, st.emissive});
    }
    for (int i = 0; i < segs; ++i) {
      const uint32_t i0 = base + static_cast<uint32_t>(i * 2);
      const uint32_t i1 = i0 + 1;
      const uint32_t i2 = i0 + 2;
      const uint32_t i3 = i0 + 3;
      inds.push_back(i0); inds.push_back(i2); inds.push_back(i3);
      inds.push_back(i0); inds.push_back(i3); inds.push_back(i1);
    }

    if (caps) {
      auto addCap = [&](const math::Vec3& c, float r, const math::Vec3& n, bool flip) {
        if (r < 1e-4f) return;
        const uint32_t cIdx = static_cast<uint32_t>(verts.size());
        verts.push_back(PbrVertex{c.x, c.y, c.z, n.x, n.y, n.z, xA.x, xA.y, xA.z, 1.0f,
                                  0.5f, 0.5f, st.tint.x, st.tint.y, st.tint.z, st.ao,
                                  static_cast<float>(st.mat), st.roughMul, st.metalMul, st.emissive});
        for (int i = 0; i <= segs; ++i) {
          const float a = (static_cast<float>(i) / static_cast<float>(segs)) * math::PI * 2.0f;
          const float ca = std::cos(a), sa = std::sin(a);
          const math::Vec3 p = c + (xA * ca + zA * sa) * r;
          verts.push_back(PbrVertex{p.x, p.y, p.z, n.x, n.y, n.z, xA.x, xA.y, xA.z, 1.0f,
                                    0.5f + ca * 0.5f, 0.5f + sa * 0.5f, st.tint.x, st.tint.y, st.tint.z, st.ao,
                                    static_cast<float>(st.mat), st.roughMul, st.metalMul, st.emissive});
        }
        for (int i = 0; i < segs; ++i) {
          const uint32_t a = cIdx + 1 + static_cast<uint32_t>(i);
          const uint32_t b = a + 1;
          if (flip) { inds.push_back(cIdx); inds.push_back(b); inds.push_back(a); }
          else      { inds.push_back(cIdx); inds.push_back(a); inds.push_back(b); }
        }
      };
      addCap(p0, r0, -yA, true);
      addCap(p1, r1, yA, false);
    }
  }

  // Smooth anatomical ellipsoid/sphere
  void addEllipsoid(const math::Vec3& center, const math::Vec3& rad, int uSegs, int vSegs, const MatStyle& st) {
    auto& verts = st.translucent ? out.transVerts : out.opaqueVerts;
    auto& inds = st.translucent ? out.transIndices : out.opaqueIndices;
    const uint32_t base = static_cast<uint32_t>(verts.size());

    for (int iv = 0; iv <= vSegs; ++iv) {
      const float vf = static_cast<float>(iv) / static_cast<float>(vSegs);
      const float phi = vf * math::PI; // 0 (top) to PI (bottom)
      const float sp = std::sin(phi), cp = std::cos(phi);
      for (int iu = 0; iu <= uSegs; ++iu) {
        const float uf = static_cast<float>(iu) / static_cast<float>(uSegs);
        const float theta = uf * math::PI * 2.0f;
        const float ct = std::cos(theta), st_ = std::sin(theta);
        const math::Vec3 unit{sp * ct, cp, sp * st_};
        const math::Vec3 p{center.x + unit.x * rad.x, center.y + unit.y * rad.y, center.z + unit.z * rad.z};
        const math::Vec3 n = math::normalize({unit.x / std::max(0.01f, rad.x), unit.y / std::max(0.01f, rad.y), unit.z / std::max(0.01f, rad.z)});
        const math::Vec3 t = math::normalize({-st_, 0.0f, ct});
        verts.push_back(PbrVertex{p.x, p.y, p.z, n.x, n.y, n.z, t.x, t.y, t.z, 1.0f,
                                  uf * 2.0f * st.uvScale, vf * 2.0f * st.uvScale,
                                  st.tint.x, st.tint.y, st.tint.z, st.ao * (0.85f + 0.15f * (cp * 0.5f + 0.5f)),
                                  static_cast<float>(st.mat), st.roughMul, st.metalMul, st.emissive});
      }
    }
    const uint32_t stride = static_cast<uint32_t>(uSegs + 1);
    for (int iv = 0; iv < vSegs; ++iv) {
      for (int iu = 0; iu < uSegs; ++iu) {
        const uint32_t a = base + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
        const uint32_t b = a + 1;
        const uint32_t c = a + stride;
        const uint32_t d = c + 1;
        inds.push_back(a); inds.push_back(b); inds.push_back(d);
        inds.push_back(a); inds.push_back(d); inds.push_back(c);
      }
    }
  }

  // Smooth sculpted lathe profile along Y (great for human torso, limbs, armor, reactor spires!)
  struct LatheRing { float y; float rx; float rz; float ao; };
  void addLatheY(const std::vector<LatheRing>& rings, int segs, const MatStyle& st, const math::Vec3& offset = {0, 0, 0}) {
    if (rings.size() < 2) return;
    auto& verts = st.translucent ? out.transVerts : out.opaqueVerts;
    auto& inds = st.translucent ? out.transIndices : out.opaqueIndices;
    const uint32_t base = static_cast<uint32_t>(verts.size());

    for (size_t ri = 0; ri < rings.size(); ++ri) {
      const auto& cur = rings[ri];
      const auto& prev = rings[ri > 0 ? ri - 1 : ri];
      const auto& next = rings[ri + 1 < rings.size() ? ri + 1 : ri];
      const float dy = std::max(0.001f, next.y - prev.y);
      const float drx = (next.rx - prev.rx) / dy;
      const float drz = (next.rz - prev.rz) / dy;
      const float vf = static_cast<float>(ri) / static_cast<float>(rings.size() - 1);

      for (int iu = 0; iu <= segs; ++iu) {
        const float uf = static_cast<float>(iu) / static_cast<float>(segs);
        const float a = uf * math::PI * 2.0f;
        const float ca = std::cos(a), sa = std::sin(a);
        const math::Vec3 p{offset.x + ca * cur.rx, offset.y + cur.y, offset.z + sa * cur.rz};
        const float ny = -(drx * ca * ca + drz * sa * sa);
        const math::Vec3 n = math::normalize({ca / std::max(0.01f, cur.rx), ny, sa / std::max(0.01f, cur.rz)});
        const math::Vec3 t = math::normalize({-sa, 0.0f, ca});
        verts.push_back(PbrVertex{p.x, p.y, p.z, n.x, n.y, n.z, t.x, t.y, t.z, 1.0f,
                                  uf * 2.0f * st.uvScale, vf * 2.0f * st.uvScale,
                                  st.tint.x, st.tint.y, st.tint.z, st.ao * cur.ao,
                                  static_cast<float>(st.mat), st.roughMul, st.metalMul, st.emissive});
      }
    }
    const uint32_t stride = static_cast<uint32_t>(segs + 1);
    for (size_t ri = 0; ri + 1 < rings.size(); ++ri) {
      for (int iu = 0; iu < segs; ++iu) {
        const uint32_t a = base + static_cast<uint32_t>(ri) * stride + static_cast<uint32_t>(iu);
        const uint32_t b = a + 1;
        const uint32_t c = a + stride;
        const uint32_t d = c + 1;
        inds.push_back(a); inds.push_back(c); inds.push_back(d);
        inds.push_back(a); inds.push_back(d); inds.push_back(b);
      }
    }
  }

  // 3D beveled Torus ring (in XY plane by default, rotated via xform)
  void addTorus(const math::Vec3& center, float majorR, float minorR, int majSegs, int minSegs,
                const MatStyle& st, const math::Mat4& xform = math::Mat4::identity()) {
    auto& verts = st.translucent ? out.transVerts : out.opaqueVerts;
    auto& inds = st.translucent ? out.transIndices : out.opaqueIndices;
    const uint32_t base = static_cast<uint32_t>(verts.size());

    for (int i = 0; i <= majSegs; ++i) {
      const float u = static_cast<float>(i) / static_cast<float>(majSegs);
      const float phi = u * math::PI * 2.0f;
      const float cp = std::cos(phi), sp = std::sin(phi);
      for (int j = 0; j <= minSegs; ++j) {
        const float v = static_cast<float>(j) / static_cast<float>(minSegs);
        const float th = v * math::PI * 2.0f;
        const float ct = std::cos(th), st_ = std::sin(th);
        const float r = majorR + minorR * ct;
        const math::Vec3 lp{r * cp, r * sp, minorR * st_};
        const math::Vec3 ln{ct * cp, ct * sp, st_};
        const math::Vec3 lt{-sp, cp, 0.0f};
        const math::Vec3 wp = xform.transformPoint(lp) + center;
        const math::Vec3 wn = math::normalize({
          xform.m[0]*ln.x + xform.m[4]*ln.y + xform.m[8]*ln.z,
          xform.m[1]*ln.x + xform.m[5]*ln.y + xform.m[9]*ln.z,
          xform.m[2]*ln.x + xform.m[6]*ln.y + xform.m[10]*ln.z
        });
        const math::Vec3 wt = math::normalize({
          xform.m[0]*lt.x + xform.m[4]*lt.y + xform.m[8]*lt.z,
          xform.m[1]*lt.x + xform.m[5]*lt.y + xform.m[9]*lt.z,
          xform.m[2]*lt.x + xform.m[6]*lt.y + xform.m[10]*lt.z
        });
        verts.push_back(PbrVertex{wp.x, wp.y, wp.z, wn.x, wn.y, wn.z, wt.x, wt.y, wt.z, 1.0f,
                                  u * 6.0f * st.uvScale, v * 2.0f * st.uvScale,
                                  st.tint.x, st.tint.y, st.tint.z, st.ao,
                                  static_cast<float>(st.mat), st.roughMul, st.metalMul, st.emissive});
      }
    }
    const uint32_t stride = static_cast<uint32_t>(minSegs + 1);
    for (int i = 0; i < majSegs; ++i) {
      for (int j = 0; j < minSegs; ++j) {
        const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
        const uint32_t b = a + 1;
        const uint32_t c = a + stride;
        const uint32_t d = c + 1;
        inds.push_back(a); inds.push_back(c); inds.push_back(d);
        inds.push_back(a); inds.push_back(d); inds.push_back(b);
      }
    }
  }
};

struct FighterPaletteSpec {
  uint32_t armorPrimary;
  uint32_t armorSecondary;
  uint32_t clothColor;
  uint32_t skinOrVisor;
  uint32_t hairOrHelm;
  uint32_t glowHex;
  uint32_t accentHex;
  float heightScale;
  float bulkScale;
  bool isHelmeted;
  bool hasFourArms;
  bool spinsWeapons;
  int weaponStyle; // 0=gauntlets, 1=dual blades, 2=jade shield+gauntlet, 3=twin drills, 4=chrono ring, 5=pilebunker, 6=katanas, 7=warhammer, 8=scimitars, 9=halberd+wings, 10=omega 4-arm+halo
};

static constexpr FighterPaletteSpec FIGHTER_SPECS[EP2_FIGHTER_COUNT] = {
  // 0: アソルト (Assault) - Crimson/Obsidian Kinetic Overdrive Brawler
  {0x1d1e26u, 0xc82626u, 0x161820u, 0xc89674u, 0x241418u, 0xff3b28u, 0xff5a2au, 1.02f, 1.05f, false, false, false, 0},
  // 1: メンション (Mention) - Azure/Silver Spatial Resonance Striker
  {0x1d293du, 0x2ea6ffu, 0x182230u, 0xcba082u, 0x1c2c4au, 0x35c9ffu, 0x5ae0ffu, 1.00f, 0.96f, false, false, false, 1},
  // 2: 西面 (Nishimen) - Jade/Gold Shrine Guardian
  {0x1b3a30u, 0xd8a846u, 0x132620u, 0xc49474u, 0x181c22u, 0x2de89cu, 0x4bffb8u, 1.06f, 1.04f, false, false, false, 2},
  // 3: ぎーる乱掘 (Giiru) - Amber/Gunmetal Twin-Drill Titan
  {0x3a3228u, 0xe89024u, 0x24201cu, 0xba8866u, 0x362414u, 0xffaa2bu, 0xffc84au, 1.12f, 1.24f, false, false, true,  3},
  // 4: こにかん (Konikan) - Brass/Navy Chrono Tactician
  {0x22263eu, 0xd6a648u, 0x191d30u, 0xcda486u, 0x3a2e26u, 0xf5cc58u, 0xffe27au, 0.97f, 0.94f, false, false, false, 4},
  // 5: アイアン・ハウンド (Battle 1 Boss) - Brutalist Gunmetal Pilebunker Enforcer
  {0x2b2f38u, 0x525864u, 0x1e2026u, 0xff5e1au, 0x232730u, 0xff6b22u, 0xff8a3au, 1.18f, 1.32f, true,  false, false, 5},
  // 6: クローム・エッジ (Battle 2 Boss) - Mirror-Chrome Spatial Swordsman
  {0xc8d2deu, 0x2a3342u, 0x1d2430u, 0x2af0ffu, 0xd4dde8u, 0x38f2ffu, 0x70f8ffu, 1.06f, 0.96f, true,  false, false, 6},
  // 7: バルカン・フォージ (Battle 3 Boss) - Molten Furnace Slag Juggernaut
  {0x281e1cu, 0x7a2b1au, 0x1c1412u, 0xff7718u, 0x2b1d18u, 0xff5512u, 0xff9828u, 1.24f, 1.38f, true,  false, false, 7},
  // 8: ミスト・ヴェイル (Battle 4 Boss) - Phantom Jade/Violet Shinobi Oni
  {0x241d34u, 0x6f32c8u, 0x181424u, 0x28ffb8u, 0x2c223eu, 0x9b4dffu, 0x38ffbeu, 1.03f, 0.94f, true,  false, false, 8},
  // 9: レヴィアタン・ゼロ (Battle 5 Boss) - Orbital Rail-Exo Commander
  {0xd8dce4u, 0xc4202cu, 0x222630u, 0xff2838u, 0xc8ced8u, 0xff2c42u, 0xff6070u, 1.14f, 1.15f, true,  false, false, 9},
  // 10: シンギュラリティ・メメンΩ (Battle 6 Boss) - Four-Arm Obsidian/Gold God-Frame
  {0x14121au, 0xe8b43cu, 0x1a0c18u, 0xff301cu, 0x1e1628u, 0xff3b1fu, 0xffcf4au, 1.28f, 1.26f, true,  true,  false, 10},
};

Ep2FighterMeshes buildFighterRig(Ep2AssetLibrary& lib, uint32_t fi) {
  const auto& sp = FIGHTER_SPECS[fi];
  const float hs = sp.heightScale;
  const float bs = sp.bulkScale;
  Ep2FighterMeshes m{};
  m.heightScale = hs;
  m.shoulderHalfW = 0.24f * bs * hs;
  m.hipHalfW = 0.115f * bs * hs;
  m.upperArmLen = 0.33f * hs;
  m.forearmLen = 0.31f * hs;
  m.thighLen = 0.43f * hs;
  m.shinLen = 0.43f * hs;
  m.accentColor = math::hexToLinear(sp.accentHex);
  m.glowColor = math::hexToLinear(sp.glowHex);
  m.hasFourArms = sp.hasFourArms;
  m.spinsWeapons = sp.spinsWeapons;

  const MatStyle stArmor = makeStyle(sp.armorPrimary, PbrMaterial::TacticalCarbonArmor, 1.6f, 0.85f, 1.05f);
  const MatStyle stTrim  = makeStyle(sp.armorSecondary, PbrMaterial::BrushedSteel, 1.4f, 0.68f, 1.15f);
  const MatStyle stCloth = makeStyle(sp.clothColor, PbrMaterial::CombatClothSkin, 1.8f, 1.05f, 0.2f);
  const MatStyle stSkin  = makeStyle(sp.skinOrVisor, sp.isHelmeted ? PbrMaterial::OrbitalTitaniumCore : PbrMaterial::CombatClothSkin,
                                     1.0f, sp.isHelmeted ? 0.22f : 0.85f, sp.isHelmeted ? 0.85f : 0.0f, sp.isHelmeted ? 2.6f : 0.0f);
  const MatStyle stHair  = makeStyle(sp.hairOrHelm, sp.isHelmeted ? PbrMaterial::TacticalCarbonArmor : PbrMaterial::CombatClothSkin,
                                     1.6f, sp.isHelmeted ? 0.45f : 0.90f, sp.isHelmeted ? 0.90f : 0.05f);
  const MatStyle stGlow  = makeStyle(sp.glowHex, PbrMaterial::OrbitalTitaniumCore, 1.0f, 0.15f, 0.2f, 3.2f);

  // 1. Pelvis / Armored Belt
  {
    MeshGen g;
    g.addBeveledBox({0, 0.0f, 0}, {0.17f * bs * hs, 0.085f * hs, 0.12f * bs * hs}, 0.025f * hs, stArmor);
    g.addBeveledBox({0, 0.02f * hs, 0.115f * bs * hs}, {0.06f * hs, 0.04f * hs, 0.025f * hs}, 0.01f * hs, stTrim);
    g.addBeveledBox({0, 0.02f * hs, 0.135f * bs * hs}, {0.028f * hs, 0.018f * hs, 0.012f * hs}, 0.005f * hs, stGlow);
    m.pelvis = lib.registerMesh(g.out);
  }
  // 2. Abdomen / Core Spine
  {
    MeshGen g;
    g.addLatheY({
      {0.00f * hs, 0.145f * bs * hs, 0.105f * bs * hs, 0.88f},
      {0.08f * hs, 0.155f * bs * hs, 0.112f * bs * hs, 0.95f},
      {0.18f * hs, 0.172f * bs * hs, 0.122f * bs * hs, 1.00f},
    }, 14, stCloth);
    g.addBeveledBox({0, 0.10f * hs, 0.095f * bs * hs}, {0.09f * bs * hs, 0.065f * hs, 0.03f * hs}, 0.012f * hs, stArmor);
    m.abdomen = lib.registerMesh(g.out);
  }
  // 3. Chest / Sculpted Pectoral Cuirass + Collar + Core Emblem
  {
    MeshGen g;
    g.addLatheY({
      {0.00f * hs, 0.165f * bs * hs, 0.118f * bs * hs, 0.88f},
      {0.10f * hs, 0.215f * bs * hs, 0.142f * bs * hs, 0.98f},
      {0.23f * hs, 0.235f * bs * hs, 0.145f * bs * hs, 1.00f},
      {0.31f * hs, 0.160f * bs * hs, 0.115f * bs * hs, 0.96f},
    }, 16, stArmor);
    // Sculpted chest plates
    g.addBeveledBox({-0.085f * bs * hs, 0.17f * hs, 0.125f * bs * hs}, {0.075f * bs * hs, 0.085f * hs, 0.035f * hs}, 0.015f * hs, stTrim);
    g.addBeveledBox({ 0.085f * bs * hs, 0.17f * hs, 0.125f * bs * hs}, {0.075f * bs * hs, 0.085f * hs, 0.035f * hs}, 0.015f * hs, stTrim);
    // Chest energy core
    g.addBeveledBox({0, 0.17f * hs, 0.148f * bs * hs}, {0.042f * hs, 0.048f * hs, 0.022f * hs}, 0.01f * hs, stGlow);
    // High tactical collar
    g.addCylinder({0, 0.28f * hs, -0.01f * hs}, {0, 0.37f * hs, -0.02f * hs}, 0.095f * hs, 0.108f * hs, 12, stTrim);
    // Dorsal thruster / armor spine
    g.addBeveledBox({0, 0.18f * hs, -0.14f * bs * hs}, {0.10f * bs * hs, 0.11f * hs, 0.04f * hs}, 0.015f * hs, stTrim);
    m.chest = lib.registerMesh(g.out);
  }
  // 4. Sculpted Head + Jaw + Hair/Helmet + Glowing Eyes/Visor
  {
    MeshGen g;
    // Neck
    g.addCylinder({0, -0.03f * hs, 0}, {0, 0.06f * hs, 0}, 0.062f * hs, 0.056f * hs, 12, sp.isHelmeted ? stArmor : stSkin);
    if (sp.isHelmeted) {
      // Sleek sculpted combat helmet + angular jaw + glowing visor slit
      g.addEllipsoid({0, 0.17f * hs, 0.0f}, {0.115f * hs, 0.135f * hs, 0.132f * hs}, 16, 12, stHair);
      g.addBeveledBox({0, 0.12f * hs, 0.085f * hs}, {0.085f * hs, 0.065f * hs, 0.058f * hs}, 0.018f * hs, stArmor);
      g.addBeveledBox({0, 0.175f * hs, 0.118f * hs}, {0.088f * hs, 0.026f * hs, 0.032f * hs}, 0.008f * hs, stSkin); // glowing visor
      // Helmet crest / horns
      g.addBeveledBox({0, 0.27f * hs, 0.01f * hs}, {0.022f * hs, 0.075f * hs, 0.13f * hs}, 0.008f * hs, stTrim);
      if (sp.hasFourArms || fi == 8) {
        g.addCylinder({-0.08f * hs, 0.23f * hs, 0.03f * hs}, {-0.18f * hs, 0.39f * hs, -0.04f * hs}, 0.025f * hs, 0.006f * hs, 10, stTrim);
        g.addCylinder({ 0.08f * hs, 0.23f * hs, 0.03f * hs}, { 0.18f * hs, 0.39f * hs, -0.04f * hs}, 0.025f * hs, 0.006f * hs, 10, stTrim);
      }
    } else {
      // Sculpted human head + jawline + bright eyes + swept layered anime-realistic hair
      g.addEllipsoid({0, 0.165f * hs, 0.005f * hs}, {0.102f * hs, 0.125f * hs, 0.112f * hs}, 16, 12, stSkin);
      g.addEllipsoid({0, 0.105f * hs, 0.032f * hs}, {0.072f * hs, 0.065f * hs, 0.082f * hs}, 12, 8, stSkin);
      // Crisp glowing determined eyes
      g.addBeveledBox({-0.038f * hs, 0.170f * hs, 0.104f * hs}, {0.020f * hs, 0.011f * hs, 0.012f * hs}, 0.003f * hs, stGlow);
      g.addBeveledBox({ 0.038f * hs, 0.170f * hs, 0.104f * hs}, {0.020f * hs, 0.011f * hs, 0.012f * hs}, 0.003f * hs, stGlow);
      // Hair crown + swept dynamic locks
      g.addEllipsoid({0, 0.215f * hs, -0.022f * hs}, {0.114f * hs, 0.098f * hs, 0.120f * hs}, 14, 10, stHair);
      for (int k = -2; k <= 2; ++k) {
        const float kf = static_cast<float>(k);
        g.addCylinder({kf * 0.035f * hs, 0.25f * hs, -0.01f * hs},
                      {kf * 0.055f * hs, 0.20f * hs - std::abs(kf) * 0.015f * hs, -0.15f * hs},
                      0.034f * hs, 0.008f * hs, 8, stHair);
      }
      // Front swept bangs
      g.addCylinder({-0.045f * hs, 0.26f * hs, 0.065f * hs}, {-0.075f * hs, 0.18f * hs, 0.125f * hs}, 0.026f * hs, 0.007f * hs, 8, stHair);
      g.addCylinder({ 0.035f * hs, 0.26f * hs, 0.070f * hs}, { 0.070f * hs, 0.19f * hs, 0.128f * hs}, 0.024f * hs, 0.007f * hs, 8, stHair);
    }
    m.head = lib.registerMesh(g.out);
  }
  // 5. Shoulder Pauldrons
  for (int side = 0; side < 2; ++side) {
    MeshGen g;
    const float sx = (side == 0) ? -1.0f : 1.0f;
    g.addEllipsoid({sx * 0.03f * hs, 0.02f * hs, 0}, {0.095f * bs * hs, 0.078f * hs, 0.095f * bs * hs}, 12, 8, stArmor);
    g.addBeveledBox({sx * 0.045f * bs * hs, 0.045f * hs, 0}, {0.075f * bs * hs, 0.032f * hs, 0.088f * bs * hs}, 0.012f * hs, stTrim);
    g.addBeveledBox({sx * 0.085f * bs * hs, 0.035f * hs, 0.02f * hs}, {0.016f * hs, 0.022f * hs, 0.052f * hs}, 0.004f * hs, stGlow);
    if (side == 0) m.pauldronL = lib.registerMesh(g.out);
    else           m.pauldronR = lib.registerMesh(g.out);
  }
  // 6. Upper Arm (origin at shoulder, extends along -Y to -upperArmLen)
  {
    MeshGen g;
    const float L = m.upperArmLen;
    g.addEllipsoid({0, 0, 0}, {0.068f * bs * hs, 0.068f * bs * hs, 0.068f * bs * hs}, 10, 8, stArmor);
    g.addLatheY({
      {-L,          0.054f * bs * hs, 0.054f * bs * hs, 0.90f},
      {-L * 0.55f,  0.066f * bs * hs, 0.070f * bs * hs, 0.98f},
      {-L * 0.15f,  0.072f * bs * hs, 0.072f * bs * hs, 1.00f},
      {0.0f,        0.062f * bs * hs, 0.062f * bs * hs, 0.94f},
    }, 12, stCloth);
    g.addBeveledBox({0, -L * 0.52f, 0.055f * bs * hs}, {0.045f * bs * hs, L * 0.28f, 0.022f * hs}, 0.008f * hs, stArmor);
    m.upperArm = lib.registerMesh(g.out);
  }
  // 7. Forearm + Gauntlet Fist (origin at elbow, extends along -Y to -forearmLen)
  {
    MeshGen g;
    const float L = m.forearmLen;
    g.addEllipsoid({0, 0, 0}, {0.056f * bs * hs, 0.056f * bs * hs, 0.056f * bs * hs}, 10, 8, stTrim);
    g.addLatheY({
      {-L * 0.88f, 0.048f * bs * hs, 0.050f * bs * hs, 0.92f},
      {-L * 0.45f, 0.064f * bs * hs, 0.066f * bs * hs, 1.00f},
      {0.0f,       0.058f * bs * hs, 0.058f * bs * hs, 0.94f},
    }, 12, stArmor);
    // Armored knuckle fist
    g.addBeveledBox({0, -L * 0.98f, 0.01f * hs}, {0.052f * bs * hs, 0.056f * hs, 0.058f * bs * hs}, 0.015f * hs, stTrim);
    g.addBeveledBox({0, -L * 0.60f, 0.058f * bs * hs}, {0.025f * hs, L * 0.24f, 0.016f * hs}, 0.004f * hs, stGlow);
    m.forearm = lib.registerMesh(g.out);
  }
  // 8. Thigh (origin at hip, extends along -Y to -thighLen)
  {
    MeshGen g;
    const float L = m.thighLen;
    g.addLatheY({
      {-L,         0.068f * bs * hs, 0.070f * bs * hs, 0.90f},
      {-L * 0.50f, 0.088f * bs * hs, 0.094f * bs * hs, 0.98f},
      {0.0f,       0.095f * bs * hs, 0.098f * bs * hs, 1.00f},
    }, 14, stCloth);
    g.addBeveledBox({0, -L * 0.46f, 0.072f * bs * hs}, {0.062f * bs * hs, L * 0.30f, 0.026f * hs}, 0.010f * hs, stArmor);
    m.thigh = lib.registerMesh(g.out);
  }
  // 9. Shin + Knee Guard + Greave (origin at knee, extends along -Y to -shinLen)
  {
    MeshGen g;
    const float L = m.shinLen;
    g.addBeveledBox({0, -0.02f * hs, 0.072f * bs * hs}, {0.058f * bs * hs, 0.062f * hs, 0.032f * hs}, 0.014f * hs, stTrim);
    g.addLatheY({
      {-L * 0.86f, 0.054f * bs * hs, 0.058f * bs * hs, 0.88f},
      {-L * 0.40f, 0.074f * bs * hs, 0.078f * bs * hs, 1.00f},
      {0.0f,       0.070f * bs * hs, 0.072f * bs * hs, 0.95f},
    }, 14, stArmor);
    // Armored Combat Boot
    g.addBeveledBox({0, -L * 0.94f, 0.055f * hs}, {0.062f * bs * hs, 0.054f * hs, 0.125f * hs}, 0.016f * hs, stTrim);
    m.shin = lib.registerMesh(g.out);
  }
  // 10. Three-segment dynamic flowing Coat-Tail / Scarf cloth panels
  for (int seg = 0; seg < 3; ++seg) {
    MeshGen g;
    const float w = (0.20f + static_cast<float>(seg) * 0.035f) * bs * hs;
    const float h = 0.25f * hs;
    g.addBeveledBox({0, -h * 0.5f, 0}, {w, h * 0.5f, 0.016f * hs}, 0.006f * hs, stCloth);
    if (seg == 2) {
      g.addBeveledBox({0, -h * 0.92f, 0.006f * hs}, {w * 0.96f, 0.022f * hs, 0.016f * hs}, 0.004f * hs, stTrim);
    }
    m.clothSegs[seg] = lib.registerMesh(g.out);
  }

  // 11. Fighter-Specific Weapons & Back Rigs!
  auto buildKatana = [&](float bladeLen) {
    MeshGen g;
    g.addCylinder({0, 0.04f, 0}, {0, -0.18f, 0}, 0.018f, 0.018f, 8, stArmor);
    g.addBeveledBox({0, -0.19f, 0}, {0.055f, 0.012f, 0.042f}, 0.004f, stTrim);
    g.addBeveledBox({0, -0.19f - bladeLen * 0.5f, 0.012f}, {0.010f, bladeLen * 0.5f, 0.028f}, 0.004f, stTrim);
    g.addBeveledBox({0, -0.19f - bladeLen * 0.5f, 0.032f}, {0.005f, bladeLen * 0.48f, 0.009f}, 0.002f, stGlow);
    return lib.registerMesh(g.out);
  };

  switch (sp.weaponStyle) {
    case 0: { // Assault: Kinetic Overdrive Power Gauntlets
      MeshGen g;
      g.addBeveledBox({0, -0.04f * hs, 0.01f * hs}, {0.088f * hs, 0.11f * hs, 0.095f * hs}, 0.022f * hs, stTrim);
      g.addBeveledBox({0, -0.05f * hs, 0.095f * hs}, {0.062f * hs, 0.068f * hs, 0.024f * hs}, 0.008f * hs, stGlow);
      const uint32_t id = lib.registerMesh(g.out);
      m.weaponL = id; m.weaponR = id;
      break;
    }
    case 1: { // Mention: Dual Spatial Resonance Energy Blades
      const uint32_t id = buildKatana(0.95f * hs);
      m.weaponL = id; m.weaponR = id;
      break;
    }
    case 2: { // Nishimen: Hexagonal Jade Deflector Shield on L + Jade Edge on R
      MeshGen gs;
      gs.addCylinder({0, 0, 0.05f}, {0, 0, 0.11f}, 0.42f * hs, 0.36f * hs, 6, stTrim);
      gs.addCylinder({0, 0, 0.07f}, {0, 0, 0.12f}, 0.30f * hs, 0.28f * hs, 6, stGlow);
      m.weaponL = lib.registerMesh(gs.out);
      m.weaponR = buildKatana(0.85f * hs);
      break;
    }
    case 3: { // Giiru: Massive Twin Tapered Rotary Industrial Drills!
      MeshGen gd;
      gd.addCylinder({0, 0.02f * hs, 0}, {0, -0.82f * hs, 0}, 0.16f * hs, 0.015f * hs, 14, stTrim);
      for (int r = 0; r < 4; ++r) {
        const float y = -0.14f * hs - static_cast<float>(r) * 0.16f * hs;
        const float rad = (0.16f - static_cast<float>(r) * 0.032f) * hs;
        gd.addTorus({0, y, 0}, rad, 0.022f * hs, 14, 6, stGlow, math::rotateX(math::PI * 0.46f));
      }
      const uint32_t id = lib.registerMesh(gd.out);
      m.weaponL = id; m.weaponR = id;
      break;
    }
    case 4: { // Konikan: Floating Brass Astrolabe Chrono-Ring Back Rig
      MeshGen gr;
      gr.addTorus({0, 0, 0}, 0.62f * hs, 0.042f * hs, 24, 8, stTrim);
      gr.addTorus({0, 0, 0}, 0.44f * hs, 0.024f * hs, 20, 6, stGlow);
      for (int k = 0; k < 8; ++k) {
        const float a = static_cast<float>(k) * (math::PI * 0.25f);
        gr.addBeveledBox({std::cos(a) * 0.68f * hs, std::sin(a) * 0.68f * hs, 0}, {0.05f * hs, 0.05f * hs, 0.03f * hs}, 0.008f * hs, stTrim);
      }
      m.backRig = lib.registerMesh(gr.out);
      m.weaponR = buildKatana(0.75f * hs);
      break;
    }
    case 5: { // Iron Hound: Hydraulic Pilebunker Crusher Gauntlets
      MeshGen gp;
      gp.addBeveledBox({0, -0.05f * hs, 0.02f * hs}, {0.14f * hs, 0.18f * hs, 0.15f * hs}, 0.025f * hs, stArmor);
      gp.addCylinder({0, -0.18f * hs, 0.06f * hs}, {0, -0.52f * hs, 0.06f * hs}, 0.055f * hs, 0.022f * hs, 10, stTrim);
      gp.addBeveledBox({0, -0.06f * hs, 0.15f * hs}, {0.08f * hs, 0.09f * hs, 0.025f * hs}, 0.008f * hs, stGlow);
      const uint32_t id = lib.registerMesh(gp.out);
      m.weaponL = id; m.weaponR = id;
      break;
    }
    case 6: { // Chrome Edge: Long Dual Monomolecular Odachi Katanas
      const uint32_t id = buildKatana(1.32f * hs);
      m.weaponL = id; m.weaponR = id;
      break;
    }
    case 7: { // Vulcan Forge: Colossal Molten Thermal Warhammer
      MeshGen gw;
      gw.addCylinder({0, 0.22f * hs, 0}, {0, -1.25f * hs, 0}, 0.042f * hs, 0.042f * hs, 10, stArmor);
      gw.addBeveledBox({0, -1.22f * hs, 0}, {0.18f * hs, 0.22f * hs, 0.42f * hs}, 0.035f * hs, stTrim);
      gw.addBeveledBox({0, -1.22f * hs, 0}, {0.19f * hs, 0.08f * hs, 0.44f * hs}, 0.015f * hs, stGlow);
      m.weaponR = lib.registerMesh(gw.out);
      break;
    }
    case 8: { // Mist Veil: Twin Phantom Curved Scimitars
      const uint32_t id = buildKatana(1.02f * hs);
      m.weaponL = id; m.weaponR = id;
      break;
    }
    case 9: { // Leviathan Zero: Dorsal Rail-Thruster Wings + Plasma Halberd
      MeshGen gw;
      for (int s = -1; s <= 1; s += 2) {
        const float fs = static_cast<float>(s);
        gw.addBeveledBox({fs * 0.65f * hs, 0.18f * hs, -0.18f * hs}, {0.58f * hs, 0.14f * hs, 0.04f * hs}, 0.015f * hs, stArmor,
                         math::rotateZ(fs * 0.28f));
        gw.addBeveledBox({fs * 0.72f * hs, 0.15f * hs, -0.16f * hs}, {0.48f * hs, 0.04f * hs, 0.025f * hs}, 0.008f * hs, stGlow,
                         math::rotateZ(fs * 0.28f));
      }
      m.backRig = lib.registerMesh(gw.out);
      m.weaponR = buildKatana(1.45f * hs);
      break;
    }
    case 10: { // Singularity Memen Omega: Orbital Crown Halo + 2 Extra Floating Titan Arms!
      MeshGen gh;
      gh.addTorus({0, 0.25f * hs, -0.15f * hs}, 0.92f * hs, 0.048f * hs, 28, 8, stTrim);
      gh.addTorus({0, 0.25f * hs, -0.15f * hs}, 0.68f * hs, 0.028f * hs, 24, 6, stGlow);
      m.backRig = lib.registerMesh(gh.out);
      m.extraUpperArm = m.upperArm;
      m.extraForearm = m.forearm;
      const uint32_t wId = buildKatana(1.38f * hs);
      m.weaponL = wId; m.weaponR = wId;
      break;
    }
    default: break;
  }

  return m;
}

// Helper to build a single destructible block mesh + matching smaller fractured shard chunk
void makeDestructMeshPair(Ep2AssetLibrary& lib, const math::Vec3& half, float bevel,
                          const MatStyle& st, uint32_t& outFull, uint32_t& outShard, bool addTrimBands = false, uint32_t trimHex = 0x2a2f38u) {
  {
    MeshGen g;
    g.addBeveledBox({0, 0, 0}, half, bevel, st);
    if (addTrimBands) {
      const MatStyle tr = makeStyle(trimHex, PbrMaterial::BrushedSteel, 0.8f, 0.65f, 1.0f);
      g.addBeveledBox({0,  half.y * 0.88f, 0}, {half.x * 1.04f, std::min(0.14f, half.y * 0.14f), half.z * 1.04f}, 0.02f, tr);
      g.addBeveledBox({0, -half.y * 0.88f, 0}, {half.x * 1.04f, std::min(0.14f, half.y * 0.14f), half.z * 1.04f}, 0.02f, tr);
    }
    outFull = lib.registerMesh(g.out, !st.translucent);
  }
  {
    MeshGen gs;
    const math::Vec3 sh = half * 0.56f;
    gs.addBeveledBox({0, 0, 0}, sh, bevel * 0.6f, st);
    outShard = lib.registerMesh(gs.out, !st.translucent);
  }
}

void buildStage01RainyDowntown(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 18.0f; stage.arenaHalfZ = 22.0f;
  MeshGen g;
  const MatStyle stRoad = makeStyle(0x282d38u, PbrMaterial::WetAsphalt, 0.18f, 0.32f, 0.25f);
  const MatStyle stSide = makeStyle(0x4a505cu, PbrMaterial::ReinforcedConcrete, 0.35f, 0.68f, 0.05f);
  const MatStyle stBldg = makeStyle(0x2c3240u, PbrMaterial::ReinforcedConcrete, 0.25f, 0.80f, 0.10f);
  const MatStyle stWin  = makeStyle(0x3a648au, PbrMaterial::CurtainGlass, 0.35f, 0.22f, 0.55f);
  const MatStyle stSteel= makeStyle(0x363d48u, PbrMaterial::BrushedSteel, 0.45f, 0.45f, 0.90f);
  const MatStyle stNeonC= makeStyle(0x20e4ffu, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 3.8f);
  const MatStyle stNeonM= makeStyle(0xff2a78u, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 3.8f);
  const MatStyle stNeonA= makeStyle(0xff9b28u, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 3.4f);

  // Rain-slicked wide boulevard + raised sidewalks
  g.addBeveledBox({0, -0.5f, 0}, {26.0f, 0.5f, 32.0f}, 0.04f, stRoad);
  g.addBeveledBox({-13.5f, 0.16f, 0}, {5.0f, 0.16f, 30.0f}, 0.04f, stSide);
  g.addBeveledBox({ 13.5f, 0.16f, 0}, {5.0f, 0.16f, 30.0f}, 0.04f, stSide);
  // Road center lane stripes
  for (int z = -22; z <= 22; z += 5) {
    g.addBeveledBox({0, 0.015f, static_cast<float>(z)}, {0.16f, 0.015f, 1.5f}, 0.005f, makeStyle(0xd8c890u, PbrMaterial::WetAsphalt, 0.4f, 0.45f, 0.0f));
  }
  // Towering neon metropolitan skyscrapers lining both sides + backdrop
  for (int side = -1; side <= 1; side += 2) {
    const float sx = static_cast<float>(side) * 19.5f;
    for (int i = 0; i < 5; ++i) {
      const float bz = -20.0f + static_cast<float>(i) * 10.0f;
      const float bh = 16.0f + static_cast<float>((i * 7 + (side > 0 ? 3 : 0)) % 5) * 3.5f;
      g.addBeveledBox({sx, bh * 0.5f, bz}, {4.2f, bh * 0.5f, 4.4f}, 0.12f, stBldg);
      g.addBeveledBox({sx - static_cast<float>(side) * 4.25f, bh * 0.48f, bz}, {0.12f, bh * 0.42f, 3.8f}, 0.03f, stWin);
      const MatStyle& neon = (i % 3 == 0) ? stNeonC : (i % 3 == 1 ? stNeonM : stNeonA);
      g.addBeveledBox({sx - static_cast<float>(side) * 4.7f, 4.5f + static_cast<float>(i % 2) * 3.2f, bz}, {0.22f, 2.2f, 1.6f}, 0.05f, neon);
      g.addBeveledBox({sx - static_cast<float>(side) * 4.4f, 2.8f, bz}, {0.18f, 0.18f, 4.2f}, 0.03f, neon);
    }
  }
  // Elevated monorail overpass across far Z
  g.addBeveledBox({0, 9.8f, -20.0f}, {22.0f, 1.2f, 2.8f}, 0.10f, stSide);
  g.addBeveledBox({0, 11.1f, -17.1f}, {20.0f, 0.25f, 0.12f}, 0.03f, stNeonC);
  g.addBeveledBox({-11.0f, 4.8f, -20.0f}, {1.2f, 4.8f, 1.4f}, 0.10f, stSide);
  g.addBeveledBox({ 11.0f, 4.8f, -20.0f}, {1.2f, 4.8f, 1.4f}, 0.10f, stSide);
  // Overhead steel gantry sign arch
  g.addCylinder({-9.8f, 0, -10.0f}, {-9.8f, 8.2f, -10.0f}, 0.26f, 0.22f, 10, stSteel);
  g.addCylinder({ 9.8f, 0, -10.0f}, { 9.8f, 8.2f, -10.0f}, 0.26f, 0.22f, 10, stSteel);
  g.addBeveledBox({0, 8.0f, -10.0f}, {10.4f, 0.55f, 0.45f}, 0.06f, stSteel);
  g.addBeveledBox({0, 8.0f, -9.50f}, {4.2f, 0.42f, 0.10f}, 0.03f, stNeonM);
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible urban street furniture: segmented concrete arcade pillars, jersey barriers, steel streetlamps, parked car chassis, neon kiosk booths!
  uint32_t pilF, pilS, beamF, beamS, barF, barS, carF, carS, lampF, lampS;
  makeDestructMeshPair(lib, {0.58f, 1.35f, 0.58f}, 0.06f, makeStyle(0x6c7280u, PbrMaterial::ReinforcedConcrete, 0.5f), pilF, pilS, true);
  makeDestructMeshPair(lib, {2.80f, 0.42f, 0.62f}, 0.05f, makeStyle(0x525a68u, PbrMaterial::BrushedSteel, 0.45f), beamF, beamS);
  makeDestructMeshPair(lib, {1.15f, 0.55f, 0.36f}, 0.06f, makeStyle(0x7c8088u, PbrMaterial::ReinforcedConcrete, 0.6f), barF, barS);
  makeDestructMeshPair(lib, {1.05f, 0.70f, 2.20f}, 0.14f, makeStyle(0x2a3b52u, PbrMaterial::TacticalCarbonArmor, 0.5f, 0.32f, 0.85f), carF, carS);
  makeDestructMeshPair(lib, {0.22f, 2.40f, 0.22f}, 0.04f, makeStyle(0x454e5eu, PbrMaterial::BrushedSteel, 0.7f, 0.35f, 0.9f), lampF, lampS, true, 0x20e4ffu);

  // Build 4 load-bearing 2-tier arcade colonnades on left & right (pillars supporting overhead steel beams!)
  for (int side = -1; side <= 1; side += 2) {
    const float px = static_cast<float>(side) * 7.6f;
    for (int i = 0; i < 4; ++i) {
      const float pz = -7.5f + static_cast<float>(i) * 5.0f;
      const int32_t botIdx = static_cast<int32_t>(stage.destructibles.size());
      stage.destructibles.push_back({pilF, pilS, {px, 1.35f, pz}, 0, {0.58f, 1.35f, 0.58f}, 650.f, 80.f, DestructMat::Concrete, {0.52f, 0.54f, 0.58f}, 0.0f});
      const int32_t topIdx = static_cast<int32_t>(stage.destructibles.size());
      DestructibleBlueprint top{pilF, pilS, {px, 4.05f, pz}, 0, {0.58f, 1.35f, 0.58f}, 600.f, 75.f, DestructMat::Concrete, {0.52f, 0.54f, 0.58f}, 0.0f};
      top.supportIds[0] = botIdx;
      stage.destructibles.push_back(top);
      if (i > 0) {
        DestructibleBlueprint bm{beamF, beamS, {px, 5.82f, pz - 2.5f}, math::PI * 0.5f, {0.62f, 0.42f, 2.80f}, 720.f, 90.f, DestructMat::Steel, {0.42f, 0.48f, 0.56f}, 0.0f};
        bm.supportIds[0] = topIdx;
        bm.supportIds[1] = topIdx - 2 - (i > 1 ? 1 : 0);
        stage.destructibles.push_back(bm);
      }
    }
  }
  // Concrete street barriers + parked armored vans + neon streetlamps inside combat corridor
  static constexpr float BARS[8][3] = {
    {-3.6f, 0.55f, -5.0f}, {3.6f, 0.55f, -4.5f}, {-4.2f, 0.55f, 2.2f}, {4.0f, 0.55f, 3.0f},
    {-2.8f, 0.55f,  7.5f}, {3.2f, 0.55f,  7.2f}, {-5.8f, 0.55f, -1.2f}, {5.8f, 0.55f, -0.8f},
  };
  for (int i = 0; i < 8; ++i) {
    stage.destructibles.push_back({barF, barS, {BARS[i][0], BARS[i][1], BARS[i][2]}, static_cast<float>(i) * 0.25f, {1.15f, 0.55f, 0.36f}, 320.f, 55.f, DestructMat::Concrete, {0.60f, 0.62f, 0.65f}, 0.0f});
  }
  static constexpr float CARS[4][3] = {{-5.2f, 0.70f, -8.2f}, {5.4f, 0.70f, -6.5f}, {-5.5f, 0.70f, 6.2f}, {5.2f, 0.70f, 5.5f}};
  for (int i = 0; i < 4; ++i) {
    stage.destructibles.push_back({carF, carS, {CARS[i][0], CARS[i][1], CARS[i][2]}, (i % 2 == 0) ? 0.12f : -0.18f, {1.05f, 0.70f, 2.20f}, 950.f, 95.f, DestructMat::Steel, {0.25f, 0.38f, 0.55f}, 0.25f});
  }
  for (int i = 0; i < 6; ++i) {
    const float lx = (i % 2 == 0) ? -9.2f : 9.2f;
    const float lz = -9.0f + static_cast<float>(i / 2) * 8.5f;
    stage.destructibles.push_back({lampF, lampS, {lx, 2.40f, lz}, 0, {0.22f, 2.40f, 0.22f}, 180.f, 45.f, DestructMat::Steel, {0.20f, 0.85f, 1.0f}, 1.4f});
  }
}

void buildStage02SubwayStation(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 14.0f; stage.arenaHalfZ = 24.0f;
  MeshGen g;
  const MatStyle stTile  = makeStyle(0xc8ced6u, PbrMaterial::SubwayTile, 0.45f, 0.42f, 0.10f);
  const MatStyle stConc  = makeStyle(0x4b515cu, PbrMaterial::ReinforcedConcrete, 0.30f, 0.82f, 0.05f);
  const MatStyle stRail  = makeStyle(0x6e7580u, PbrMaterial::BrushedSteel, 0.65f, 0.30f, 0.95f);
  const MatStyle stYel   = makeStyle(0xe8b824u, PbrMaterial::SubwayTile, 0.50f, 0.48f, 0.05f);
  const MatStyle stLamp  = makeStyle(0xd8f2ffu, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 3.6f);

  // Central island platform + sunken twin railway beds + vaulted concrete roof
  g.addBeveledBox({0, -0.5f, 0}, {9.6f, 0.5f, 30.0f}, 0.05f, stTile);
  g.addBeveledBox({-9.1f, 0.02f, 0}, {0.42f, 0.02f, 29.0f}, 0.01f, stYel);
  g.addBeveledBox({ 9.1f, 0.02f, 0}, {0.42f, 0.02f, 29.0f}, 0.01f, stYel);
  g.addBeveledBox({-14.5f, -1.5f, 0}, {5.0f, 0.4f, 30.0f}, 0.04f, stConc);
  g.addBeveledBox({ 14.5f, -1.5f, 0}, {5.0f, 0.4f, 30.0f}, 0.04f, stConc);
  // Steel rails
  for (float rx : {-13.2f, -11.4f, 11.4f, 13.2f}) {
    g.addBeveledBox({rx, -1.02f, 0}, {0.10f, 0.12f, 30.0f}, 0.02f, stRail);
  }
  // Curved tunnel side walls & ribbed ceiling arches
  g.addBeveledBox({-19.0f, 4.0f, 0}, {0.8f, 6.0f, 30.0f}, 0.08f, stTile);
  g.addBeveledBox({ 19.0f, 4.0f, 0}, {0.8f, 6.0f, 30.0f}, 0.08f, stTile);
  g.addBeveledBox({0, 9.6f, 0}, {19.5f, 0.6f, 30.0f}, 0.08f, stConc);
  for (int z = -24; z <= 24; z += 6) {
    g.addBeveledBox({0, 8.85f, static_cast<float>(z)}, {18.8f, 0.45f, 0.45f}, 0.06f, stConc);
    g.addBeveledBox({-4.2f, 8.92f, static_cast<float>(z) + 3.0f}, {0.25f, 0.10f, 2.2f}, 0.02f, stLamp);
    g.addBeveledBox({ 4.2f, 8.92f, static_cast<float>(z) + 3.0f}, {0.25f, 0.10f, 2.2f}, 0.02f, stLamp);
  }
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible platform tiled pillars (2 tiers + ceiling crossbeams), ticket turnstiles, benches, and derailed subway train cars!
  uint32_t colF, colS, beamF, beamS, carF, carS, benchF, benchS;
  makeDestructMeshPair(lib, {0.55f, 1.85f, 0.55f}, 0.06f, makeStyle(0x9aa8b8u, PbrMaterial::SubwayTile, 0.55f), colF, colS, true, 0x243448u);
  makeDestructMeshPair(lib, {0.52f, 0.48f, 3.20f}, 0.05f, makeStyle(0x525864u, PbrMaterial::ReinforcedConcrete, 0.45f), beamF, beamS);
  makeDestructMeshPair(lib, {1.50f, 1.75f, 4.20f}, 0.16f, makeStyle(0x28548cu, PbrMaterial::BrushedSteel, 0.35f, 0.38f, 0.85f), carF, carS, true, 0xe8b824u);
  makeDestructMeshPair(lib, {1.30f, 0.48f, 0.45f}, 0.05f, makeStyle(0x586270u, PbrMaterial::BrushedSteel, 0.6f), benchF, benchS);

  for (int side = -1; side <= 1; side += 2) {
    const float px = static_cast<float>(side) * 5.2f;
    for (int i = 0; i < 5; ++i) {
      const float pz = -12.0f + static_cast<float>(i) * 6.0f;
      const int32_t bId = static_cast<int32_t>(stage.destructibles.size());
      stage.destructibles.push_back({colF, colS, {px, 1.85f, pz}, 0, {0.55f, 1.85f, 0.55f}, 750.f, 75.f, DestructMat::Concrete, {0.72f, 0.76f, 0.82f}, 0.0f});
      const int32_t tId = static_cast<int32_t>(stage.destructibles.size());
      DestructibleBlueprint top{colF, colS, {px, 5.55f, pz}, 0, {0.55f, 1.85f, 0.55f}, 700.f, 70.f, DestructMat::Concrete, {0.72f, 0.76f, 0.82f}, 0.0f};
      top.supportIds[0] = bId;
      stage.destructibles.push_back(top);
      if (i > 0) {
        DestructibleBlueprint bm{beamF, beamS, {px, 7.88f, pz - 3.0f}, 0, {0.52f, 0.48f, 3.20f}, 820.f, 85.f, DestructMat::Concrete, {0.55f, 0.58f, 0.64f}, 0.0f};
        bm.supportIds[0] = tId;
        bm.supportIds[1] = tId - 2 - (i > 1 ? 1 : 0);
        stage.destructibles.push_back(bm);
      }
    }
  }
  // 4 Derailed subway train sections parked along platform edge
  for (int i = 0; i < 4; ++i) {
    const float sx = (i % 2 == 0) ? -10.8f : 10.8f;
    const float sz = (i < 2) ? -5.0f : 5.5f;
    stage.destructibles.push_back({carF, carS, {sx, 1.75f, sz}, 0, {1.50f, 1.75f, 4.20f}, 1800.f, 120.f, DestructMat::Steel, {0.25f, 0.50f, 0.85f}, 0.2f});
  }
  for (int i = 0; i < 6; ++i) {
    stage.destructibles.push_back({benchF, benchS, {0.0f, 0.48f, -10.0f + static_cast<float>(i) * 4.0f}, 0, {1.30f, 0.48f, 0.45f}, 240.f, 45.f, DestructMat::Steel, {0.58f, 0.62f, 0.68f}, 0.0f});
  }
}

void buildStage03GlassSkyscraper(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 16.0f; stage.arenaHalfZ = 16.0f;
  MeshGen g;
  const MatStyle stFloor = makeStyle(0x283240u, PbrMaterial::SubwayTile, 0.25f, 0.22f, 0.25f);
  const MatStyle stSteel = makeStyle(0x3a4454u, PbrMaterial::BrushedSteel, 0.40f, 0.35f, 0.92f);
  const MatStyle stGlow  = makeStyle(0x68d8ffu, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 3.2f);
  const MatStyle stSkyB  = makeStyle(0x182234u, PbrMaterial::CurtainGlass, 0.12f, 0.25f, 0.55f);

  // Polished 42F granite-steel office deck + floating ceiling frame
  g.addBeveledBox({0, -0.45f, 0}, {16.5f, 0.45f, 16.5f}, 0.06f, stFloor);
  g.addBeveledBox({0, 9.2f, 0}, {16.5f, 0.45f, 16.5f}, 0.06f, stSteel);
  // Recessed linear ceiling light strips
  for (int x = -12; x <= 12; x += 6) {
    g.addBeveledBox({static_cast<float>(x), 8.70f, 0}, {0.22f, 0.08f, 14.0f}, 0.02f, stGlow);
  }
  // Distant panoramic night skyscraper towers surrounding the 42nd floor!
  for (int i = 0; i < 16; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 2.0f / 16.0f) + 0.18f;
    const float dist = 34.0f + static_cast<float>(i % 3) * 9.0f;
    const float tx = std::cos(a) * dist;
    const float tz = std::sin(a) * dist;
    const float th = 35.0f + static_cast<float>((i * 5) % 4) * 12.0f;
    g.addBeveledBox({tx, th * 0.25f - 18.0f, tz}, {3.8f, th * 0.5f, 3.8f}, 0.12f, stSkyB);
    g.addBeveledBox({tx, th * 0.75f - 18.0f, tz}, {3.9f, 0.35f, 3.9f}, 0.05f, (i % 2 == 0) ? stGlow : makeStyle(0xff4268u, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 3.2f));
  }
  stage.staticMesh = lib.registerMesh(g.out);

  // 20 Perimeter Floor-to-Ceiling Tempered Glass Curtain Panels + Interior Steel I-Columns + Marble Conference Monoliths!
  uint32_t glsF, glsS, colF, colS, deskF, deskS, beamF, beamS;
  makeDestructMeshPair(lib, {2.35f, 4.10f, 0.14f}, 0.03f, makeStyle(0x84d8ffu, PbrMaterial::CurtainGlass, 0.45f, 0.10f, 0.35f, 0.22f, 1.0f, true), glsF, glsS);
  makeDestructMeshPair(lib, {0.48f, 2.20f, 0.48f}, 0.06f, makeStyle(0x4c586cu, PbrMaterial::BrushedSteel, 0.55f, 0.32f, 0.92f), colF, colS, true);
  makeDestructMeshPair(lib, {2.10f, 0.52f, 0.95f}, 0.06f, makeStyle(0xd6dce6u, PbrMaterial::SubwayTile, 0.55f, 0.20f, 0.15f), deskF, deskS);
  makeDestructMeshPair(lib, {2.80f, 0.38f, 0.45f}, 0.04f, makeStyle(0x444e60u, PbrMaterial::BrushedSteel, 0.5f), beamF, beamS);

  // 18 Shatterable Glass Curtain-Wall Panels around 3 sides
  for (int i = 0; i < 6; ++i) {
    const float p = -12.5f + static_cast<float>(i) * 5.0f;
    stage.destructibles.push_back({glsF, glsS, {p, 4.10f, -15.6f}, 0, {2.35f, 4.10f, 0.14f}, 180.f, 35.f, DestructMat::Glass, {0.55f, 0.88f, 1.0f}, 0.8f, {-1,-1,-1,-1}, true});
    stage.destructibles.push_back({glsF, glsS, {-15.6f, 4.10f, p}, math::PI * 0.5f, {0.14f, 4.10f, 2.35f}, 180.f, 35.f, DestructMat::Glass, {0.55f, 0.88f, 1.0f}, 0.8f, {-1,-1,-1,-1}, true});
    stage.destructibles.push_back({glsF, glsS, { 15.6f, 4.10f, p}, math::PI * 0.5f, {0.14f, 4.10f, 2.35f}, 180.f, 35.f, DestructMat::Glass, {0.55f, 0.88f, 1.0f}, 0.8f, {-1,-1,-1,-1}, true});
  }
  // 8 Two-tier Structural Steel Columns supporting upper steel headers
  static constexpr float COLS[8][2] = {{-8,-8},{0,-8},{8,-8},{-8,0},{8,0},{-8,8},{0,8},{8,8}};
  int32_t colTopIds[8]{};
  for (int i = 0; i < 8; ++i) {
    const int32_t bId = static_cast<int32_t>(stage.destructibles.size());
    stage.destructibles.push_back({colF, colS, {COLS[i][0], 2.20f, COLS[i][1]}, 0, {0.48f, 2.20f, 0.48f}, 720.f, 75.f, DestructMat::Steel, {0.48f, 0.56f, 0.68f}, 0.1f});
    const int32_t tId = static_cast<int32_t>(stage.destructibles.size());
    DestructibleBlueprint top{colF, colS, {COLS[i][0], 6.60f, COLS[i][1]}, 0, {0.48f, 2.20f, 0.48f}, 680.f, 70.f, DestructMat::Steel, {0.48f, 0.56f, 0.68f}, 0.1f};
    top.supportIds[0] = bId;
    stage.destructibles.push_back(top);
    colTopIds[i] = tId;
  }
  // Marble executive tables & steel header beams inside the arena
  for (int i = 0; i < 6; ++i) {
    const float dx = (i % 2 == 0) ? -4.2f : 4.2f;
    const float dz = -4.5f + static_cast<float>(i / 2) * 4.8f;
    stage.destructibles.push_back({deskF, deskS, {dx, 0.52f, dz}, 0.2f * static_cast<float>(i), {2.10f, 0.52f, 0.95f}, 360.f, 50.f, DestructMat::Concrete, {0.82f, 0.85f, 0.90f}, 0.0f});
  }
  static constexpr int BEAM_LINKS[4][2] = {{0, 1}, {1, 2}, {5, 6}, {6, 7}};
  for (int i = 0; i < 4; ++i) {
    const int a = BEAM_LINKS[i][0], b = BEAM_LINKS[i][1];
    const float bx = 0.5f * (COLS[a][0] + COLS[b][0]);
    const float bz = 0.5f * (COLS[a][1] + COLS[b][1]);
    stage.destructibles.push_back({beamF, beamS, {bx, 8.95f, bz}, 0, {3.80f, 0.38f, 0.45f}, 500.f, 65.f, DestructMat::Steel, {0.42f, 0.50f, 0.62f}, 0.0f, {colTopIds[a], colTopIds[b], -1, -1}});
  }
}

void buildStage04SuspensionBridge(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 11.0f; stage.arenaHalfZ = 28.0f;
  MeshGen g;
  const MatStyle stRoad  = makeStyle(0x2c323cu, PbrMaterial::WetAsphalt, 0.20f, 0.35f, 0.20f);
  const MatStyle stTower = makeStyle(0xb83024u, PbrMaterial::BrushedSteel, 0.22f, 0.42f, 0.85f);
  const MatStyle stCable = makeStyle(0x747e8eu, PbrMaterial::BrushedSteel, 0.45f, 0.30f, 0.96f);
  const MatStyle stSea   = makeStyle(0x16324au, PbrMaterial::WetAsphalt, 0.10f, 0.14f, 0.35f, 0.0f, 1.0f, true);
  const MatStyle stBeacon= makeStyle(0xff4228u, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 4.0f);

  // Main continuous bridge spine + ocean surface far below
  g.addBeveledBox({0, -0.55f, 0}, {10.5f, 0.55f, 36.0f}, 0.06f, stRoad);
  g.addBeveledBox({0, -16.0f, 0}, {90.0f, 0.2f, 90.0f}, 0.0f, stSea);
  // Colossal Twin Vermilion Steel H-Towers at z = -15 and z = +15
  for (float tz : {-15.0f, 15.0f}) {
    g.addBeveledBox({-10.2f, 11.0f, tz}, {1.25f, 22.0f, 1.45f}, 0.14f, stTower);
    g.addBeveledBox({ 10.2f, 11.0f, tz}, {1.25f, 22.0f, 1.45f}, 0.14f, stTower);
    g.addBeveledBox({0, 14.5f, tz}, {10.0f, 1.15f, 1.10f}, 0.10f, stTower);
    g.addBeveledBox({0, 26.5f, tz}, {10.0f, 1.25f, 1.15f}, 0.10f, stTower);
    g.addEllipsoid({-10.2f, 33.4f, tz}, {0.42f, 0.42f, 0.42f}, 10, 8, stBeacon);
    g.addEllipsoid({ 10.2f, 33.4f, tz}, {0.42f, 0.42f, 0.42f}, 10, 8, stBeacon);
  }
  // Catenary main suspension cables + vertical suspender ropes!
  for (int side = -1; side <= 1; side += 2) {
    const float sx = static_cast<float>(side) * 10.0f;
    for (int i = 0; i < 12; ++i) {
      const float z0 = -15.0f + static_cast<float>(i) * 2.5f;
      const float z1 = z0 + 2.5f;
      auto cableY = [](float z) { const float u = z / 15.0f; return 6.5f + u * u * 23.0f; };
      const float y0 = cableY(z0), y1 = cableY(z1);
      g.addCylinder({sx, y0, z0}, {sx, y1, z1}, 0.26f, 0.26f, 8, stCable);
      g.addCylinder({sx, 0.0f, z0}, {sx, y0, z0}, 0.07f, 0.07f, 6, stCable);
    }
  }
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible bridge road deck plates, truss arches, guardrails, streetlamps & stalled armored trucks!
  uint32_t slabF, slabS, trussF, trussS, railF, railS, truckF, truckS;
  makeDestructMeshPair(lib, {3.80f, 0.36f, 2.40f}, 0.05f, makeStyle(0x3a404cu, PbrMaterial::WetAsphalt, 0.35f), slabF, slabS);
  makeDestructMeshPair(lib, {0.42f, 2.20f, 0.42f}, 0.05f, makeStyle(0xb83024u, PbrMaterial::BrushedSteel, 0.5f, 0.38f, 0.88f), trussF, trussS);
  makeDestructMeshPair(lib, {0.28f, 0.62f, 2.40f}, 0.04f, makeStyle(0x6e7682u, PbrMaterial::BrushedSteel, 0.5f), railF, railS);
  makeDestructMeshPair(lib, {1.25f, 1.15f, 3.20f}, 0.14f, makeStyle(0x364454u, PbrMaterial::ShippingContainer, 0.45f), truckF, truckS);

  // 16 Destructible Bridge Guardrail & Steel Truss Frames along both edges
  for (int side = -1; side <= 1; side += 2) {
    const float sx = static_cast<float>(side) * 9.2f;
    for (int i = 0; i < 6; ++i) {
      const float pz = -12.5f + static_cast<float>(i) * 5.0f;
      const int32_t pId = static_cast<int32_t>(stage.destructibles.size());
      stage.destructibles.push_back({trussF, trussS, {sx, 2.20f, pz}, 0, {0.42f, 2.20f, 0.42f}, 550.f, 70.f, DestructMat::Steel, {0.72f, 0.22f, 0.16f}, 0.0f});
      DestructibleBlueprint rl{railF, railS, {sx - static_cast<float>(side) * 0.45f, 0.62f, pz}, 0, {0.28f, 0.62f, 2.40f}, 240.f, 50.f, DestructMat::Steel, {0.55f, 0.60f, 0.66f}, 0.0f};
      rl.supportIds[0] = pId;
      stage.destructibles.push_back(rl);
    }
  }
  // 10 Shatterable Upper Deck Slabs + 6 Abandoned Heavy Trucks / Containers
  for (int i = 0; i < 10; ++i) {
    const float sx = (i % 2 == 0) ? -4.2f : 4.2f;
    const float sz = -10.0f + static_cast<float>(i / 2) * 5.0f;
    stage.destructibles.push_back({slabF, slabS, {sx, 0.22f, sz}, 0, {3.80f, 0.36f, 2.40f}, 1100.f, 85.f, DestructMat::Concrete, {0.38f, 0.42f, 0.48f}, 0.0f});
  }
  for (int i = 0; i < 6; ++i) {
    const float tx = (i % 2 == 0) ? -4.8f : 4.8f;
    const float tz = -9.5f + static_cast<float>(i) * 3.8f;
    stage.destructibles.push_back({truckF, truckS, {tx, 1.15f, tz}, (i % 2 == 0) ? 0.18f : -0.22f, {1.25f, 1.15f, 3.20f}, 1250.f, 90.f, DestructMat::Container, {0.42f, 0.48f, 0.56f}, 0.15f});
  }
}

void buildStage05SteelFoundry(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 16.0f; stage.arenaHalfZ = 18.0f;
  MeshGen g;
  const MatStyle stFloor = makeStyle(0x2d2a2au, PbrMaterial::BrushedSteel, 0.25f, 0.52f, 0.82f);
  const MatStyle stLava  = makeStyle(0xff6418u, PbrMaterial::MoltenFoundry, 0.35f, 0.25f, 0.15f, 3.4f);
  const MatStyle stIron  = makeStyle(0x3a3230u, PbrMaterial::MoltenFoundry, 0.28f, 0.65f, 0.75f, 0.25f);
  const MatStyle stCrane = makeStyle(0xd89422u, PbrMaterial::BrushedSteel, 0.35f, 0.42f, 0.85f);

  // Heavy steel grate deck flanking a blazing central molten-steel channel!
  g.addBeveledBox({-9.5f, -0.5f, 0}, {7.5f, 0.5f, 22.0f}, 0.06f, stFloor);
  g.addBeveledBox({ 9.5f, -0.5f, 0}, {7.5f, 0.5f, 22.0f}, 0.06f, stFloor);
  g.addBeveledBox({0, -0.42f, -12.0f}, {16.0f, 0.42f, 5.5f}, 0.05f, stFloor);
  g.addBeveledBox({0, -0.42f,  12.0f}, {16.0f, 0.42f, 5.5f}, 0.05f, stFloor);
  g.addBeveledBox({0, -0.35f,   0.0f}, { 4.2f, 0.35f, 4.5f}, 0.05f, stFloor); // central smelting bridge
  g.addBeveledBox({0, -1.05f,   0.0f}, { 3.5f, 0.25f, 22.0f}, 0.02f, stLava);  // blazing molten steel trough!
  // Giant Blast Furnace Silos & Overhead Yellow Gantry Crane
  for (int side = -1; side <= 1; side += 2) {
    const float sx = static_cast<float>(side) * 16.2f;
    for (float sz : {-11.0f, 0.0f, 11.0f}) {
      g.addCylinder({sx, 0, sz}, {sx, 14.5f, sz}, 2.6f, 2.2f, 14, stIron);
      g.addTorus({sx, 5.5f, sz}, 2.55f, 0.24f, 16, 6, stLava, math::rotateX(math::PI * 0.5f));
    }
  }
  g.addBeveledBox({0, 11.8f, -4.0f}, {17.0f, 0.85f, 1.25f}, 0.08f, stCrane);
  g.addBeveledBox({0, 11.8f,  6.0f}, {17.0f, 0.85f, 1.25f}, 0.08f, stCrane);
  g.addBeveledBox({0, 13.5f,  0.0f}, {18.0f, 0.4f, 22.0f}, 0.05f, stIron);
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible Furnace Support Columns, Overhead Catwalk Beams, Molten Ladle Crucibles & Slag Ingot Stacks!
  uint32_t colF, colS, beamF, beamS, ladF, ladS, ingF, ingS;
  makeDestructMeshPair(lib, {0.60f, 2.20f, 0.60f}, 0.06f, makeStyle(0x4c403cu, PbrMaterial::BrushedSteel, 0.45f, 0.45f, 0.90f), colF, colS, true, 0xd89422u);
  makeDestructMeshPair(lib, {0.55f, 0.45f, 3.60f}, 0.05f, makeStyle(0xc8841eu, PbrMaterial::BrushedSteel, 0.45f), beamF, beamS);
  makeDestructMeshPair(lib, {1.15f, 1.25f, 1.15f}, 0.14f, makeStyle(0x52342au, PbrMaterial::MoltenFoundry, 0.55f, 0.45f, 0.65f, 1.35f), ladF, ladS);
  makeDestructMeshPair(lib, {1.35f, 0.62f, 0.72f}, 0.06f, makeStyle(0x785038u, PbrMaterial::BrushedSteel, 0.6f, 0.35f, 0.92f), ingF, ingS);

  for (int side = -1; side <= 1; side += 2) {
    const float px = static_cast<float>(side) * 7.8f;
    for (int i = 0; i < 4; ++i) {
      const float pz = -9.0f + static_cast<float>(i) * 6.0f;
      const int32_t bId = static_cast<int32_t>(stage.destructibles.size());
      stage.destructibles.push_back({colF, colS, {px, 2.20f, pz}, 0, {0.60f, 2.20f, 0.60f}, 850.f, 80.f, DestructMat::Steel, {0.95f, 0.45f, 0.14f}, 0.8f});
      const int32_t tId = static_cast<int32_t>(stage.destructibles.size());
      DestructibleBlueprint top{colF, colS, {px, 6.60f, pz}, 0, {0.60f, 2.20f, 0.60f}, 800.f, 75.f, DestructMat::Steel, {0.95f, 0.45f, 0.14f}, 0.8f};
      top.supportIds[0] = bId;
      stage.destructibles.push_back(top);
      if (i > 0) {
        DestructibleBlueprint bm{beamF, beamS, {px, 9.25f, pz - 3.0f}, 0, {0.55f, 0.45f, 3.60f}, 900.f, 85.f, DestructMat::Steel, {0.92f, 0.62f, 0.18f}, 0.4f};
        bm.supportIds[0] = tId;
        bm.supportIds[1] = tId - 2 - (i > 1 ? 1 : 0);
        stage.destructibles.push_back(bm);
      }
    }
  }
  // Glowing molten crucibles + stacked steel ingots (2-tier!)
  for (int i = 0; i < 6; ++i) {
    const float lx = (i % 2 == 0) ? -4.8f : 4.8f;
    const float lz = -6.5f + static_cast<float>(i / 2) * 6.5f;
    stage.destructibles.push_back({ladF, ladS, {lx, 1.25f, lz}, 0, {1.15f, 1.25f, 1.15f}, 1100.f, 75.f, DestructMat::Steel, {1.0f, 0.42f, 0.08f}, 2.2f});
  }
  for (int i = 0; i < 6; ++i) {
    const float ix = (i % 2 == 0) ? -11.5f : 11.5f;
    const float iz = -6.0f + static_cast<float>(i / 2) * 6.0f;
    const int32_t bId = static_cast<int32_t>(stage.destructibles.size());
    stage.destructibles.push_back({ingF, ingS, {ix, 0.62f, iz}, 0.15f, {1.35f, 0.62f, 0.72f}, 600.f, 60.f, DestructMat::Steel, {0.65f, 0.50f, 0.35f}, 0.2f});
    DestructibleBlueprint up{ingF, ingS, {ix, 1.86f, iz}, -0.10f, {1.35f, 0.62f, 0.72f}, 550.f, 55.f, DestructMat::Steel, {0.65f, 0.50f, 0.35f}, 0.2f};
    up.supportIds[0] = bId;
    stage.destructibles.push_back(up);
  }
}

void buildStage06DamSpillway(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 16.0f; stage.arenaHalfZ = 20.0f;
  MeshGen g;
  const MatStyle stDam   = makeStyle(0x7c828au, PbrMaterial::ReinforcedConcrete, 0.16f, 0.78f, 0.05f);
  const MatStyle stWater = makeStyle(0x46b8e8u, PbrMaterial::CurtainGlass, 0.22f, 0.08f, 0.22f, 0.32f, 1.0f, true);
  const MatStyle stGate  = makeStyle(0x3a5470u, PbrMaterial::BrushedSteel, 0.35f, 0.42f, 0.88f);

  // Massive Concrete Spillway Apron + Towering Curved Dam Wall behind (-Z) + Roaring Water Sheet!
  g.addBeveledBox({0, -0.55f, 0}, {22.0f, 0.55f, 24.0f}, 0.08f, stDam);
  g.addBeveledBox({0, 11.5f, -18.5f}, {26.0f, 12.5f, 3.6f}, 0.16f, stDam);
  g.addBeveledBox({-20.0f, 8.0f, 0}, {2.4f, 9.0f, 24.0f}, 0.14f, stDam);
  g.addBeveledBox({ 20.0f, 8.0f, 0}, {2.4f, 9.0f, 24.0f}, 0.14f, stDam);
  // Three massive spillway floodgate chutes with translucent cascading water
  for (float gx : {-8.5f, 0.0f, 8.5f}) {
    g.addBeveledBox({gx, 14.5f, -14.8f}, {3.2f, 3.5f, 0.45f}, 0.06f, stGate);
    g.addBeveledBox({gx,  5.5f, -13.6f}, {2.8f, 6.5f, 0.35f}, 0.04f, stWater, math::rotateX(-0.24f));
  }
  g.addBeveledBox({0, 0.05f, -10.5f}, {17.5f, 0.06f, 4.5f}, 0.02f, stWater);
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible Concrete Spillway Buttress Piers (3-tier pyramids!), Turbine Housings & Spillway Bridge Girders!
  uint32_t pierF, pierS, capF, capS, turbF, turbS, wallF, wallS;
  makeDestructMeshPair(lib, {0.92f, 1.55f, 1.45f}, 0.08f, makeStyle(0x888e96u, PbrMaterial::ReinforcedConcrete, 0.35f), pierF, pierS, true);
  makeDestructMeshPair(lib, {3.40f, 0.52f, 1.25f}, 0.06f, makeStyle(0x6e7680u, PbrMaterial::ReinforcedConcrete, 0.35f), capF, capS);
  makeDestructMeshPair(lib, {1.35f, 1.45f, 1.35f}, 0.14f, makeStyle(0x3a5878u, PbrMaterial::BrushedSteel, 0.45f, 0.35f, 0.90f), turbF, turbS);
  makeDestructMeshPair(lib, {1.60f, 0.95f, 0.55f}, 0.06f, makeStyle(0x7a8088u, PbrMaterial::ReinforcedConcrete, 0.45f), wallF, wallS);

  // 4 Massive 2-Tier Spillway Buttresses with Overhead Inspection Walkway Slabs!
  int32_t prevPierTop[2] = {-1, -1};
  const float rowZ[2] = {-7.5f, 2.5f};
  for (int i = 0; i < 4; ++i) {
    const float bx = -10.5f + static_cast<float>(i) * 7.0f;
    for (int rz = 0; rz < 2; ++rz) {
      const float bz = rowZ[rz];
      const int32_t bId = static_cast<int32_t>(stage.destructibles.size());
      stage.destructibles.push_back({pierF, pierS, {bx, 1.55f, bz}, 0, {0.92f, 1.55f, 1.45f}, 1100.f, 85.f, DestructMat::Concrete, {0.68f, 0.72f, 0.76f}, 0.0f});
      const int32_t tId = static_cast<int32_t>(stage.destructibles.size());
      DestructibleBlueprint top{pierF, pierS, {bx, 4.65f, bz}, 0, {0.92f, 1.55f, 1.45f}, 980.f, 80.f, DestructMat::Concrete, {0.68f, 0.72f, 0.76f}, 0.0f};
      top.supportIds[0] = bId;
      stage.destructibles.push_back(top);
      if (prevPierTop[rz] >= 0) {
        DestructibleBlueprint span{capF, capS, {bx - 3.5f, 6.72f, bz}, 0, {3.40f, 0.52f, 1.25f}, 1200.f, 90.f, DestructMat::Concrete, {0.62f, 0.66f, 0.72f}, 0.0f};
        span.supportIds[0] = tId;
        span.supportIds[1] = prevPierTop[rz];
        stage.destructibles.push_back(span);
      }
      prevPierTop[rz] = tId;
    }
  }
  // Hydro-turbines + concrete baffle blocks across spillway floor
  for (int i = 0; i < 6; ++i) {
    const float x = -10.0f + static_cast<float>(i) * 4.0f;
    stage.destructibles.push_back({wallF, wallS, {x, 0.95f, 8.8f}, 0, {1.60f, 0.95f, 0.55f}, 680.f, 65.f, DestructMat::Concrete, {0.66f, 0.70f, 0.74f}, 0.0f});
  }
  for (int i = 0; i < 4; ++i) {
    const float x = (i % 2 == 0) ? -13.2f : 13.2f;
    const float z = (i < 2) ? -3.0f : 6.0f;
    stage.destructibles.push_back({turbF, turbS, {x, 1.45f, z}, 0, {1.35f, 1.45f, 1.35f}, 1350.f, 95.f, DestructMat::Steel, {0.35f, 0.55f, 0.78f}, 0.1f});
  }
}

void buildStage07MistyShrine(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 15.0f; stage.arenaHalfZ = 22.0f;
  MeshGen g;
  const MatStyle stStone = makeStyle(0x6c7276u, PbrMaterial::ShrineTimberStone, 0.30f, 0.85f, 0.02f);
  const MatStyle stWood  = makeStyle(0x3a281eu, PbrMaterial::ShrineTimberStone, 0.40f, 0.75f, 0.04f);
  const MatStyle stCliff = makeStyle(0x36423au, PbrMaterial::BasaltCavern, 0.18f, 0.88f, 0.04f);
  const MatStyle stLanG  = makeStyle(0xffbe52u, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 3.6f);

  // Flagstone temple avenue + mossy cliff valley walls + grand hilltop sanctuary hall
  g.addBeveledBox({0, -0.5f, 0}, {16.0f, 0.5f, 28.0f}, 0.06f, stStone);
  g.addBeveledBox({-19.0f, 6.5f, 0}, {5.0f, 8.5f, 28.0f}, 0.25f, stCliff);
  g.addBeveledBox({ 19.0f, 6.5f, 0}, {5.0f, 8.5f, 28.0f}, 0.25f, stCliff);
  // Ancient Grand Shrine Pavilion at Z = -20
  g.addBeveledBox({0, 1.2f, -21.0f}, {12.0f, 1.2f, 5.5f}, 0.10f, stStone);
  g.addBeveledBox({0, 5.2f, -21.5f}, {9.5f, 3.2f, 4.2f}, 0.10f, stWood);
  g.addBeveledBox({0, 5.0f, -17.2f}, {3.2f, 2.2f, 0.15f}, 0.03f, stLanG);
  g.addBeveledBox({0, 9.2f, -21.5f}, {12.8f, 1.1f, 6.2f}, 0.18f, makeStyle(0x28303au, PbrMaterial::ShrineTimberStone, 0.35f));
  g.addBeveledBox({0, 10.6f, -21.5f}, {9.8f, 0.85f, 4.2f}, 0.14f, makeStyle(0x28303au, PbrMaterial::ShrineTimberStone, 0.35f));
  // Giant ancient cedar tree trunks on flanks
  for (int side = -1; side <= 1; side += 2) {
    for (float tz : {-14.0f, -4.0f, 6.0f, 14.0f}) {
      const float tx = static_cast<float>(side) * 13.5f;
      g.addCylinder({tx, 0, tz}, {tx, 16.0f, tz}, 0.95f, 0.55f, 10, stWood);
      g.addEllipsoid({tx, 13.5f, tz}, {4.2f, 3.8f, 4.2f}, 10, 8, makeStyle(0x20442cu, PbrMaterial::ShrineTimberStone, 0.45f));
    }
  }
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible Vermilion Torii Colonnade (6 Full 3-Piece Torii Gates — 2 pillars supporting each top lintel!), Stone Lanterns & Carved Balustrades!
  uint32_t tColF, tColS, tLinF, tLinS, lanF, lanS, balF, balS;
  makeDestructMeshPair(lib, {0.42f, 2.80f, 0.42f}, 0.06f, makeStyle(0xc2281eu, PbrMaterial::ShrineTimberStone, 0.55f), tColF, tColS, true, 0x1e1a18u);
  makeDestructMeshPair(lib, {5.60f, 0.44f, 0.52f}, 0.08f, makeStyle(0xb8241au, PbrMaterial::ShrineTimberStone, 0.40f), tLinF, tLinS, true, 0xd8a846u);
  makeDestructMeshPair(lib, {0.52f, 1.35f, 0.52f}, 0.07f, makeStyle(0x747c78u, PbrMaterial::ShrineTimberStone, 0.55f), lanF, lanS, true, 0xffbe52u);
  makeDestructMeshPair(lib, {0.45f, 0.72f, 2.10f}, 0.06f, makeStyle(0x6e7472u, PbrMaterial::ShrineTimberStone, 0.5f), balF, balS);

  // 6 Full Load-Bearing Torii Gates marching down the misty approach!
  for (int i = 0; i < 6; ++i) {
    const float gz = -13.0f + static_cast<float>(i) * 5.2f;
    const int32_t lId = static_cast<int32_t>(stage.destructibles.size());
    stage.destructibles.push_back({tColF, tColS, {-4.2f, 2.80f, gz}, 0, {0.42f, 2.80f, 0.42f}, 420.f, 65.f, DestructMat::Wood, {0.78f, 0.16f, 0.10f}, 0.0f});
    const int32_t rId = static_cast<int32_t>(stage.destructibles.size());
    stage.destructibles.push_back({tColF, tColS, { 4.2f, 2.80f, gz}, 0, {0.42f, 2.80f, 0.42f}, 420.f, 65.f, DestructMat::Wood, {0.78f, 0.16f, 0.10f}, 0.0f});
    DestructibleBlueprint lintel{tLinF, tLinS, {0.0f, 6.04f, gz}, 0, {5.60f, 0.44f, 0.52f}, 560.f, 75.f, DestructMat::Wood, {0.82f, 0.22f, 0.12f}, 0.0f};
    lintel.supportIds[0] = lId;
    lintel.supportIds[1] = rId;
    stage.destructibles.push_back(lintel);
  }
  // 12 Glowing Stone Lanterns + 8 Stone Balustrades
  for (int i = 0; i < 12; ++i) {
    const float lx = (i % 2 == 0) ? -7.8f : 7.8f;
    const float lz = -12.5f + static_cast<float>(i / 2) * 5.0f;
    stage.destructibles.push_back({lanF, lanS, {lx, 1.35f, lz}, 0, {0.52f, 1.35f, 0.52f}, 340.f, 50.f, DestructMat::Concrete, {0.95f, 0.72f, 0.35f}, 1.2f});
  }
  for (int i = 0; i < 8; ++i) {
    const float bx = (i % 2 == 0) ? -10.4f : 10.4f;
    const float bz = -9.0f + static_cast<float>(i / 2) * 6.0f;
    stage.destructibles.push_back({balF, balS, {bx, 0.72f, bz}, 0, {0.45f, 0.72f, 2.10f}, 480.f, 60.f, DestructMat::Concrete, {0.55f, 0.60f, 0.56f}, 0.0f});
  }
}

void buildStage08SubterraneanCavern(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 16.0f; stage.arenaHalfZ = 18.0f;
  MeshGen g;
  const MatStyle stRock = makeStyle(0x3a404cu, PbrMaterial::BasaltCavern, 0.18f, 0.85f, 0.08f);
  const MatStyle stCrys = makeStyle(0x38e4ffu, PbrMaterial::CurtainGlass, 0.45f, 0.12f, 0.25f, 1.9f);
  const MatStyle stMagm = makeStyle(0xff4a18u, PbrMaterial::MoltenFoundry, 0.25f, 0.30f, 0.10f, 3.0f);

  // Basalt stone plateau floating above a glowing magma abyss + vaulted cavern ceiling dome!
  g.addBeveledBox({0, -0.65f, 0}, {17.0f, 0.65f, 19.0f}, 0.25f, stRock);
  g.addBeveledBox({0, -8.5f, 0}, {50.0f, 0.4f, 50.0f}, 0.0f, stMagm);
  // Cavern outer walls & jagged ceiling dome
  for (int i = 0; i < 12; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 2.0f / 12.0f);
    const float cx = std::cos(a) * 23.0f;
    const float cz = std::sin(a) * 24.0f;
    g.addCylinder({cx, -8.0f, cz}, {cx * 0.86f, 16.5f, cz * 0.86f}, 4.8f, 3.6f, 8, stRock);
    if (i % 2 == 0) {
      g.addCylinder({cx * 0.78f, 0.0f, cz * 0.78f}, {cx * 0.74f, 8.5f, cz * 0.74f}, 1.4f, 0.15f, 6, stCrys);
    }
  }
  g.addBeveledBox({0, 15.8f, 0}, {26.0f, 1.4f, 26.0f}, 0.4f, stRock);
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible Luminous Quartz Crystal Spires, 2-Tier Basalt Rock Arches & Hanging Stalactites!
  uint32_t cryF, cryS, basF, basS, archF, archS;
  makeDestructMeshPair(lib, {0.65f, 2.40f, 0.65f}, 0.12f, makeStyle(0x42ecffu, PbrMaterial::CurtainGlass, 0.55f, 0.10f, 0.25f, 1.6f), cryF, cryS);
  makeDestructMeshPair(lib, {0.95f, 1.85f, 0.95f}, 0.16f, makeStyle(0x4c5260u, PbrMaterial::BasaltCavern, 0.35f), basF, basS);
  makeDestructMeshPair(lib, {3.80f, 0.72f, 1.15f}, 0.16f, makeStyle(0x464c5au, PbrMaterial::BasaltCavern, 0.35f), archF, archS);

  // 4 Massive Stone Arch Bridges (2 pillars + lintel span) + 18 Glowing Crystal Pillars!
  for (int i = 0; i < 4; ++i) {
    const float az = -10.5f + static_cast<float>(i) * 7.0f;
    const int32_t lId = static_cast<int32_t>(stage.destructibles.size());
    stage.destructibles.push_back({basF, basS, {-6.2f, 1.85f, az}, 0.2f, {0.95f, 1.85f, 0.95f}, 1150.f, 80.f, DestructMat::Concrete, {0.42f, 0.46f, 0.54f}, 0.0f});
    const int32_t rId = static_cast<int32_t>(stage.destructibles.size());
    stage.destructibles.push_back({basF, basS, { 6.2f, 1.85f, az}, -0.2f, {0.95f, 1.85f, 0.95f}, 1150.f, 80.f, DestructMat::Concrete, {0.42f, 0.46f, 0.54f}, 0.0f});
    DestructibleBlueprint sp{archF, archS, {0.0f, 4.42f, az}, 0, {3.80f, 0.72f, 1.15f}, 1400.f, 95.f, DestructMat::Concrete, {0.45f, 0.48f, 0.56f}, 0.0f};
    sp.supportIds[0] = lId; sp.supportIds[1] = rId;
    stage.destructibles.push_back(sp);
  }
  for (int i = 0; i < 16; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 2.0f / 16.0f) + 0.15f;
    const float rad = (i % 2 == 0) ? 9.5f : 5.2f;
    const float cx = std::cos(a) * rad;
    const float cz = std::sin(a) * rad * 1.1f;
    stage.destructibles.push_back({cryF, cryS, {cx, 2.40f, cz}, a, {0.65f, 2.40f, 0.65f}, 520.f, 55.f, DestructMat::Crystal, {0.35f, 0.92f, 1.0f}, 2.2f});
  }
  // 8 Hanging Stalactites that drop when arches shake!
  for (int i = 0; i < 8; ++i) {
    const float sx = -9.0f + static_cast<float>(i % 4) * 6.0f;
    const float sz = (i < 4) ? -5.0f : 5.0f;
    DestructibleBlueprint stc{cryF, cryS, {sx, 11.2f, sz}, 0.4f, {0.65f, 2.40f, 0.65f}, 600.f, 45.f, DestructMat::Crystal, {0.48f, 0.86f, 1.0f}, 1.8f};
    stc.supportIds[0] = (i % 4) * 3; // linked to cavern arches!
    stage.destructibles.push_back(stc);
  }
}

void buildStage09ContainerPort(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 18.0f; stage.arenaHalfZ = 22.0f;
  MeshGen g;
  const MatStyle stDock  = makeStyle(0x303640u, PbrMaterial::WetAsphalt, 0.18f, 0.30f, 0.22f);
  const MatStyle stCrane = makeStyle(0xd83226u, PbrMaterial::BrushedSteel, 0.25f, 0.42f, 0.85f);
  const MatStyle stFlood = makeStyle(0xd8f0ffu, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 4.0f);
  const MatStyle stOcean = makeStyle(0x122638u, PbrMaterial::WetAsphalt, 0.12f, 0.12f, 0.35f, 0.0f, 1.0f, true);

  // Rain-drenched concrete cargo quay + storm-tossed ocean + colossal container gantry cranes!
  g.addBeveledBox({0, -0.5f, 0}, {24.0f, 0.5f, 30.0f}, 0.06f, stDock);
  g.addBeveledBox({0, -3.5f, -38.0f}, {90.0f, 0.3f, 28.0f}, 0.0f, stOcean);
  for (float cx : {-16.0f, 16.0f}) {
    g.addBeveledBox({cx, 10.5f, -15.0f}, {0.85f, 11.0f, 0.85f}, 0.08f, stCrane);
    g.addBeveledBox({cx, 10.5f,  -5.0f}, {0.85f, 11.0f, 0.85f}, 0.08f, stCrane);
    g.addBeveledBox({cx, 18.0f, -10.0f}, {1.2f, 1.2f, 22.0f}, 0.10f, stCrane);
    g.addBeveledBox({cx, 19.2f,  -5.0f}, {1.8f, 0.45f, 0.45f}, 0.04f, stFlood);
  }
  // Overhead steel floodlight bridge
  g.addBeveledBox({0, 16.5f, -14.0f}, {18.0f, 0.8f, 0.8f}, 0.06f, stCrane);
  for (float fx : {-10.0f, -3.5f, 3.5f, 10.0f}) {
    g.addBeveledBox({fx, 15.8f, -13.6f}, {0.9f, 0.35f, 0.3f}, 0.04f, stFlood);
  }
  stage.staticMesh = lib.registerMesh(g.out);

  // 4-Color Corrugated Shipping Containers Stacked 3 Tiers High for Massive Domino Chain Collapse!
  uint32_t cRedF, cRedS, cBluF, cBluS, cOrgF, cOrgS, cGrnF, cGrnS;
  makeDestructMeshPair(lib, {1.25f, 1.28f, 3.05f}, 0.07f, makeStyle(0xc42c24u, PbrMaterial::ShippingContainer, 0.40f), cRedF, cRedS);
  makeDestructMeshPair(lib, {1.25f, 1.28f, 3.05f}, 0.07f, makeStyle(0x26548eu, PbrMaterial::ShippingContainer, 0.40f), cBluF, cBluS);
  makeDestructMeshPair(lib, {1.25f, 1.28f, 3.05f}, 0.07f, makeStyle(0xd8741cu, PbrMaterial::ShippingContainer, 0.40f), cOrgF, cOrgS);
  makeDestructMeshPair(lib, {1.25f, 1.28f, 3.05f}, 0.07f, makeStyle(0x286e4au, PbrMaterial::ShippingContainer, 0.40f), cGrnF, cGrnS);

  const uint32_t cFull[4] = {cRedF, cBluF, cOrgF, cGrnF};
  const uint32_t cShrd[4] = {cRedS, cBluS, cOrgS, cGrnS};
  const math::Vec3 cCols[4] = {{0.82f, 0.18f, 0.14f}, {0.18f, 0.42f, 0.78f}, {0.90f, 0.48f, 0.12f}, {0.18f, 0.56f, 0.35f}};

  // 14 Multi-Tier Container Stacks flanking & crisscrossing the storm cargo yard (42 total destructible containers!)
  int colorIdx = 0;
  for (int side = -1; side <= 1; side += 2) {
    for (int row = 0; row < 2; ++row) {
      const float cx = static_cast<float>(side) * (6.8f + static_cast<float>(row) * 3.2f);
      for (int col = 0; col < 3; ++col) {
        const float cz = -9.0f + static_cast<float>(col) * 8.2f;
        int32_t prevId = -1;
        const int tiers = (row == 0) ? 3 : 2;
        for (int t = 0; t < tiers; ++t) {
          const int ci = (colorIdx++) & 3;
          const int32_t curId = static_cast<int32_t>(stage.destructibles.size());
          DestructibleBlueprint bp{cFull[ci], cShrd[ci], {cx, 1.28f + static_cast<float>(t) * 2.58f, cz},
                                   0.0f, {1.25f, 1.28f, 3.05f}, 1400.f, 75.f, DestructMat::Container, cCols[ci], 0.0f};
          bp.supportIds[0] = prevId;
          stage.destructibles.push_back(bp);
          prevId = curId;
        }
      }
    }
  }
  // 6 Central tactical cover containers angled across the arena
  for (int i = 0; i < 6; ++i) {
    const int ci = (colorIdx++) & 3;
    const float cx = (i % 2 == 0) ? -2.8f : 2.8f;
    const float cz = -6.5f + static_cast<float>(i / 2) * 6.8f;
    stage.destructibles.push_back({cFull[ci], cShrd[ci], {cx, 1.28f, cz}, (i % 2 == 0) ? 0.38f : -0.35f, {1.25f, 1.28f, 3.05f}, 1250.f, 65.f, DestructMat::Container, cCols[ci], 0.0f});
  }
}

void buildStage10RooftopHelipad(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 16.0f; stage.arenaHalfZ = 16.0f;
  MeshGen g;
  const MatStyle stRoof  = makeStyle(0x343a44u, PbrMaterial::WetAsphalt, 0.22f, 0.34f, 0.18f);
  const MatStyle stPad   = makeStyle(0x282e38u, PbrMaterial::ReinforcedConcrete, 0.25f, 0.42f, 0.12f);
  const MatStyle stYel   = makeStyle(0xf0b822u, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.25f, 0.1f, 2.2f);
  const MatStyle stEdge  = makeStyle(0x28e4ffu, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.15f, 0.1f, 3.4f);
  const MatStyle stTower = makeStyle(0x1b2232u, PbrMaterial::CurtainGlass, 0.14f, 0.22f, 0.55f);

  // 300m-high rooftop deck + elevated circular H-Pad + glowing perimeter lights + sea of surrounding skyscrapers!
  g.addBeveledBox({0, -1.5f, 0}, {17.5f, 1.5f, 17.5f}, 0.12f, stRoof);
  g.addCylinder({0, 0.0f, 0}, {0, 0.22f, 0}, 8.6f, 8.8f, 28, stPad);
  g.addTorus({0, 0.26f, 0}, 8.0f, 0.14f, 28, 6, stYel, math::rotateX(math::PI * 0.5f));
  // Illuminated giant 'H' helipad mark
  g.addBeveledBox({-2.2f, 0.26f, 0}, {0.42f, 0.04f, 3.6f}, 0.01f, stYel);
  g.addBeveledBox({ 2.2f, 0.26f, 0}, {0.42f, 0.04f, 3.6f}, 0.01f, stYel);
  g.addBeveledBox({ 0.0f, 0.26f, 0}, {2.2f, 0.04f, 0.42f}, 0.01f, stYel);
  // Perimeter beacon strips
  for (int i = 0; i < 12; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 2.0f / 12.0f);
    g.addEllipsoid({std::cos(a) * 15.8f, 0.45f, std::sin(a) * 15.8f}, {0.25f, 0.25f, 0.25f}, 8, 6, stEdge);
  }
  // Distant towering metropolis skyline below horizon
  for (int i = 0; i < 18; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 2.0f / 18.0f);
    const float d = 32.0f + static_cast<float>(i % 3) * 10.0f;
    const float h = 28.0f + static_cast<float>((i * 7) % 5) * 8.0f;
    g.addBeveledBox({std::cos(a) * d, -22.0f + h * 0.35f, std::sin(a) * d}, {4.2f, h * 0.5f, 4.2f}, 0.12f, stTower);
  }
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible Concrete Parapet Walls, HVAC Units, Radar Communication Towers & Steel Antenna Masts!
  uint32_t paraF, paraS, hvacF, hvacS, mastF, mastS, dishF, dishS;
  makeDestructMeshPair(lib, {2.80f, 0.78f, 0.48f}, 0.06f, makeStyle(0x626874u, PbrMaterial::ReinforcedConcrete, 0.45f), paraF, paraS);
  makeDestructMeshPair(lib, {1.45f, 1.10f, 1.35f}, 0.10f, makeStyle(0x525c6au, PbrMaterial::BrushedSteel, 0.50f, 0.42f, 0.85f), hvacF, hvacS);
  makeDestructMeshPair(lib, {0.42f, 3.60f, 0.42f}, 0.05f, makeStyle(0xc83028u, PbrMaterial::BrushedSteel, 0.55f), mastF, mastS, true, 0xf2f4f8u);
  makeDestructMeshPair(lib, {1.65f, 1.65f, 0.45f}, 0.10f, makeStyle(0xd8e0eau, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.25f, 0.75f, 0.4f), dishF, dishS);

  // 20 Perimeter Parapet Walls
  for (int i = 0; i < 5; ++i) {
    const float p = -12.0f + static_cast<float>(i) * 6.0f;
    stage.destructibles.push_back({paraF, paraS, {p, 0.78f, -16.2f}, 0, {2.80f, 0.78f, 0.48f}, 620.f, 60.f, DestructMat::Concrete, {0.58f, 0.62f, 0.68f}, 0.0f});
    stage.destructibles.push_back({paraF, paraS, {p, 0.78f,  16.2f}, 0, {2.80f, 0.78f, 0.48f}, 620.f, 60.f, DestructMat::Concrete, {0.58f, 0.62f, 0.68f}, 0.0f});
    stage.destructibles.push_back({paraF, paraS, {-16.2f, 0.78f, p}, math::PI * 0.5f, {0.48f, 0.78f, 2.80f}, 620.f, 60.f, DestructMat::Concrete, {0.58f, 0.62f, 0.68f}, 0.0f});
    stage.destructibles.push_back({paraF, paraS, { 16.2f, 0.78f, p}, math::PI * 0.5f, {0.48f, 0.78f, 2.80f}, 620.f, 60.f, DestructMat::Concrete, {0.58f, 0.62f, 0.68f}, 0.0f});
  }
  // 4 Corner Communication Mast Towers supporting Giant Radar Dishes + 12 Rooftop HVAC / Generator Units
  static constexpr float CORNERS[4][2] = {{-12.2f, -12.2f}, {12.2f, -12.2f}, {-12.2f, 12.2f}, {12.2f, 12.2f}};
  for (int i = 0; i < 4; ++i) {
    const int32_t mId = static_cast<int32_t>(stage.destructibles.size());
    stage.destructibles.push_back({mastF, mastS, {CORNERS[i][0], 3.60f, CORNERS[i][1]}, 0, {0.42f, 3.60f, 0.42f}, 750.f, 70.f, DestructMat::Steel, {0.86f, 0.24f, 0.18f}, 0.2f});
    DestructibleBlueprint dish{dishF, dishS, {CORNERS[i][0], 8.20f, CORNERS[i][1]}, static_cast<float>(i) * 1.57f, {1.65f, 1.65f, 0.45f}, 450.f, 55.f, DestructMat::Titanium, {0.82f, 0.88f, 0.96f}, 0.5f};
    dish.supportIds[0] = mId;
    stage.destructibles.push_back(dish);
  }
  for (int i = 0; i < 8; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 0.25f) + 0.35f;
    stage.destructibles.push_back({hvacF, hvacS, {std::cos(a) * 11.4f, 1.10f, std::sin(a) * 11.4f}, a, {1.45f, 1.10f, 1.35f}, 780.f, 65.f, DestructMat::Steel, {0.48f, 0.54f, 0.62f}, 0.0f});
  }
}

void buildStage11OrbitalElevator(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 15.0f; stage.arenaHalfZ = 15.0f;
  MeshGen g;
  const MatStyle stTit  = makeStyle(0xbac6d8u, PbrMaterial::OrbitalTitaniumCore, 0.25f, 0.28f, 0.92f, 0.35f);
  const MatStyle stDark = makeStyle(0x283042u, PbrMaterial::TacticalCarbonArmor, 0.28f, 0.35f, 0.85f);
  const MatStyle stCyan = makeStyle(0x30e8ffu, PbrMaterial::OrbitalTitaniumCore, 0.5f, 0.14f, 0.2f, 3.6f);
  const MatStyle stGold = makeStyle(0xffc23eu, PbrMaterial::BrushedSteel, 0.35f, 0.22f, 0.96f, 0.4f);

  // Hexagonal Orbital Climber Deck soaring up the Colossal Carbon-Nanotube Tether Shaft!
  g.addCylinder({0, -1.2f, 0}, {0, 0.0f, 0}, 15.8f, 16.2f, 6, stDark);
  g.addTorus({0, 0.12f, 0}, 14.5f, 0.22f, 24, 6, stCyan, math::rotateX(math::PI * 0.5f));
  // Colossal vertical orbital tether tower rising into deep space behind Z = -16
  g.addCylinder({0, -45.0f, -17.5f}, {0, 65.0f, -17.5f}, 4.8f, 4.8f, 12, stTit);
  for (int y = -16; y <= 32; y += 8) {
    g.addTorus({0, static_cast<float>(y), -17.5f}, 5.4f, 0.35f, 20, 8, stGold, math::rotateX(math::PI * 0.5f));
  }
  // Swept Solar Collector Wings flanking the climber platform
  for (int s = -1; s <= 1; s += 2) {
    const float fs = static_cast<float>(s);
    g.addBeveledBox({fs * 23.0f, 2.5f, -4.0f}, {7.5f, 0.28f, 4.5f}, 0.06f, makeStyle(0x1c4a8au, PbrMaterial::CurtainGlass, 0.45f, 0.12f, 0.65f, 0.25f),
                    math::rotateZ(fs * 0.16f));
    g.addBeveledBox({fs * 23.0f, 2.5f, -4.0f}, {7.8f, 0.34f, 0.35f}, 0.04f, stGold, math::rotateZ(fs * 0.16f));
  }
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible Orbital Titanium Pylons, Solar Wing Braces, Energy Conduits & Hexagonal Armor Bulkheads!
  uint32_t pylF, pylS, conF, conS, blkF, blkS, wingF, wingS;
  makeDestructMeshPair(lib, {0.72f, 2.45f, 0.72f}, 0.08f, makeStyle(0xc6d4e6u, PbrMaterial::OrbitalTitaniumCore, 0.45f, 0.26f, 0.90f, 0.65f), pylF, pylS, true, 0x30e8ffu);
  makeDestructMeshPair(lib, {2.80f, 0.48f, 0.58f}, 0.06f, makeStyle(0x38e2ffu, PbrMaterial::OrbitalTitaniumCore, 0.50f, 0.20f, 0.75f, 1.8f), conF, conS);
  makeDestructMeshPair(lib, {1.75f, 1.25f, 0.62f}, 0.08f, makeStyle(0x3a465cu, PbrMaterial::TacticalCarbonArmor, 0.50f), blkF, blkS, true, 0xffc23eu);
  makeDestructMeshPair(lib, {2.40f, 1.85f, 0.26f}, 0.05f, makeStyle(0x2878d8u, PbrMaterial::CurtainGlass, 0.45f, 0.14f, 0.65f, 0.45f), wingF, wingS);

  // 12 Ring Pylons + 6 Energy Bridges + 12 Armor Bulkheads + 8 Auxiliary Solar Fins
  for (int i = 0; i < 12; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 2.0f / 12.0f);
    const float px = std::cos(a) * 11.2f, pz = std::sin(a) * 11.2f;
    const int32_t pId = static_cast<int32_t>(stage.destructibles.size());
    stage.destructibles.push_back({pylF, pylS, {px, 2.45f, pz}, -a, {0.72f, 2.45f, 0.72f}, 820.f, 75.f, DestructMat::Titanium, {0.55f, 0.88f, 1.0f}, 1.4f});
    if (i % 2 == 1) {
      const float ma = a - math::PI / 12.0f;
      DestructibleBlueprint br{conF, conS, {std::cos(ma) * 11.2f, 5.38f, std::sin(ma) * 11.2f}, -ma + math::PI * 0.5f,
                               {2.80f, 0.48f, 0.58f}, 640.f, 65.f, DestructMat::Titanium, {0.35f, 0.92f, 1.0f}, 2.2f};
      br.supportIds[0] = pId;
      br.supportIds[1] = pId - 1;
      stage.destructibles.push_back(br);
    }
  }
  for (int i = 0; i < 12; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 2.0f / 12.0f) + 0.26f;
    stage.destructibles.push_back({blkF, blkS, {std::cos(a) * 6.8f, 1.25f, std::sin(a) * 6.8f}, -a, {1.75f, 1.25f, 0.62f}, 680.f, 60.f, DestructMat::Titanium, {0.42f, 0.50f, 0.64f}, 0.25f});
  }
  for (int i = 0; i < 8; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 0.25f);
    stage.destructibles.push_back({wingF, wingS, {std::cos(a) * 13.8f, 2.1f, std::sin(a) * 13.8f}, -a, {2.40f, 1.85f, 0.26f}, 420.f, 50.f, DestructMat::Glass, {0.32f, 0.76f, 1.0f}, 1.0f});
  }
}

void buildStage12CoreChamberDawn(Ep2AssetLibrary& lib, Ep2StageAssets& stage) {
  stage.floorY = 0.0f; stage.arenaHalfX = 16.0f; stage.arenaHalfZ = 16.0f;
  MeshGen g;
  const MatStyle stObs  = makeStyle(0x1e1c28u, PbrMaterial::OrbitalTitaniumCore, 0.24f, 0.26f, 0.88f, 0.55f);
  const MatStyle stGold = makeStyle(0xf2ba44u, PbrMaterial::BrushedSteel, 0.30f, 0.20f, 0.96f, 0.65f);
  const MatStyle stCore = makeStyle(0xff5a22u, PbrMaterial::OrbitalTitaniumCore, 0.45f, 0.12f, 0.15f, 3.8f);

  // Monumental Circular Singularity Reactor Arena + Concentric Tilted Containment Gyro-Rings overhead!
  g.addCylinder({0, -1.0f, 0}, {0, 0.0f, 0}, 16.5f, 17.0f, 24, stObs);
  g.addTorus({0, 0.08f, 0}, 6.2f, 0.14f, 28, 6, stGold, math::rotateX(math::PI * 0.5f));
  g.addTorus({0, 0.08f, 0}, 12.8f, 0.18f, 32, 6, stCore, math::rotateX(math::PI * 0.5f));
  // Overhead colossal reactor containment rings
  g.addTorus({0, 12.5f, -4.0f}, 12.5f, 0.55f, 32, 10, stObs, math::eulerXYZ(0.45f, 0.25f, 0.0f));
  g.addTorus({0, 12.5f, -4.0f},  9.4f, 0.36f, 28, 8, stGold, math::eulerXYZ(-0.55f, 0.40f, 0.2f));
  g.addTorus({0, 12.5f, -4.0f},  6.6f, 0.22f, 24, 6, stCore, math::eulerXYZ(0.95f, -0.35f, 0.4f));
  stage.staticMesh = lib.registerMesh(g.out);

  // Destructible Obsidian-Gold Singularity Monoliths (2-tier + crowning ring arcs) + Energy Conduits!
  uint32_t monF, monS, arcF, arcS, nodF, nodS;
  makeDestructMeshPair(lib, {0.82f, 2.35f, 0.82f}, 0.09f, makeStyle(0x282438u, PbrMaterial::OrbitalTitaniumCore, 0.40f, 0.24f, 0.90f, 0.85f), monF, monS, true, 0xf2ba44u);
  makeDestructMeshPair(lib, {3.10f, 0.55f, 0.72f}, 0.07f, makeStyle(0xe8ae3au, PbrMaterial::BrushedSteel, 0.40f, 0.22f, 0.95f, 0.8f), arcF, arcS);
  makeDestructMeshPair(lib, {0.72f, 1.65f, 0.72f}, 0.12f, makeStyle(0xff4c1eu, PbrMaterial::OrbitalTitaniumCore, 0.50f, 0.16f, 0.4f, 2.5f), nodF, nodS);

  // 12 Two-Tier Containment Monoliths + 6 Crown Arch Beams + 12 Inner Energy Conduit Nodes (42 destructibles!)
  for (int i = 0; i < 12; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 2.0f / 12.0f);
    const float mx = std::cos(a) * 11.8f, mz = std::sin(a) * 11.8f;
    const int32_t bId = static_cast<int32_t>(stage.destructibles.size());
    stage.destructibles.push_back({monF, monS, {mx, 2.35f, mz}, -a, {0.82f, 2.35f, 0.82f}, 1050.f, 80.f, DestructMat::Titanium, {0.95f, 0.68f, 0.24f}, 1.4f});
    const int32_t tId = static_cast<int32_t>(stage.destructibles.size());
    DestructibleBlueprint top{monF, monS, {mx, 7.05f, mz}, -a, {0.82f, 2.35f, 0.82f}, 960.f, 75.f, DestructMat::Titanium, {0.95f, 0.68f, 0.24f}, 1.4f};
    top.supportIds[0] = bId;
    stage.destructibles.push_back(top);
    if (i % 2 == 1) {
      const float ma = a - math::PI / 12.0f;
      DestructibleBlueprint arc{arcF, arcS, {std::cos(ma) * 11.8f, 9.95f, std::sin(ma) * 11.8f}, -ma + math::PI * 0.5f,
                                {3.10f, 0.55f, 0.72f}, 1150.f, 85.f, DestructMat::Titanium, {1.0f, 0.76f, 0.28f}, 1.8f};
      arc.supportIds[0] = tId;
      arc.supportIds[1] = tId - 2;
      stage.destructibles.push_back(arc);
    }
  }
  for (int i = 0; i < 12; ++i) {
    const float a = static_cast<float>(i) * (math::PI * 2.0f / 12.0f) + 0.26f;
    stage.destructibles.push_back({nodF, nodS, {std::cos(a) * 6.4f, 1.65f, std::sin(a) * 6.4f}, -a, {0.72f, 1.65f, 0.72f}, 540.f, 55.f, DestructMat::Crystal, {1.0f, 0.42f, 0.14f}, 2.8f});
  }
}

} // namespace

uint32_t Ep2AssetLibrary::registerMesh(const PbrBuiltMesh& m, bool castsShadow) {
  PbrMeshEntry entry{};
  entry.castsShadow = castsShadow;
  if (!m.opaqueIndices.empty()) {
    entry.opaque.vertexOffset = static_cast<int32_t>(allOpaqueVerts.size());
    entry.opaque.firstIndex = static_cast<uint32_t>(allOpaqueIndices.size());
    entry.opaque.indexCount = static_cast<uint32_t>(m.opaqueIndices.size());
    allOpaqueVerts.insert(allOpaqueVerts.end(), m.opaqueVerts.begin(), m.opaqueVerts.end());
    allOpaqueIndices.insert(allOpaqueIndices.end(), m.opaqueIndices.begin(), m.opaqueIndices.end());
  }
  if (!m.transIndices.empty()) {
    entry.translucent.vertexOffset = static_cast<int32_t>(allTransVerts.size());
    entry.translucent.firstIndex = static_cast<uint32_t>(allTransIndices.size());
    entry.translucent.indexCount = static_cast<uint32_t>(m.transIndices.size());
    allTransVerts.insert(allTransVerts.end(), m.transVerts.begin(), m.transVerts.end());
    allTransIndices.insert(allTransIndices.end(), m.transIndices.begin(), m.transIndices.end());
  }
  const uint32_t id = static_cast<uint32_t>(meshes.size());
  meshes.push_back(entry);
  return id;
}

Ep2AssetLibrary buildAllEp2Assets(uint32_t textureBaseSize) {
  Ep2AssetLibrary lib;
  lib.allOpaqueVerts.reserve(240000);
  lib.allOpaqueIndices.reserve(420000);
  lib.allTransVerts.reserve(24000);
  lib.allTransIndices.reserve(48000);

  // 1. Pre-bake 12-layer high-resolution mipmapped PBR texture arrays
  lib.textureBank = generatePbrTextureBank(textureBaseSize);

  // 2. Build all 11 sculpted multi-part PBR articulated fighter rigs
  for (uint32_t i = 0; i < EP2_FIGHTER_COUNT; ++i) {
    lib.fighters[i] = buildFighterRig(lib, i);
  }

  // 3. Build all 12 distinct architectural stages & structural destruction graphs
  buildStage01RainyDowntown(lib, lib.stages[0]);
  buildStage02SubwayStation(lib, lib.stages[1]);
  buildStage03GlassSkyscraper(lib, lib.stages[2]);
  buildStage04SuspensionBridge(lib, lib.stages[3]);
  buildStage05SteelFoundry(lib, lib.stages[4]);
  buildStage06DamSpillway(lib, lib.stages[5]);
  buildStage07MistyShrine(lib, lib.stages[6]);
  buildStage08SubterraneanCavern(lib, lib.stages[7]);
  buildStage09ContainerPort(lib, lib.stages[8]);
  buildStage10RooftopHelipad(lib, lib.stages[9]);
  buildStage11OrbitalElevator(lib, lib.stages[10]);
  buildStage12CoreChamberDawn(lib, lib.stages[11]);

  return lib;
}

} // namespace ie10::ep2
