#include "PbrTextureBank.hpp"
#include <algorithm>
#include <cmath>

namespace ie10::ep2 {

namespace {

inline uint8_t toByte(float v) {
  return static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

inline uint32_t hash2i(int x, int y, uint32_t seed) {
  uint32_t h = static_cast<uint32_t>(x) * 374761393u
             + static_cast<uint32_t>(y) * 668265263u
             + seed * 1442695041u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}

inline float hash2f(int x, int y, uint32_t seed) {
  return static_cast<float>(hash2i(x, y, seed) & 0xFFFFu) * (1.0f / 65535.0f);
}

inline float valueNoiseTile(float u, float v, int period, uint32_t seed) {
  const float x = u * static_cast<float>(period);
  const float y = v * static_cast<float>(period);
  const int ix = static_cast<int>(std::floor(x));
  const int iy = static_cast<int>(std::floor(y));
  const float fx = x - static_cast<float>(ix);
  const float fy = y - static_cast<float>(iy);
  const float sx = fx * fx * (3.0f - 2.0f * fx);
  const float sy = fy * fy * (3.0f - 2.0f * fy);

  const int x0 = ((ix % period) + period) % period;
  const int y0 = ((iy % period) + period) % period;
  const int x1 = (x0 + 1) % period;
  const int y1 = (y0 + 1) % period;

  const float a = hash2f(x0, y0, seed);
  const float b = hash2f(x1, y0, seed);
  const float c = hash2f(x0, y1, seed);
  const float d = hash2f(x1, y1, seed);
  return (a + (b - a) * sx) * (1.0f - sy) + (c + (d - c) * sx) * sy;
}

inline float fbmTile(float u, float v, int basePeriod, int octaves, uint32_t seed) {
  float sum = 0.0f;
  float amp = 0.5f;
  float norm = 0.0f;
  int p = basePeriod;
  for (int i = 0; i < octaves; ++i) {
    sum += valueNoiseTile(u, v, p, seed + static_cast<uint32_t>(i * 97)) * amp;
    norm += amp;
    p <<= 1;
    amp *= 0.5f;
  }
  return sum / std::max(0.0001f, norm);
}

inline float voronoiEdgeTile(float u, float v, int cells, uint32_t seed) {
  const float gx = u * static_cast<float>(cells);
  const float gy = v * static_cast<float>(cells);
  const int cx = static_cast<int>(std::floor(gx));
  const int cy = static_cast<int>(std::floor(gy));
  float f1 = 10.0f;
  float f2 = 10.0f;
  for (int oy = -1; oy <= 1; ++oy) {
    for (int ox = -1; ox <= 1; ++ox) {
      const int nx = cx + ox;
      const int ny = cy + oy;
      const int wx = ((nx % cells) + cells) % cells;
      const int wy = ((ny % cells) + cells) % cells;
      const float px = static_cast<float>(nx) + 0.15f + 0.70f * hash2f(wx, wy, seed);
      const float py = static_cast<float>(ny) + 0.15f + 0.70f * hash2f(wx, wy, seed + 53u);
      const float dx = px - gx;
      const float dy = py - gy;
      const float d = std::sqrt(dx * dx + dy * dy);
      if (d < f1) {
        f2 = f1;
        f1 = d;
      } else if (d < f2) {
        f2 = d;
      }
    }
  }
  return std::clamp(f2 - f1, 0.0f, 1.0f);
}

MipLevelData downsampleRgba(const MipLevelData& src, bool isNormal) {
  MipLevelData dst;
  dst.width = std::max(1u, src.width >> 1);
  dst.height = std::max(1u, src.height >> 1);
  dst.rgba.resize(static_cast<size_t>(dst.width) * dst.height * 4u);

  for (uint32_t y = 0; y < dst.height; ++y) {
    const uint32_t sy0 = std::min(src.height - 1, y * 2);
    const uint32_t sy1 = std::min(src.height - 1, y * 2 + 1);
    for (uint32_t x = 0; x < dst.width; ++x) {
      const uint32_t sx0 = std::min(src.width - 1, x * 2);
      const uint32_t sx1 = std::min(src.width - 1, x * 2 + 1);
      const size_t i00 = (static_cast<size_t>(sy0) * src.width + sx0) * 4u;
      const size_t i10 = (static_cast<size_t>(sy0) * src.width + sx1) * 4u;
      const size_t i01 = (static_cast<size_t>(sy1) * src.width + sx0) * 4u;
      const size_t i11 = (static_cast<size_t>(sy1) * src.width + sx1) * 4u;
      const size_t di = (static_cast<size_t>(y) * dst.width + x) * 4u;

      if (isNormal) {
        float nx = 0.0f, ny = 0.0f, nz = 0.0f;
        const size_t idxs[4] = {i00, i10, i01, i11};
        for (size_t id : idxs) {
          nx += (static_cast<float>(src.rgba[id + 0]) / 255.0f) * 2.0f - 1.0f;
          ny += (static_cast<float>(src.rgba[id + 1]) / 255.0f) * 2.0f - 1.0f;
          nz += (static_cast<float>(src.rgba[id + 2]) / 255.0f) * 2.0f - 1.0f;
        }
        const float len = std::max(0.0001f, std::sqrt(nx * nx + ny * ny + nz * nz));
        dst.rgba[di + 0] = toByte((nx / len) * 0.5f + 0.5f);
        dst.rgba[di + 1] = toByte((ny / len) * 0.5f + 0.5f);
        dst.rgba[di + 2] = toByte((nz / len) * 0.5f + 0.5f);
        dst.rgba[di + 3] = 255u;
      } else {
        for (int c = 0; c < 4; ++c) {
          const uint32_t sum = static_cast<uint32_t>(src.rgba[i00 + c])
                             + static_cast<uint32_t>(src.rgba[i10 + c])
                             + static_cast<uint32_t>(src.rgba[i01 + c])
                             + static_cast<uint32_t>(src.rgba[i11 + c]);
          dst.rgba[di + c] = static_cast<uint8_t>((sum + 2u) >> 2);
        }
      }
    }
  }
  return dst;
}

void buildNormalFromHeight(const std::vector<float>& height, uint32_t sz, float strength, MipLevelData& out) {
  out.width = sz;
  out.height = sz;
  out.rgba.resize(static_cast<size_t>(sz) * sz * 4u);
  const int n = static_cast<int>(sz);
  auto H = [&](int x, int y) -> float {
    const int wx = ((x % n) + n) % n;
    const int wy = ((y % n) + n) % n;
    return height[static_cast<size_t>(wy) * sz + static_cast<size_t>(wx)];
  };
  for (int y = 0; y < n; ++y) {
    for (int x = 0; x < n; ++x) {
      const float tl = H(x - 1, y - 1), t = H(x, y - 1), tr = H(x + 1, y - 1);
      const float l = H(x - 1, y), r = H(x + 1, y);
      const float bl = H(x - 1, y + 1), b = H(x, y + 1), br = H(x + 1, y + 1);
      const float dx = (tr + 2.0f * r + br) - (tl + 2.0f * l + bl);
      const float dy = (bl + 2.0f * b + br) - (tl + 2.0f * t + tr);
      float nx = -dx * strength;
      float ny = -dy * strength;
      float nz = 1.0f;
      const float invLen = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz);
      nx *= invLen; ny *= invLen; nz *= invLen;
      const size_t idx = (static_cast<size_t>(y) * sz + static_cast<size_t>(x)) * 4u;
      out.rgba[idx + 0] = toByte(nx * 0.5f + 0.5f);
      out.rgba[idx + 1] = toByte(ny * 0.5f + 0.5f);
      out.rgba[idx + 2] = toByte(nz * 0.5f + 0.5f);
      out.rgba[idx + 3] = 255u;
    }
  }
}

void generateMaterialLayer(PbrMaterial mat, uint32_t sz, MipLevelData& alb, MipLevelData& nrm, MipLevelData& orm) {
  alb.width = sz; alb.height = sz;
  orm.width = sz; orm.height = sz;
  alb.rgba.resize(static_cast<size_t>(sz) * sz * 4u);
  orm.rgba.resize(static_cast<size_t>(sz) * sz * 4u);
  std::vector<float> height(static_cast<size_t>(sz) * sz, 0.5f);

  const float invSz = 1.0f / static_cast<float>(sz);
  float normalStrength = 2.4f;

  for (uint32_t y = 0; y < sz; ++y) {
    const float v = (static_cast<float>(y) + 0.5f) * invSz;
    for (uint32_t x = 0; x < sz; ++x) {
      const float u = (static_cast<float>(x) + 0.5f) * invSz;
      const size_t pIdx = static_cast<size_t>(y) * sz + x;
      const size_t oIdx = pIdx * 4u;

      float r = 0.5f, g = 0.5f, b = 0.5f;
      float ao = 1.0f, rough = 0.6f, metal = 0.0f, emMask = 0.0f;
      float h = 0.5f;

      switch (mat) {
        case PbrMaterial::WetAsphalt: {
          // Authentic dark wet Tokyo tarmac with fine micro-aggregate & glossy puddles (zero bright cobble artifacts!)
          normalStrength = 0.85f;
          const float grain = valueNoiseTile(u, v, 96, 11u) * 0.55f + valueNoiseTile(u, v, 192, 17u) * 0.45f;
          const float macro = fbmTile(u, v, 5, 3, 23u);
          const float puddle = std::clamp((macro - 0.48f) * 4.5f, 0.0f, 1.0f);
          const float tarSeam = (std::abs(std::fmod(u * 2.0f, 1.0f) - 0.5f) < 0.006f) ? 1.0f : 0.0f;
          const float base = 0.14f + grain * 0.07f - puddle * 0.045f - tarSeam * 0.04f;
          r = base * 0.94f; g = base * 0.98f; b = base * 1.08f;
          h = 0.45f + grain * 0.28f * (1.0f - puddle * 0.92f) - tarSeam * 0.18f;
          ao = 0.96f - tarSeam * 0.25f - (1.0f - grain) * 0.08f;
          rough = std::clamp(0.58f - puddle * 0.52f + (grain - 0.5f) * 0.10f, 0.05f, 0.78f);
          metal = puddle * 0.12f;
          break;
        }
        case PbrMaterial::ReinforcedConcrete: {
          // Architectural poured formwork concrete with subtle tie-holes & fine surface grit
          normalStrength = 1.55f;
          const float f = fbmTile(u, v, 8, 4, 41u);
          const float fine = valueNoiseTile(u, v, 64, 47u);
          const float su = std::fmod(u * 4.0f, 1.0f);
          const float sv = std::fmod(v * 2.0f, 1.0f);
          const float seam = (su < 0.015f || su > 0.985f || sv < 0.018f || sv > 0.982f) ? 1.0f : 0.0f;
          const float hx = std::abs(su - 0.5f);
          const float hy = std::abs(sv - 0.5f);
          const float hole = (hx * hx + hy * hy < 0.0014f) ? 1.0f : 0.0f;
          const float crack = 1.0f - std::clamp(voronoiEdgeTile(u, v, 5, 59u) * 26.0f, 0.0f, 1.0f);
          const float lum = 0.54f + (f - 0.5f) * 0.16f + (fine - 0.5f) * 0.07f - seam * 0.18f - hole * 0.26f - crack * 0.07f;
          r = lum * 0.98f; g = lum * 0.97f; b = lum * 0.95f;
          h = f * 0.35f + fine * 0.18f - seam * 0.35f - hole * 0.45f - crack * 0.12f;
          ao = std::clamp(0.95f - seam * 0.38f - hole * 0.45f - crack * 0.18f, 0.35f, 1.0f);
          rough = std::clamp(0.76f + (1.0f - f) * 0.16f + seam * 0.10f, 0.52f, 0.96f);
          metal = 0.04f;
          break;
        }
        case PbrMaterial::BrushedSteel: {
          normalStrength = 1.8f;
          const float brush = valueNoiseTile(u * 0.25f, v, 96, 71u) * 0.65f + valueNoiseTile(u * 0.5f, v, 32, 73u) * 0.35f;
          const float wear = fbmTile(u, v, 8, 3, 79u);
          const float pu = std::fmod(u * 4.0f, 1.0f);
          const float pv = std::fmod(v * 4.0f, 1.0f);
          const float seam = (pu < 0.02f || pu > 0.98f || pv < 0.02f || pv > 0.98f) ? 1.0f : 0.0f;
          const float rx = std::min(pu, 1.0f - pu) - 0.07f;
          const float ry = std::min(pv, 1.0f - pv) - 0.07f;
          const float rivet = (rx * rx + ry * ry < 0.0012f) ? 1.0f : 0.0f;
          const float lum = 0.62f + (brush - 0.5f) * 0.14f - seam * 0.24f + rivet * 0.10f;
          r = lum * 0.94f; g = lum * 0.97f; b = lum * 1.03f;
          h = 0.5f + (brush - 0.5f) * 0.16f - seam * 0.40f + rivet * 0.32f;
          ao = std::clamp(0.96f - seam * 0.50f, 0.35f, 1.0f);
          rough = std::clamp(0.24f + wear * 0.22f + seam * 0.28f, 0.12f, 0.65f);
          metal = std::clamp(0.90f - seam * 0.45f, 0.35f, 0.98f);
          break;
        }
        case PbrMaterial::CurtainGlass: {
          normalStrength = 1.4f;
          const float pu = std::fmod(u * 4.0f, 1.0f);
          const float pv = std::fmod(v * 2.0f, 1.0f);
          const float mullion = (pu < 0.045f || pu > 0.955f || pv < 0.045f || pv > 0.955f) ? 1.0f : 0.0f;
          const float ripple = fbmTile(u, v, 8, 2, 89u);
          if (mullion > 0.5f) {
            r = 0.18f; g = 0.21f; b = 0.26f;
            h = 0.85f; ao = 0.85f; rough = 0.32f; metal = 0.82f;
          } else {
            r = 0.38f + ripple * 0.08f;
            g = 0.60f + ripple * 0.10f;
            b = 0.78f + ripple * 0.10f;
            h = 0.45f + ripple * 0.04f;
            ao = 0.98f;
            rough = 0.06f + ripple * 0.04f;
            metal = 0.20f;
          }
          break;
        }
        case PbrMaterial::SubwayTile: {
          normalStrength = 2.0f;
          const float row = std::floor(v * 12.0f);
          const float su = std::fmod(u * 6.0f + (static_cast<int>(row) % 2) * 0.5f, 1.0f);
          const float sv = std::fmod(v * 12.0f, 1.0f);
          const float grout = (su < 0.040f || su > 0.960f || sv < 0.07f || sv > 0.93f) ? 1.0f : 0.0f;
          const float grime = fbmTile(u, v, 8, 3, 101u);
          const float tileVar = hash2f(static_cast<int>(std::floor(u * 6.0f)), static_cast<int>(row), 107u);
          if (grout > 0.5f) {
            r = 0.26f; g = 0.27f; b = 0.29f;
            h = 0.24f; ao = 0.55f; rough = 0.88f; metal = 0.02f;
          } else {
            const float lum = 0.72f + (tileVar - 0.5f) * 0.10f - grime * 0.14f;
            r = lum * 0.96f; g = lum * 0.98f; b = lum * 1.00f;
            h = 0.70f + grime * 0.05f;
            ao = 0.96f;
            rough = 0.22f + grime * 0.16f;
            metal = 0.05f;
          }
          break;
        }
        case PbrMaterial::MoltenFoundry: {
          normalStrength = 2.8f;
          const float vor = voronoiEdgeTile(u, v, 8, 131u);
          const float f = fbmTile(u, v, 10, 4, 137u);
          const float vein = 1.0f - std::clamp((vor + (f - 0.5f) * 0.14f) * 6.5f, 0.0f, 1.0f);
          const float crust = 0.18f + f * 0.16f;
          r = crust + vein * 0.82f;
          g = crust * 0.85f + vein * vein * 0.62f;
          b = crust * 0.82f + vein * vein * vein * 0.22f;
          h = 0.75f * (1.0f - vein) + f * 0.25f;
          ao = std::clamp(0.45f + (1.0f - vein) * 0.55f, 0.4f, 1.0f);
          rough = std::clamp(0.78f - vein * 0.55f, 0.18f, 0.90f);
          metal = 0.35f * (1.0f - vein);
          emMask = std::pow(vein, 1.4f);
          break;
        }
        case PbrMaterial::ShrineTimberStone: {
          // Carved temple granite ashlar flagstones + subtle mossy mortar joints (zero wavy artifacts!)
          normalStrength = 1.75f;
          const float row = std::floor(v * 4.0f);
          const float su = std::fmod(u * 4.0f + (static_cast<int>(row) % 2) * 0.5f, 1.0f);
          const float sv = std::fmod(v * 4.0f, 1.0f);
          const float joint = (su < 0.028f || su > 0.972f || sv < 0.028f || sv > 0.972f) ? 1.0f : 0.0f;
          const float stoneVar = hash2f(static_cast<int>(std::floor(u * 4.0f)), static_cast<int>(row), 151u);
          const float grit = fbmTile(u, v, 12, 4, 153u);
          const float moss = std::clamp((fbmTile(u, v, 6, 3, 157u) - 0.56f) * 3.5f + joint * 0.35f, 0.0f, 1.0f);
          const float lum = 0.54f + (stoneVar - 0.5f) * 0.12f + (grit - 0.5f) * 0.14f - joint * 0.24f;
          r = lum * 0.96f * (1.0f - moss * 0.42f) + moss * 0.16f;
          g = lum * 0.94f * (1.0f - moss * 0.20f) + moss * 0.30f;
          b = lum * 0.90f * (1.0f - moss * 0.42f) + moss * 0.14f;
          h = 0.56f + grit * 0.20f - joint * 0.42f + moss * 0.08f;
          ao = std::clamp(0.95f - joint * 0.48f - (1.0f - grit) * 0.12f, 0.35f, 1.0f);
          rough = std::clamp(0.68f + moss * 0.22f + joint * 0.14f, 0.48f, 0.96f);
          metal = 0.02f;
          break;
        }
        case PbrMaterial::BasaltCavern: {
          normalStrength = 2.6f;
          const float strata = fbmTile(u * 0.5f, v * 2.0f, 8, 4, 173u);
          const float crack = voronoiEdgeTile(u, v, 7, 179u);
          const float sharp = 1.0f - std::clamp(crack * 11.0f, 0.0f, 1.0f);
          const float lum = 0.34f + strata * 0.22f - sharp * 0.16f;
          r = lum * 0.92f; g = lum * 0.96f; b = lum * 1.05f;
          h = strata * 0.65f + crack * 0.28f;
          ao = std::clamp(0.95f - sharp * 0.45f, 0.30f, 1.0f);
          rough = std::clamp(0.76f + (1.0f - strata) * 0.18f, 0.45f, 0.96f);
          metal = 0.08f;
          break;
        }
        case PbrMaterial::ShippingContainer: {
          // Weathered corrugated maritime steel (subtle realistic ribs, not harsh zebra stripes!)
          normalStrength = 1.35f;
          const float wave = 0.5f + 0.5f * std::sin(u * 8.0f * 6.283185f);
          const float rib = std::clamp((wave - 0.30f) * 1.6f, 0.0f, 1.0f);
          const float scratch = fbmTile(u, v, 10, 3, 193u);
          const float chip = std::clamp((scratch - 0.66f) * 4.2f, 0.0f, 1.0f);
          const float border = (v < 0.06f || v > 0.94f) ? 1.0f : 0.0f;
          const float lum = 0.68f + rib * 0.08f - chip * 0.16f - border * 0.14f;
          r = lum; g = lum; b = lum;
          h = 0.38f + rib * 0.30f + (scratch - 0.5f) * 0.06f - border * 0.18f;
          ao = 0.84f + rib * 0.14f - border * 0.18f;
          rough = std::clamp(0.46f + (1.0f - rib) * 0.10f - chip * 0.14f, 0.26f, 0.72f);
          metal = 0.48f + chip * 0.38f;
          break;
        }
        case PbrMaterial::TacticalCarbonArmor: {
          normalStrength = 2.4f;
          const float cu = u * 32.0f;
          const float cv = v * 32.0f;
          const int diag = static_cast<int>(std::floor(cu) + std::floor(cv)) & 1;
          const float fu = std::fmod(cu, 1.0f);
          const float fv = std::fmod(cv, 1.0f);
          const float weave = diag ? std::sin(fu * 3.14159f) : std::sin(fv * 3.14159f);
          const float pu = std::fmod(u * 2.0f, 1.0f);
          const float pv = std::fmod(v * 2.0f, 1.0f);
          const float panelSeam = (pu < 0.015f || pu > 0.985f || pv < 0.015f || pv > 0.985f) ? 1.0f : 0.0f;
          const float lum = 0.68f + weave * 0.22f - panelSeam * 0.30f;
          r = lum; g = lum; b = lum * 1.03f;
          h = 0.45f + weave * 0.28f - panelSeam * 0.45f;
          ao = std::clamp(0.86f + weave * 0.14f - panelSeam * 0.48f, 0.35f, 1.0f);
          rough = std::clamp(0.26f + (1.0f - weave) * 0.18f + panelSeam * 0.30f, 0.14f, 0.68f);
          metal = std::clamp(0.68f - panelSeam * 0.35f, 0.25f, 0.85f);
          break;
        }
        case PbrMaterial::CombatClothSkin: {
          normalStrength = 1.5f;
          const float twill = 0.5f + 0.5f * std::sin((u * 64.0f + v * 64.0f) * 6.283185f);
          const float fold = fbmTile(u, v, 6, 3, 211u);
          const float lum = 0.84f + (fold - 0.5f) * 0.14f + (twill - 0.5f) * 0.05f;
          r = lum; g = lum; b = lum;
          h = 0.5f + (fold - 0.5f) * 0.22f + (twill - 0.5f) * 0.06f;
          ao = 0.86f + fold * 0.14f;
          rough = std::clamp(0.74f + (1.0f - fold) * 0.14f, 0.55f, 0.92f);
          metal = 0.03f;
          break;
        }
        case PbrMaterial::OrbitalTitaniumCore: {
          normalStrength = 2.6f;
          const float hexEdge = voronoiEdgeTile(u, v, 6, 229u);
          const float groove = 1.0f - std::clamp(hexEdge * 18.0f, 0.0f, 1.0f);
          const float conduit = (std::abs(std::fmod(u * 4.0f, 1.0f) - 0.5f) < 0.032f) ? 1.0f : 0.0f;
          const float micro = fbmTile(u, v, 16, 3, 233u);
          const float lum = 0.72f + (micro - 0.5f) * 0.12f - groove * 0.28f;
          r = lum * 0.94f; g = lum * 0.98f; b = lum * 1.06f;
          h = 0.62f + micro * 0.08f - groove * 0.42f - conduit * 0.20f;
          ao = std::clamp(0.96f - groove * 0.48f, 0.35f, 1.0f);
          rough = std::clamp(0.22f + groove * 0.28f + micro * 0.10f, 0.12f, 0.58f);
          metal = std::clamp(0.86f - groove * 0.35f, 0.4f, 0.96f);
          emMask = std::max(conduit * 0.85f, groove * 0.35f);
          break;
        }
        default: break;
      }

      alb.rgba[oIdx + 0] = toByte(r);
      alb.rgba[oIdx + 1] = toByte(g);
      alb.rgba[oIdx + 2] = toByte(b);
      alb.rgba[oIdx + 3] = 255u;

      orm.rgba[oIdx + 0] = toByte(ao);
      orm.rgba[oIdx + 1] = toByte(rough);
      orm.rgba[oIdx + 2] = toByte(metal);
      orm.rgba[oIdx + 3] = toByte(emMask);

      height[pIdx] = h;
    }
  }

  buildNormalFromHeight(height, sz, normalStrength, nrm);
}

} // namespace

PbrTextureArrayData generatePbrTextureBank(uint32_t baseSize) {
  PbrTextureArrayData bank;
  bank.baseSize = baseSize;
  bank.layerCount = static_cast<uint32_t>(PbrMaterial::Count);
  uint32_t mips = 1;
  for (uint32_t s = baseSize; s > 1; s >>= 1) ++mips;
  bank.mipLevels = mips;

  const size_t totalSlices = static_cast<size_t>(bank.layerCount) * bank.mipLevels;
  bank.albedoSrgb.resize(totalSlices);
  bank.normalLinear.resize(totalSlices);
  bank.ormLinear.resize(totalSlices);

  for (uint32_t layer = 0; layer < bank.layerCount; ++layer) {
    const size_t baseIdx = static_cast<size_t>(layer) * bank.mipLevels;
    generateMaterialLayer(static_cast<PbrMaterial>(layer), baseSize,
                          bank.albedoSrgb[baseIdx],
                          bank.normalLinear[baseIdx],
                          bank.ormLinear[baseIdx]);
    for (uint32_t m = 1; m < bank.mipLevels; ++m) {
      bank.albedoSrgb[baseIdx + m]   = downsampleRgba(bank.albedoSrgb[baseIdx + m - 1], false);
      bank.normalLinear[baseIdx + m] = downsampleRgba(bank.normalLinear[baseIdx + m - 1], true);
      bank.ormLinear[baseIdx + m]    = downsampleRgba(bank.ormLinear[baseIdx + m - 1], false);
    }
  }
  return bank;
}

} // namespace ie10::ep2
