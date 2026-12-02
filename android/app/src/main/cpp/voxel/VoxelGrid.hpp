#pragma once
#include "../core/Math3D.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ie10::voxel {

enum class MatKind : uint8_t {
  Matte = 0,
  Metal = 1,
  Emissive = 2,
  Translucent = 3,
};

struct VoxelVertex {
  float px, py, pz;
  float nx, ny, nz;
  float r, g, b, ao;
  float rough, metal, emissive, matFlags;
};

static_assert(sizeof(VoxelVertex) == 56, "VoxelVertex must be tightly packed 56 bytes");

struct VfxVertex {
  float px, py, pz;
  float nx, ny, nz;
  float r, g, b, mode;
};

struct DebrisVertex {
  float px, py, pz;
  float nx, ny, nz;
};

struct BuiltMesh {
  std::vector<VoxelVertex> opaqueVerts;
  std::vector<uint32_t> opaqueIndices;
  std::vector<VoxelVertex> translucentVerts;
  std::vector<uint32_t> translucentIndices;
  uint32_t voxelCount = 0;
};

class VoxelGrid {
public:
  struct Cell {
    float r, g, b;
    MatKind kind;
  };

  void set(float fx, float fy, float fz, uint32_t hexColor, MatKind kind = MatKind::Matte, float variation = 0.035f) {
    const int32_t x = static_cast<int32_t>(std::lround(fx));
    const int32_t y = static_cast<int32_t>(std::lround(fy));
    const int32_t z = static_cast<int32_t>(std::lround(fz));
    math::Vec3 col = math::hexToLinear(hexColor);
    if (variation > 0.0f) {
      const float jitter = 1.0f + (hash3(x, y, z) - 0.5f) * 2.0f * variation;
      col.x = std::clamp(col.x * jitter, 0.0f, 1.0f);
      col.y = std::clamp(col.y * jitter, 0.0f, 1.0f);
      col.z = std::clamp(col.z * jitter, 0.0f, 1.0f);
    }
    cells_[packKey(x, y, z)] = Cell{col.x, col.y, col.z, kind};
  }

  void remove(float fx, float fy, float fz) {
    const int32_t x = static_cast<int32_t>(std::lround(fx));
    const int32_t y = static_cast<int32_t>(std::lround(fy));
    const int32_t z = static_cast<int32_t>(std::lround(fz));
    cells_.erase(packKey(x, y, z));
  }

  void box(float x0, float y0, float z0, float x1, float y1, float z1, uint32_t hexColor,
           MatKind kind = MatKind::Matte, float variation = 0.035f) {
    const int32_t minX = static_cast<int32_t>(std::lround(std::min(x0, x1)));
    const int32_t maxX = static_cast<int32_t>(std::lround(std::max(x0, x1)));
    const int32_t minY = static_cast<int32_t>(std::lround(std::min(y0, y1)));
    const int32_t maxY = static_cast<int32_t>(std::lround(std::max(y0, y1)));
    const int32_t minZ = static_cast<int32_t>(std::lround(std::min(z0, z1)));
    const int32_t maxZ = static_cast<int32_t>(std::lround(std::max(z0, z1)));
    for (int32_t x = minX; x <= maxX; ++x)
      for (int32_t y = minY; y <= maxY; ++y)
        for (int32_t z = minZ; z <= maxZ; ++z)
          set(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), hexColor, kind, variation);
  }

  void clearBox(float x0, float y0, float z0, float x1, float y1, float z1) {
    const int32_t minX = static_cast<int32_t>(std::lround(std::min(x0, x1)));
    const int32_t maxX = static_cast<int32_t>(std::lround(std::max(x0, x1)));
    const int32_t minY = static_cast<int32_t>(std::lround(std::min(y0, y1)));
    const int32_t maxY = static_cast<int32_t>(std::lround(std::max(y0, y1)));
    const int32_t minZ = static_cast<int32_t>(std::lround(std::min(z0, z1)));
    const int32_t maxZ = static_cast<int32_t>(std::lround(std::max(z0, z1)));
    for (int32_t x = minX; x <= maxX; ++x)
      for (int32_t y = minY; y <= maxY; ++y)
        for (int32_t z = minZ; z <= maxZ; ++z)
          cells_.erase(packKey(x, y, z));
  }

  void ellipsoid(float cx, float cy, float cz, float rx, float ry, float rz, uint32_t hexColor,
                 MatKind kind = MatKind::Matte, float variation = 0.035f) {
    const int32_t minX = static_cast<int32_t>(std::floor(cx - rx));
    const int32_t maxX = static_cast<int32_t>(std::ceil(cx + rx));
    const int32_t minY = static_cast<int32_t>(std::floor(cy - ry));
    const int32_t maxY = static_cast<int32_t>(std::ceil(cy + ry));
    const int32_t minZ = static_cast<int32_t>(std::floor(cz - rz));
    const int32_t maxZ = static_cast<int32_t>(std::ceil(cz + rz));
    for (int32_t x = minX; x <= maxX; ++x) {
      for (int32_t y = minY; y <= maxY; ++y) {
        for (int32_t z = minZ; z <= maxZ; ++z) {
          const float dx = (static_cast<float>(x) - cx) / std::max(0.001f, rx);
          const float dy = (static_cast<float>(y) - cy) / std::max(0.001f, ry);
          const float dz = (static_cast<float>(z) - cz) / std::max(0.001f, rz);
          if (dx * dx + dy * dy + dz * dz <= 1.02f) {
            set(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), hexColor, kind, variation);
          }
        }
      }
    }
  }

  void cylinderY(float cx, float y0, float y1, float cz, float rx, float rz, uint32_t hexColor,
                 MatKind kind = MatKind::Matte, float variation = 0.035f) {
    const int32_t minY = static_cast<int32_t>(std::lround(std::min(y0, y1)));
    const int32_t maxY = static_cast<int32_t>(std::lround(std::max(y0, y1)));
    const int32_t minX = static_cast<int32_t>(std::floor(cx - rx));
    const int32_t maxX = static_cast<int32_t>(std::ceil(cx + rx));
    const int32_t minZ = static_cast<int32_t>(std::floor(cz - rz));
    const int32_t maxZ = static_cast<int32_t>(std::ceil(cz + rz));
    for (int32_t y = minY; y <= maxY; ++y) {
      for (int32_t x = minX; x <= maxX; ++x) {
        for (int32_t z = minZ; z <= maxZ; ++z) {
          const float dx = (static_cast<float>(x) - cx) / std::max(0.001f, rx);
          const float dz = (static_cast<float>(z) - cz) / std::max(0.001f, rz);
          if (dx * dx + dz * dz <= 1.02f) {
            set(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), hexColor, kind, variation);
          }
        }
      }
    }
  }

  BuiltMesh build(float voxelSize, math::Vec3 pivot = {0, 0, 0}, float emissiveBoost = 2.4f) const {
    struct FaceDef {
      int dir[3];
      int corners[4][3];
      int uAxis[3];
      int vAxis[3];
      float shade;
    };
    static constexpr FaceDef FACES[6] = {
      {{ 1, 0, 0}, {{1,0,0},{1,1,0},{1,1,1},{1,0,1}}, {0,1,0}, {0,0,1}, 0.94f},
      {{-1, 0, 0}, {{0,0,1},{0,1,1},{0,1,0},{0,0,0}}, {0,1,0}, {0,0,-1}, 0.88f},
      {{ 0, 1, 0}, {{0,1,1},{1,1,1},{1,1,0},{0,1,0}}, {1,0,0}, {0,0,-1}, 1.00f},
      {{ 0,-1, 0}, {{0,0,0},{1,0,0},{1,0,1},{0,0,1}}, {1,0,0}, {0,0,1}, 0.68f},
      {{ 0, 0, 1}, {{1,0,1},{1,1,1},{0,1,1},{0,0,1}}, {-1,0,0}, {0,1,0}, 0.96f},
      {{ 0, 0,-1}, {{0,0,0},{0,1,0},{1,1,0},{1,0,0}}, {1,0,0}, {0,1,0}, 0.84f},
    };
    static constexpr float AO_TABLE[4] = {0.52f, 0.72f, 0.88f, 1.0f};

    BuiltMesh out;
    out.voxelCount = static_cast<uint32_t>(cells_.size());

    auto isOpaqueAt = [&](int32_t x, int32_t y, int32_t z) -> bool {
      auto it = cells_.find(packKey(x, y, z));
      return it != cells_.end() && it->second.kind != MatKind::Translucent;
    };

    for (const auto& [key, cell] : cells_) {
      int32_t vx, vy, vz;
      unpackKey(key, vx, vy, vz);

      const bool isTrans = (cell.kind == MatKind::Translucent);
      auto& verts = isTrans ? out.translucentVerts : out.opaqueVerts;
      auto& inds = isTrans ? out.translucentIndices : out.opaqueIndices;

      float rough = 0.78f, metal = 0.06f, emiss = 0.0f, flags = 0.0f;
      if (cell.kind == MatKind::Metal) {
        rough = 0.24f; metal = 0.82f;
      } else if (cell.kind == MatKind::Emissive) {
        rough = 0.15f; metal = 0.0f; emiss = emissiveBoost;
      } else if (cell.kind == MatKind::Translucent) {
        rough = 0.18f; metal = 0.15f; emiss = 0.35f; flags = 1.0f;
      }

      for (int fi = 0; fi < 6; ++fi) {
        const auto& face = FACES[fi];
        const int32_t nx = vx + face.dir[0];
        const int32_t ny = vy + face.dir[1];
        const int32_t nz = vz + face.dir[2];

        auto nit = cells_.find(packKey(nx, ny, nz));
        if (nit != cells_.end()) {
          if (!isTrans && nit->second.kind != MatKind::Translucent) continue;
          if (isTrans && nit->second.kind == MatKind::Translucent) continue;
        }

        const uint32_t baseIdx = static_cast<uint32_t>(verts.size());
        float cornerAo[4];
        for (int ci = 0; ci < 4; ++ci) {
          const int cx = face.corners[ci][0];
          const int cy = face.corners[ci][1];
          const int cz = face.corners[ci][2];

          const float px = (static_cast<float>(vx + cx) - pivot.x - 0.5f) * voxelSize;
          const float py = (static_cast<float>(vy + cy) - pivot.y) * voxelSize;
          const float pz = (static_cast<float>(vz + cz) - pivot.z - 0.5f) * voxelSize;

          // 4-neighbor corner ambient occlusion in face tangent plane
          float ao = 1.0f;
          if (cell.kind != MatKind::Emissive) {
            const int su = (face.uAxis[0] * (cx * 2 - 1) + face.uAxis[1] * (cy * 2 - 1) + face.uAxis[2] * (cz * 2 - 1));
            const int sv = (face.vAxis[0] * (cx * 2 - 1) + face.vAxis[1] * (cy * 2 - 1) + face.vAxis[2] * (cz * 2 - 1));
            const int s1x = nx + face.uAxis[0] * su;
            const int s1y = ny + face.uAxis[1] * su;
            const int s1z = nz + face.uAxis[2] * su;
            const int s2x = nx + face.vAxis[0] * sv;
            const int s2y = ny + face.vAxis[1] * sv;
            const int s2z = nz + face.vAxis[2] * sv;
            const int crx = nx + face.uAxis[0] * su + face.vAxis[0] * sv;
            const int cry = ny + face.uAxis[1] * su + face.vAxis[1] * sv;
            const int crz = nz + face.uAxis[2] * su + face.vAxis[2] * sv;
            const int s1 = isOpaqueAt(s1x, s1y, s1z) ? 1 : 0;
            const int s2 = isOpaqueAt(s2x, s2y, s2z) ? 1 : 0;
            const int cr = isOpaqueAt(crx, cry, crz) ? 1 : 0;
            const int occ = (s1 && s2) ? 0 : (3 - (s1 + s2 + cr));
            ao = AO_TABLE[occ] * face.shade;
          }
          cornerAo[ci] = ao;

          verts.push_back(VoxelVertex{
            px, py, pz,
            static_cast<float>(face.dir[0]), static_cast<float>(face.dir[1]), static_cast<float>(face.dir[2]),
            cell.r, cell.g, cell.b, ao,
            rough, metal, emiss, flags
          });
        }

        // Flip diagonal to avoid AO interpolation artifacts (exact match to Three.js VoxelMesher!)
        // Wait: ensure CCW winding outward normal matches face.dir!
        // Check (c1-c0) x (c2-c0) for +X: (0,1,0)x(0,1,1) = (1,0,0) => CCW is (0,1,2) and (0,2,3)!
        if (cornerAo[0] + cornerAo[2] > cornerAo[1] + cornerAo[3]) {
          inds.push_back(baseIdx + 0); inds.push_back(baseIdx + 1); inds.push_back(baseIdx + 2);
          inds.push_back(baseIdx + 0); inds.push_back(baseIdx + 2); inds.push_back(baseIdx + 3);
        } else {
          inds.push_back(baseIdx + 1); inds.push_back(baseIdx + 2); inds.push_back(baseIdx + 3);
          inds.push_back(baseIdx + 1); inds.push_back(baseIdx + 3); inds.push_back(baseIdx + 0);
        }
      }
    }

    return out;
  }

  static void appendTransformed(BuiltMesh& dst, const BuiltMesh& src, const math::Mat4& xform) {
    auto appendList = [&](std::vector<VoxelVertex>& dv, std::vector<uint32_t>& di,
                          const std::vector<VoxelVertex>& sv, const std::vector<uint32_t>& si) {
      const uint32_t base = static_cast<uint32_t>(dv.size());
      dv.reserve(dv.size() + sv.size());
      di.reserve(di.size() + si.size());
      for (const auto& v : sv) {
        const math::Vec3 p = xform.transformPoint({v.px, v.py, v.pz});
        const math::Vec3 n = math::normalize({
          xform.m[0]*v.nx + xform.m[4]*v.ny + xform.m[8]*v.nz,
          xform.m[1]*v.nx + xform.m[5]*v.ny + xform.m[9]*v.nz,
          xform.m[2]*v.nx + xform.m[6]*v.ny + xform.m[10]*v.nz
        });
        VoxelVertex nv = v;
        nv.px = p.x; nv.py = p.y; nv.pz = p.z;
        nv.nx = n.x; nv.ny = n.y; nv.nz = n.z;
        dv.push_back(nv);
      }
      for (uint32_t idx : si) di.push_back(base + idx);
    };
    appendList(dst.opaqueVerts, dst.opaqueIndices, src.opaqueVerts, src.opaqueIndices);
    appendList(dst.translucentVerts, dst.translucentIndices, src.translucentVerts, src.translucentIndices);
    dst.voxelCount += src.voxelCount;
  }

private:
  static constexpr int64_t OFFSET = 1048576;
  static uint64_t packKey(int32_t x, int32_t y, int32_t z) {
    return (static_cast<uint64_t>(x + OFFSET) & 0x1FFFFFULL)
         | ((static_cast<uint64_t>(y + OFFSET) & 0x1FFFFFULL) << 21)
         | ((static_cast<uint64_t>(z + OFFSET) & 0x1FFFFFULL) << 42);
  }
  static void unpackKey(uint64_t k, int32_t& x, int32_t& y, int32_t& z) {
    x = static_cast<int32_t>(k & 0x1FFFFFULL) - static_cast<int32_t>(OFFSET);
    y = static_cast<int32_t>((k >> 21) & 0x1FFFFFULL) - static_cast<int32_t>(OFFSET);
    z = static_cast<int32_t>((k >> 42) & 0x1FFFFFULL) - static_cast<int32_t>(OFFSET);
  }
  static float hash3(int32_t x, int32_t y, int32_t z) {
    uint32_t n = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + static_cast<uint32_t>(z) * 2147483647u;
    n ^= (n >> 13);
    n *= 1274126177u;
    return static_cast<float>(n ^ (n >> 16)) / 4294967295.0f;
  }

  std::unordered_map<uint64_t, Cell> cells_;
};

} // namespace ie10::voxel
