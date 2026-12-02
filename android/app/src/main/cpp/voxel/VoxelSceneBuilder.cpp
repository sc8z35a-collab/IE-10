#include "VoxelSceneBuilder.hpp"
#include <cmath>
#include <cstring>

namespace ie10::voxel {

namespace {

constexpr float CHAR_VOX = 0.052f;

struct SeededRand {
  uint32_t s;
  explicit SeededRand(uint32_t seed) : s(seed) {}
  float next() {
    s = s * 1664525u + 1013904223u;
    return static_cast<float>(s) / 4294967296.0f;
  }
};

BuiltMesh buildToriiGate() {
  VoxelGrid g;
  const uint32_t vermilion = 0xb5241bu;
  const uint32_t darkWood = 0x1b1718u;
  const uint32_t gold = 0xdba948u;
  const uint32_t stone = 0x4b4e54u;

  g.box(-12, 0, -2, -8, 4, 2, stone, MatKind::Matte, 0.06f);
  g.box(8, 0, -2, 12, 4, 2, stone, MatKind::Matte, 0.06f);
  g.cylinderY(-10, 4, 28, 0, 1.8f, 1.8f, vermilion, MatKind::Matte, 0.03f);
  g.cylinderY(10, 4, 28, 0, 1.8f, 1.8f, vermilion, MatKind::Matte, 0.03f);
  g.box(-15, 22, -1, 15, 24, 1, vermilion, MatKind::Matte, 0.03f);
  g.box(-10, 22, -2, -10, 24, 2, darkWood, MatKind::Matte, 0.02f);
  g.box(10, 22, -2, 10, 24, 2, darkWood, MatKind::Matte, 0.02f);
  g.box(-17, 28, -2, 17, 30, 2, vermilion, MatKind::Matte, 0.03f);
  g.box(-19, 30, -2, 19, 32, 2, darkWood, MatKind::Matte, 0.03f);
  g.box(-21, 31, -2, -18, 33, 2, darkWood, MatKind::Matte, 0.03f);
  g.box(18, 31, -2, 21, 33, 2, darkWood, MatKind::Matte, 0.03f);
  g.box(-2, 24, -2, 2, 28, 2, darkWood, MatKind::Metal, 0.02f);
  g.box(-1, 25, 2, 1, 27, 2, gold, MatKind::Emissive, 0.0f);
  return g.build(0.28f, {0, 0, 0}, 2.2f);
}

BuiltMesh buildAncientShrine() {
  VoxelGrid g;
  const uint32_t stone = 0x52565cu;
  const uint32_t mossStone = 0x405445u;
  const uint32_t darkWood = 0x2a1f1cu;
  const uint32_t vermilion = 0x9e251du;
  const uint32_t plaster = 0xd9d0beu;
  const uint32_t tile = 0x242833u;
  const uint32_t glow = 0xffb648u;
  const uint32_t gold = 0xd9a84cu;

  g.box(-18, 0, -12, 18, 5, 10, stone, MatKind::Matte, 0.07f);
  g.box(-18, 4, -12, 18, 5, 10, mossStone, MatKind::Matte, 0.08f);
  g.box(-6, 0, 10, 6, 4, 12, stone, MatKind::Matte, 0.06f);
  g.box(-6, 0, 12, 6, 2, 14, stone, MatKind::Matte, 0.06f);
  g.box(-6, 0, 14, 6, 1, 16, stone, MatKind::Matte, 0.06f);

  g.box(-13, 6, -9, 13, 18, 6, plaster, MatKind::Matte, 0.04f);
  for (int x = -13; x <= 13; x += 6) {
    g.box(static_cast<float>(x), 6, 6, static_cast<float>(x + 1), 19, 7, darkWood, MatKind::Matte, 0.03f);
    g.box(static_cast<float>(x), 6, -9, static_cast<float>(x + 1), 19, -8, darkWood, MatKind::Matte, 0.03f);
  }
  g.box(-14, 17, -10, 14, 19, 8, vermilion, MatKind::Matte, 0.03f);
  g.box(-4, 7, 6, 4, 15, 6, glow, MatKind::Emissive, 0.04f);
  g.box(-4, 11, 7, 4, 11, 7, darkWood, MatKind::Matte, 0.0f);
  g.box(0, 7, 7, 0, 15, 7, darkWood, MatKind::Matte, 0.0f);

  for (int layer = 0; layer < 9; ++layer) {
    const float w = 19.0f - static_cast<float>(layer) * 1.4f;
    const float d = 12.0f - static_cast<float>(layer) * 0.9f;
    g.box(-w, static_cast<float>(19 + layer), -d, w, static_cast<float>(19 + layer), d, tile, MatKind::Matte, 0.05f);
  }
  g.box(-10, 28, -1, 10, 29, 1, gold, MatKind::Metal, 0.02f);
  g.box(-11, 29, -1, -9, 32, 1, gold, MatKind::Metal, 0.02f);
  g.box(9, 29, -1, 11, 32, 1, gold, MatKind::Metal, 0.02f);
  return g.build(0.32f, {0, 0, 0}, 2.0f);
}

BuiltMesh buildVillageHouse(int variant) {
  VoxelGrid g;
  const uint32_t stone = 0x4e5157u;
  const uint32_t wood = (variant % 2 == 0) ? 0x38281fu : 0x2c201bu;
  const uint32_t plaster = 0xcfc5b2u;
  const uint32_t roof = (variant % 2 == 0) ? 0x272c36u : 0x322b26u;
  const uint32_t warmGlow = 0xffae45u;

  g.box(-10, 0, -8, 10, 2, 8, stone, MatKind::Matte, 0.06f);
  g.box(-9, 3, -7, 9, 13, 7, plaster, MatKind::Matte, 0.05f);
  g.box(-9, 3, -7, -8, 14, -6, wood, MatKind::Matte, 0.04f);
  g.box(8, 3, -7, 9, 14, -6, wood, MatKind::Matte, 0.04f);
  g.box(-9, 3, 6, -8, 14, 7, wood, MatKind::Matte, 0.04f);
  g.box(8, 3, 6, 9, 14, 7, wood, MatKind::Matte, 0.04f);
  g.box(-9, 8, -7, 9, 9, 7, wood, MatKind::Matte, 0.03f);

  g.box(-3, 5, 7, 3, 10, 7, warmGlow, MatKind::Emissive, 0.05f);
  g.box(0, 5, 8, 0, 10, 8, wood, MatKind::Matte, 0.0f);

  for (int y = 0; y < 8; ++y) {
    const float extZ = static_cast<float>(10 - y);
    const float extX = static_cast<float>(12 - static_cast<int>(y * 0.35f));
    g.box(-extX, static_cast<float>(13 + y), -extZ, extX, static_cast<float>(13 + y), extZ, roof, MatKind::Matte, 0.06f);
  }
  g.box(-11, 21, -1, 11, 21, 1, 0x454c59u, MatKind::Matte, 0.04f);
  return g.build(0.30f, {0, 0, 0}, 1.75f);
}

BuiltMesh buildStoneLantern() {
  VoxelGrid g;
  const uint32_t stone = 0x5c6066u;
  const uint32_t moss = 0x3b5240u;
  const uint32_t flame = 0xffbc4au;

  g.box(-2, 0, -2, 2, 1, 2, stone, MatKind::Matte, 0.07f);
  g.box(-1, 2, -1, 1, 6, 1, stone, MatKind::Matte, 0.06f);
  g.box(-2, 7, -2, 2, 7, 2, moss, MatKind::Matte, 0.07f);
  g.box(-1, 8, -1, 1, 10, 1, flame, MatKind::Emissive, 0.02f);
  g.set(-2, 8, -2, stone, MatKind::Matte, 0.05f);
  g.set(2, 8, -2, stone, MatKind::Matte, 0.05f);
  g.set(-2, 8, 2, stone, MatKind::Matte, 0.05f);
  g.set(2, 8, 2, stone, MatKind::Matte, 0.05f);
  g.box(-3, 11, -3, 3, 11, 3, stone, MatKind::Matte, 0.07f);
  g.box(-2, 12, -2, 2, 12, 2, moss, MatKind::Matte, 0.08f);
  g.box(-1, 13, -1, 1, 14, 1, stone, MatKind::Matte, 0.06f);
  return g.build(0.20f, {0, 0, 0}, 2.6f);
}

BuiltMesh buildCedarTree(int heightTiers, SeededRand& rand) {
  VoxelGrid g;
  const uint32_t trunk = 0x3a261bu;
  const uint32_t leafDark = 0x1a3324u;
  const uint32_t leafMid = 0x254731u;
  const uint32_t leafTip = 0x335e3eu;

  const int trunkH = 7 + heightTiers * 3;
  g.cylinderY(0, 0, static_cast<float>(trunkH), 0, 1.3f, 1.3f, trunk, MatKind::Matte, 0.08f);
  g.box(-2, 0, -2, 2, 2, 2, trunk, MatKind::Matte, 0.08f);

  for (int tier = 0; tier < heightTiers; ++tier) {
    const int baseY = 6 + tier * 4;
    const float rad = std::max(2.0f, 6.0f - static_cast<float>(tier) * 0.9f);
    const uint32_t col = (tier == 0) ? leafDark : (tier == heightTiers - 1 ? leafTip : leafMid);
    for (int dy = 0; dy < 4; ++dy) {
      const float r = std::max(1.0f, rad - static_cast<float>(dy) * 0.95f);
      const int ir = static_cast<int>(std::ceil(r));
      for (int x = -ir; x <= ir; ++x) {
        for (int z = -ir; z <= ir; ++z) {
          if (static_cast<float>(x * x + z * z) <= r * r + (rand.next() - 0.35f) * 1.4f) {
            g.set(static_cast<float>(x), static_cast<float>(baseY + dy), static_cast<float>(z), col, MatKind::Matte, 0.07f);
          }
        }
      }
    }
  }
  g.box(0, static_cast<float>(6 + heightTiers * 4), 0, 0, static_cast<float>(8 + heightTiers * 4), 0, leafTip, MatKind::Matte, 0.06f);
  return g.build(0.36f, {0, 0, 0}, 1.0f);
}

BuiltMesh buildKomainu(int mirror) {
  VoxelGrid kg;
  const uint32_t stone = 0x62676eu;
  const uint32_t moss = 0x3b5941u;
  const uint32_t eyeGlow = 0xffc44du;

  kg.box(-4, 0, -5, 4, 4, 5, stone, MatKind::Matte, 0.07f);
  kg.box(-4, 4, -5, 4, 4, 5, moss, MatKind::Matte, 0.08f);
  kg.box(-2, 5, -3, 2, 10, 2, stone, MatKind::Matte, 0.06f);
  kg.box(-2, 5, 2, -1, 10, 3, stone, MatKind::Matte, 0.05f);
  kg.box(1, 5, 2, 2, 10, 3, stone, MatKind::Matte, 0.05f);
  kg.box(-3, 9, -2, 3, 14, 3, stone, MatKind::Matte, 0.06f);
  kg.box(-2, 11, 2, 2, 14, 5, stone, MatKind::Matte, 0.05f);
  kg.set(-1, 13, 5, eyeGlow, MatKind::Emissive, 0.0f);
  kg.set(1, 13, 5, eyeGlow, MatKind::Emissive, 0.0f);
  kg.box(-1, 8, -5, 1, 13, -3, stone, MatKind::Matte, 0.07f);
  kg.set(static_cast<float>(mirror * 2), 15, 2, stone, MatKind::Matte, 0.05f);
  kg.set(static_cast<float>(-mirror * 2), 15, 2, stone, MatKind::Matte, 0.05f);
  return kg.build(0.22f, {0, 0, 0}, 1.65f);
}

BuiltMesh buildTaikoBridge() {
  VoxelGrid g;
  const uint32_t wood = 0x5c3c24u;
  const uint32_t red = 0xa8231au;
  const uint32_t gold = 0xdba948u;
  for (int z = -10; z <= 10; ++z) {
    const float archY = std::round(std::cos((static_cast<float>(z) / 10.0f) * math::PI * 0.48f) * 3.8f);
    g.box(-5, archY, static_cast<float>(z), 5, archY, static_cast<float>(z), wood, MatKind::Matte, 0.05f);
    g.box(-6, archY, static_cast<float>(z), -6, archY + 3, static_cast<float>(z), red, MatKind::Matte, 0.03f);
    g.box(6, archY, static_cast<float>(z), 6, archY + 3, static_cast<float>(z), red, MatKind::Matte, 0.03f);
    if (z == -10 || z == 0 || z == 10) {
      g.box(-6, archY + 4, static_cast<float>(z), -6, archY + 5, static_cast<float>(z), gold, MatKind::Metal, 0.02f);
      g.box(6, archY + 4, static_cast<float>(z), 6, archY + 5, static_cast<float>(z), gold, MatKind::Metal, 0.02f);
    }
  }
  return g.build(0.32f, {0, 0, 0}, 1.0f);
}

BuiltMesh buildDestructibleRockSlab(int sizeClass, SeededRand& rand) {
  VoxelGrid g;
  const uint32_t rock = rand.next() > 0.4f ? 0x454952u : 0x393c45u;
  const uint32_t moss = 0x354d3bu;
  const float rx = static_cast<float>(2 + static_cast<int>(rand.next() * 2.0f) + sizeClass);
  const float ry = static_cast<float>(1 + static_cast<int>(rand.next() * 2.0f) + sizeClass);
  const float rz = static_cast<float>(2 + static_cast<int>(rand.next() * 2.0f) + sizeClass);
  g.ellipsoid(0, ry * 0.6f, 0, rx, ry, rz, rock, MatKind::Matte, 0.09f);
  if (rand.next() > 0.35f) {
    g.box(-rx + 1, ry, -rz + 1, rx - 1, ry + 1, rz - 1, moss, MatKind::Matte, 0.08f);
  }
  return g.build(0.24f, {0, 0, 0}, 1.0f);
}

BuiltMesh buildPlaneXZMesh(float width, float depth, uint32_t hexColor, float rough, float metal, float matFlag, bool isTrans) {
  BuiltMesh m;
  const math::Vec3 col = math::hexToLinear(hexColor);
  const float hw = width * 0.5f;
  const float hd = depth * 0.5f;
  auto& v = isTrans ? m.translucentVerts : m.opaqueVerts;
  auto& idx = isTrans ? m.translucentIndices : m.opaqueIndices;
  v.push_back({-hw, 0,  hd, 0, 1, 0, col.x, col.y, col.z, 1.0f, rough, metal, 0.0f, matFlag});
  v.push_back({ hw, 0,  hd, 0, 1, 0, col.x, col.y, col.z, 1.0f, rough, metal, 0.0f, matFlag});
  v.push_back({ hw, 0, -hd, 0, 1, 0, col.x, col.y, col.z, 1.0f, rough, metal, 0.0f, matFlag});
  v.push_back({-hw, 0, -hd, 0, 1, 0, col.x, col.y, col.z, 1.0f, rough, metal, 0.0f, matFlag});
  idx = {0, 1, 2, 0, 2, 3};
  return m;
}

VoxelGrid buildHeadGrid(const story::CharacterSpec& spec) {
  VoxelGrid g;
  const auto& p = spec.palette;
  g.box(-4, 0, -4, 4, 9, 4, p.skin, MatKind::Matte, 0.02f);
  g.clearBox(-4, 0, 4, -4, 1, 4);
  g.clearBox(4, 0, 4, 4, 1, 4);
  g.clearBox(-4, 0, -4, 4, 0, -4);
  g.box(0, 3, 5, 0, 4, 5, p.skin, MatKind::Matte, 0.01f);
  g.box(-3, 6, 4, 3, 6, 4, p.hair, MatKind::Matte, 0.04f);

  g.set(-2, 4, 4, 0xffffffu, MatKind::Matte, 0.0f);
  g.set(-3, 4, 4, p.eye, MatKind::Emissive, 0.0f);
  g.set(-2, 5, 4, p.eye, MatKind::Emissive, 0.0f);
  g.set(-3, 5, 4, p.eye, MatKind::Emissive, 0.0f);

  g.set(2, 4, 4, 0xffffffu, MatKind::Matte, 0.0f);
  g.set(3, 4, 4, p.eye, MatKind::Emissive, 0.0f);
  g.set(2, 5, 4, p.eye, MatKind::Emissive, 0.0f);
  g.set(3, 5, 4, p.eye, MatKind::Emissive, 0.0f);

  g.box(-5, 3, -1, -5, 5, 1, p.skin, MatKind::Matte, 0.02f);
  g.box(5, 3, -1, 5, 5, 1, p.skin, MatKind::Matte, 0.02f);

  g.box(-5, 7, -5, 5, 10, 5, p.hair, MatKind::Matte, 0.045f);
  g.box(-5, 2, -5, 5, 8, -4, p.hair, MatKind::Matte, 0.045f);
  g.box(-5, 5, -4, -5, 8, 2, p.hair, MatKind::Matte, 0.045f);
  g.box(5, 5, -4, 5, 8, 2, p.hair, MatKind::Matte, 0.045f);

  switch (spec.hairStyle) {
    case story::HairStyle::Spiky:
      for (int i = -3; i <= 3; i += 2) {
        g.box(static_cast<float>(i), 10, -4, static_cast<float>(i), 13, 3, p.hair, MatKind::Matte, 0.05f);
        g.box(static_cast<float>(i), 12, -6, static_cast<float>(i), 15, -2, p.hair, MatKind::Matte, 0.05f);
      }
      g.box(-4, 8, 4, -2, 11, 6, p.hair, MatKind::Matte, 0.04f);
      g.box(2, 9, 4, 4, 12, 6, p.hair, MatKind::Matte, 0.04f);
      g.box(0, 10, 3, 0, 14, 5, p.hair, MatKind::Matte, 0.04f);
      g.box(-4, 8, 5, 4, 8, 5, p.secondary, MatKind::Matte, 0.03f);
      g.set(0, 8, 5, p.accent, MatKind::Metal, 0.0f);
      break;
    case story::HairStyle::Windswept:
      g.box(-5, 8, -5, 5, 11, 5, p.hair, MatKind::Matte, 0.04f);
      g.box(-4, 6, 4, -1, 10, 5, p.hair, MatKind::Matte, 0.04f);
      g.box(1, 9, 4, 5, 12, 6, p.hair, MatKind::Matte, 0.04f);
      g.box(-3, 11, -3, 4, 13, 2, p.hair, MatKind::Matte, 0.04f);
      g.box(-5, 7, 2, -5, 9, 4, p.accent, MatKind::Emissive, 0.0f);
      break;
    case story::HairStyle::MaskTopknot:
      g.box(-4, 0, 4, 4, 3, 5, p.secondary, MatKind::Metal, 0.02f);
      g.box(-2, 1, 5, 2, 2, 5, p.accent, MatKind::Emissive, 0.0f);
      g.box(-2, 11, -3, 2, 14, 1, p.hair, MatKind::Matte, 0.04f);
      g.box(-1, 13, -6, 1, 15, -1, p.hair, MatKind::Matte, 0.04f);
      g.box(-2, 12, -2, 2, 12, 0, p.trim, MatKind::Metal, 0.02f);
      break;
    case story::HairStyle::GogglesWild:
      for (int i = -4; i <= 4; i += 2) {
        g.box(static_cast<float>(i), 10, -5, static_cast<float>(i + 1), 13, 2, p.hair, MatKind::Matte, 0.06f);
      }
      g.box(-5, 7, 4, 5, 9, 6, p.trim, MatKind::Metal, 0.03f);
      g.box(-4, 8, 6, -1, 9, 6, p.accent, MatKind::Emissive, 0.0f);
      g.box(1, 8, 6, 4, 9, 6, p.accent, MatKind::Emissive, 0.0f);
      g.box(-4, 0, 3, 4, 1, 4, p.hair, MatKind::Matte, 0.04f);
      break;
    case story::HairStyle::BrimmedHat:
      g.box(-8, 9, -8, 8, 10, 8, p.primary, MatKind::Matte, 0.04f);
      g.box(-5, 11, -5, 5, 13, 5, p.primary, MatKind::Matte, 0.04f);
      g.box(-3, 14, -3, 3, 16, 3, p.primary, MatKind::Matte, 0.04f);
      g.box(-1, 17, -1, 1, 18, 1, p.accent, MatKind::Metal, 0.02f);
      g.box(-5, 11, 5, 5, 11, 5, p.accent, MatKind::Metal, 0.02f);
      g.box(-1, 11, 6, 1, 13, 6, p.trim, MatKind::Emissive, 0.0f);
      break;
    case story::HairStyle::LongNoble:
      g.box(-5, 0, -5, -4, 9, 3, p.hair, MatKind::Matte, 0.04f);
      g.box(4, 0, -5, 5, 9, 3, p.hair, MatKind::Matte, 0.04f);
      g.box(-4, 8, 4, 2, 11, 5, p.hair, MatKind::Matte, 0.04f);
      g.box(-3, 10, -4, 3, 12, 3, p.hair, MatKind::Matte, 0.04f);
      g.set(4, 9, 5, p.accent, MatKind::Emissive, 0.0f);
      break;
    case story::HairStyle::SlickGlasses:
      g.box(-5, 8, -5, 5, 11, 4, p.hair, MatKind::Matte, 0.03f);
      g.box(-3, 11, -3, 3, 12, 3, p.hair, MatKind::Matte, 0.03f);
      g.box(-4, 4, 5, -1, 5, 5, p.accent, MatKind::Emissive, 0.0f);
      g.box(1, 4, 5, 4, 5, 5, p.accent, MatKind::Emissive, 0.0f);
      g.set(0, 5, 5, p.trim, MatKind::Metal, 0.0f);
      break;
    case story::HairStyle::HoodedVisor:
      g.box(-6, 0, -6, 6, 11, 3, p.primary, MatKind::Matte, 0.04f);
      g.box(-6, 9, -6, 6, 12, 6, p.primary, MatKind::Matte, 0.04f);
      g.box(-5, 2, 3, -5, 10, 5, p.secondary, MatKind::Matte, 0.04f);
      g.box(5, 2, 3, 5, 10, 5, p.secondary, MatKind::Matte, 0.04f);
      g.box(-4, 4, 5, 4, 5, 5, 0x0b0e0cu, MatKind::Metal, 0.02f);
      g.box(-2, 4, 6, 2, 5, 6, p.accent, MatKind::Emissive, 0.0f);
      break;
    case story::HairStyle::TwinTails:
      g.box(-5, 3, -5, -4, 9, 4, p.hair, MatKind::Matte, 0.04f);
      g.box(4, 3, -5, 5, 9, 4, p.hair, MatKind::Matte, 0.04f);
      g.box(-4, 8, 4, 4, 10, 5, p.hair, MatKind::Matte, 0.04f);
      g.box(-4, 10, -2, 4, 11, 2, p.trim, MatKind::Metal, 0.02f);
      g.set(-5, 9, -1, p.accent, MatKind::Emissive, 0.0f);
      g.set(5, 9, -1, p.accent, MatKind::Emissive, 0.0f);
      break;
    case story::HairStyle::HornedCrown:
      g.box(-5, 0, -5, 5, 10, 5, p.primary, MatKind::Metal, 0.03f);
      g.box(-4, 1, 5, 4, 8, 5, 0x16121au, MatKind::Metal, 0.02f);
      g.set(-1, 7, 5, p.trim, MatKind::Emissive, 0.0f);
      g.set(0, 6, 5, p.trim, MatKind::Emissive, 0.0f);
      g.set(0, 5, 5, p.trim, MatKind::Emissive, 0.0f);
      g.set(1, 4, 5, p.trim, MatKind::Emissive, 0.0f);
      g.box(-3, 4, 6, -2, 5, 6, p.eye, MatKind::Emissive, 0.0f);
      g.box(2, 4, 6, 3, 5, 6, p.eye, MatKind::Emissive, 0.0f);
      g.box(-6, 9, -1, -5, 14, 1, p.accent, MatKind::Metal, 0.02f);
      g.box(-7, 13, -1, -6, 17, 1, p.trim, MatKind::Emissive, 0.0f);
      g.box(5, 9, -1, 6, 14, 1, p.accent, MatKind::Metal, 0.02f);
      g.box(6, 13, -1, 7, 17, 1, p.trim, MatKind::Emissive, 0.0f);
      g.box(-3, 10, 3, 3, 12, 4, p.accent, MatKind::Metal, 0.02f);
      g.set(0, 13, 3, p.trim, MatKind::Emissive, 0.0f);
      break;
  }
  return g;
}

VoxelGrid buildTorsoGrid(const story::CharacterSpec& spec) {
  VoxelGrid g;
  const auto& p = spec.palette;
  const float hw = std::round(5.0f * spec.shoulderWidth);
  g.box(-hw + 1, 0, -3, hw - 1, 13, 3, p.primary, MatKind::Matte, 0.035f);
  g.box(-hw, 7, -4, hw, 13, 4, p.primary, MatKind::Matte, 0.035f);
  g.box(-2, 2, 4, 2, 12, 4, p.secondary, MatKind::Matte, 0.03f);
  g.box(-3, 9, 4, 3, 11, 4, p.secondary, MatKind::Matte, 0.03f);
  g.set(0, 10, 5, p.accent, MatKind::Emissive, 0.0f);
  g.box(-hw, 12, -4, hw, 15, -3, p.secondary, MatKind::Matte, 0.03f);
  g.box(-hw, 12, -3, -hw, 14, 2, p.secondary, MatKind::Matte, 0.03f);
  g.box(hw, 12, -3, hw, 14, 2, p.secondary, MatKind::Matte, 0.03f);
  g.box(-hw - 1, 11, -4, -hw + 1, 14, 4, p.accent, MatKind::Metal, 0.02f);
  g.box(hw - 1, 11, -4, hw + 1, 14, 4, p.accent, MatKind::Metal, 0.02f);
  g.box(-hw + 1, 0, -4, hw - 1, 2, 4, p.trim, MatKind::Metal, 0.025f);
  g.box(-1, 0, 5, 1, 2, 5, p.accent, MatKind::Emissive, 0.0f);
  if (spec.id == story::CharId::Memen) {
    g.box(-hw - 1, 8, -5, hw + 1, 14, 5, p.primary, MatKind::Metal, 0.02f);
    g.box(-2, 5, 5, 2, 11, 5, p.accent, MatKind::Metal, 0.02f);
    g.box(-1, 6, 6, 1, 10, 6, p.trim, MatKind::Emissive, 0.0f);
  }
  return g;
}

VoxelGrid buildLimbGrid(int w, int h, int d, uint32_t mainCol, uint32_t cuffCol, uint32_t accCol, bool isBoot, bool isGauntlet) {
  VoxelGrid g;
  const float hx = static_cast<float>(w / 2);
  const float hz = static_cast<float>(d / 2);
  const float fh = static_cast<float>(h);
  g.box(-hx, -fh, -hz, hx, 0, hz, mainCol, MatKind::Matte, 0.035f);
  if (isGauntlet) {
    g.box(-hx - 1, -fh, -hz - 1, hx + 1, -std::floor(fh * 0.45f), hz + 1, cuffCol, MatKind::Metal, 0.025f);
    g.box(-hx, -fh + 1, hz + 1, hx, -fh + 2, hz + 1, accCol, MatKind::Emissive, 0.0f);
  } else if (isBoot) {
    g.box(-hx, -fh, -hz, hx, -std::floor(fh * 0.45f), hz + 1, cuffCol, MatKind::Metal, 0.03f);
    g.box(-hx, -fh, hz + 1, hx, -fh + 1, hz + 2, cuffCol, MatKind::Metal, 0.03f);
    g.box(-hx, -std::floor(fh * 0.45f), hz + 1, hx, -std::floor(fh * 0.45f), hz + 1, accCol, MatKind::Metal, 0.02f);
  } else {
    g.box(-hx, -fh, -hz, hx, -fh + 1, hz, cuffCol, MatKind::Metal, 0.02f);
  }
  return g;
}

CharacterMeshSet buildCharacterMeshes(VoxelAssetLibrary& lib, const story::CharacterSpec& spec) {
  CharacterMeshSet cm;
  const float vox = CHAR_VOX * spec.heightScale;
  const auto& p = spec.palette;

  cm.torso = lib.registerMesh(buildTorsoGrid(spec).build(vox, {0, 0, 0}, 2.4f));
  cm.head = lib.registerMesh(buildHeadGrid(spec).build(vox, {0, 0, 0}, 2.6f));

  // Articulated eyebrow block
  VoxelGrid browG;
  browG.box(-1, 0, 0, 1, 0, 0, p.hair, MatKind::Matte, 0.02f);
  cm.brow = lib.registerMesh(browG.build(vox * 0.85f, {0, 0, 0}, 1.0f), false);

  const bool isGiiru = (spec.id == story::CharId::Giiru);
  const bool hasGauntlet = isGiiru || spec.id == story::CharId::Assault || spec.id == story::CharId::Memen;
  cm.upperArm = lib.registerMesh(buildLimbGrid(3, 6, 3, p.primary, p.secondary, p.accent, false, false).build(vox));
  cm.forearm = lib.registerMesh(buildLimbGrid(isGiiru ? 4 : 3, 6, isGiiru ? 4 : 3, p.secondary, isGiiru ? p.accent : p.trim, p.accent, false, hasGauntlet).build(vox));
  cm.thigh = lib.registerMesh(buildLimbGrid(4, 8, 4, p.primary, p.secondary, p.accent, false, false).build(vox));
  cm.shin = lib.registerMesh(buildLimbGrid(4, 8, 4, p.primary, p.trim, p.accent, true, false).build(vox));

  // Spring segments: cape / scarf / twin-tails
  if (spec.hasCape) {
    const int segCount = (spec.id == story::CharId::Memen) ? 4 : 3;
    const float capeW = (spec.id == story::CharId::Memen) ? 6.0f : 4.0f;
    for (int i = 0; i < segCount; ++i) {
      VoxelGrid cg;
      cg.box(-capeW, -5, -1, capeW, 0, 0, (i == segCount - 1) ? p.secondary : p.primary, MatKind::Matte, 0.04f);
      if (i == segCount - 1) cg.box(-capeW, -5, 0, capeW, -5, 0, p.accent, MatKind::Metal, 0.02f);
      cm.springMeshes.push_back(lib.registerMesh(cg.build(vox)));
    }
  } else if (spec.hasScarf) {
    for (int i = 0; i < 3; ++i) {
      VoxelGrid sg;
      sg.box(-1, -4, -1, 1, 0, 0, (i == 2) ? p.accent : p.secondary, MatKind::Matte, 0.03f);
      cm.springMeshes.push_back(lib.registerMesh(sg.build(vox)));
    }
  }
  if (spec.hairStyle == story::HairStyle::TwinTails) {
    for (int side = 0; side < 2; ++side) {
      for (int i = 0; i < 2; ++i) {
        VoxelGrid tg;
        tg.box(-1, -5, -1, 1, 0, 1, p.hair, MatKind::Matte, 0.04f);
        cm.springMeshes.push_back(lib.registerMesh(tg.build(vox)));
      }
    }
  }

  // Articulated Voxel Stand!
  const float svox = CHAR_VOX * spec.standScale;
  VoxelGrid stG;
  stG.box(-5, 0, -3, 5, 13, 3, p.standBody, MatKind::Matte, 0.03f);
  stG.box(-6, 6, -4, 6, 13, 4, p.standArmor, MatKind::Metal, 0.025f);
  stG.box(-2, 4, 4, 2, 11, 5, p.standGlow, MatKind::Emissive, 0.0f);
  stG.box(-7, 10, -4, -4, 15, 4, p.standArmor, MatKind::Metal, 0.02f);
  stG.box(4, 10, -4, 7, 15, 4, p.standArmor, MatKind::Metal, 0.02f);
  stG.box(-5, -5, -2, 5, 0, 2, p.standBody, MatKind::Translucent, 0.02f);
  stG.box(-3, -10, -1, 3, -5, 1, p.standGlow, MatKind::Translucent, 0.02f);

  if (spec.standArchetype == story::StandArchetype::OpticStalker) {
    stG.box(-3, 5, 5, 3, 10, 6, 0x0b120eu, MatKind::Metal, 0.02f);
    stG.box(-2, 6, 6, 2, 9, 6, p.standGlow, MatKind::Emissive, 0.0f);
  } else if (spec.standArchetype == story::StandArchetype::ApocalypseFourArm) {
    stG.box(-8, 6, -5, 8, 16, 5, p.standBody, MatKind::Metal, 0.02f);
    stG.box(-4, 5, 5, 4, 14, 6, p.standArmor, MatKind::Metal, 0.02f);
    stG.box(-2, 6, 6, 2, 13, 6, p.standGlow, MatKind::Emissive, 0.0f);
    stG.box(-9, 13, -5, -5, 19, 5, p.standArmor, MatKind::Metal, 0.02f);
    stG.box(5, 13, -5, 9, 19, 5, p.standArmor, MatKind::Metal, 0.02f);
    stG.box(-8, 15, 5, -6, 18, 6, p.standGlow, MatKind::Emissive, 0.0f);
    stG.box(6, 15, 5, 8, 18, 6, p.standGlow, MatKind::Emissive, 0.0f);
  } else if (spec.standArchetype == story::StandArchetype::ThornSpire) {
    for (int y = 8; y <= 16; y += 3) {
      stG.box(-8, static_cast<float>(y), -1, -6, static_cast<float>(y + 2), 1, p.standGlow, MatKind::Emissive, 0.0f);
      stG.box(6, static_cast<float>(y), -1, 8, static_cast<float>(y + 2), 1, p.standGlow, MatKind::Emissive, 0.0f);
    }
  } else if (spec.standArchetype == story::StandArchetype::PrismGeometric) {
    stG.box(-12, 8, -4, -8, 17, -2, p.standGlow, MatKind::Translucent, 0.0f);
    stG.box(8, 8, -4, 12, 17, -2, p.standGlow, MatKind::Translucent, 0.0f);
    stG.box(-10, 10, -3, -9, 15, -3, p.standGlow, MatKind::Emissive, 0.0f);
    stG.box(9, 10, -3, 10, 15, -3, p.standGlow, MatKind::Emissive, 0.0f);
  } else if (spec.standArchetype == story::StandArchetype::SamuraiHorizon) {
    stG.box(-10, 6, -3, -8, 15, 3, p.standArmor, MatKind::Metal, 0.02f);
    stG.box(8, 6, -3, 10, 15, 3, p.standArmor, MatKind::Metal, 0.02f);
    stG.box(-9, 8, 3, -9, 13, 3, p.standGlow, MatKind::Emissive, 0.0f);
    stG.box(9, 8, 3, 9, 13, 3, p.standGlow, MatKind::Emissive, 0.0f);
  }
  cm.standTorso = lib.registerMesh(stG.build(svox, {0, 6, 0}, 2.4f));

  VoxelGrid shG;
  shG.box(-4, 0, -4, 4, 8, 4, p.standBody, MatKind::Metal, 0.025f);
  shG.box(-4, 6, -4, 4, 10, 5, p.standArmor, MatKind::Metal, 0.02f);
  shG.box(-3, 4, 4, -1, 5, 5, p.standGlow, MatKind::Emissive, 0.0f);
  shG.box(1, 4, 4, 3, 5, 5, p.standGlow, MatKind::Emissive, 0.0f);
  if (spec.standArchetype == story::StandArchetype::KnightBrawler || spec.standArchetype == story::StandArchetype::SamuraiHorizon) {
    shG.box(-1, 10, 3, 1, 14, 5, p.standArmor, MatKind::Metal, 0.02f);
    shG.box(-5, 9, 2, -3, 13, 4, p.standGlow, MatKind::Emissive, 0.0f);
    shG.box(3, 9, 2, 5, 13, 4, p.standGlow, MatKind::Emissive, 0.0f);
  } else if (spec.standArchetype == story::StandArchetype::ChronoClockwork) {
    shG.box(-4, 10, -4, 4, 12, 4, p.standArmor, MatKind::Metal, 0.02f);
    shG.box(-2, 13, -2, 2, 16, 2, p.standArmor, MatKind::Metal, 0.02f);
    shG.box(-1, 17, -1, 1, 19, 1, p.standGlow, MatKind::Emissive, 0.0f);
  } else if (spec.standArchetype == story::StandArchetype::ApocalypseFourArm) {
    shG.box(-6, 9, -2, -4, 16, 2, p.standArmor, MatKind::Metal, 0.02f);
    shG.box(4, 9, -2, 6, 16, 2, p.standArmor, MatKind::Metal, 0.02f);
    shG.box(-2, 10, 3, 2, 17, 5, p.standGlow, MatKind::Emissive, 0.0f);
  } else if (spec.standArchetype == story::StandArchetype::MoltenSerenade) {
    for (int x = -4; x <= 4; x += 2) shG.box(static_cast<float>(x), 10, 2, static_cast<float>(x), 13, 4, p.standGlow, MatKind::Emissive, 0.0f);
  } else {
    shG.box(-1, 9, -3, 1, 13, 4, p.standGlow, MatKind::Emissive, 0.0f);
  }
  cm.standHead = lib.registerMesh(shG.build(svox, {0, 0, 0}, 2.6f));

  VoxelGrid suG;
  suG.box(-2, -7, -2, 2, 1, 2, p.standBody, MatKind::Metal, 0.02f);
  suG.box(-3, -2, -3, 3, 2, 3, p.standArmor, MatKind::Metal, 0.02f);
  cm.standUpperArm = lib.registerMesh(suG.build(svox, {0, 0, 0}, 2.2f));

  if (spec.standArchetype == story::StandArchetype::DrillTitan) {
    VoxelGrid dg;
    dg.cylinderY(0, -4, 0, 0, 3.5f, 3.5f, p.standArmor, MatKind::Metal, 0.02f);
    dg.cylinderY(0, -8, -4, 0, 2.5f, 2.5f, p.standBody, MatKind::Metal, 0.02f);
    dg.cylinderY(0, -12, -8, 0, 1.5f, 1.5f, p.standGlow, MatKind::Emissive, 0.0f);
    dg.box(-1, -15, -1, 1, -12, 1, p.standGlow, MatKind::Emissive, 0.0f);
    for (int i = 0; i < 10; ++i) {
      const float ang = static_cast<float>(i) * 0.9f;
      const float r = 3.6f - static_cast<float>(i) * 0.28f;
      dg.set(std::cos(ang) * r, static_cast<float>(-1 - i), std::sin(ang) * r, p.standGlow, MatKind::Emissive, 0.0f);
    }
    cm.standForearm = lib.registerMesh(dg.build(svox, {0, 0, 0}, 2.6f));
  } else {
    VoxelGrid sfG;
    sfG.box(-3, -9, -3, 3, 0, 3, p.standArmor, MatKind::Metal, 0.025f);
    sfG.box(-3, -9, 2, 3, -6, 4, p.standGlow, MatKind::Emissive, 0.0f);
    cm.standForearm = lib.registerMesh(sfG.build(svox, {0, 0, 0}, 2.6f));
  }

  if (spec.standArchetype == story::StandArchetype::ApocalypseFourArm) {
    cm.standExtraUpper = cm.standUpperArm;
    cm.standExtraFore = cm.standForearm;
  }

  if (spec.standArchetype == story::StandArchetype::ApocalypseFourArm ||
      spec.standArchetype == story::StandArchetype::ChronoClockwork ||
      spec.standArchetype == story::StandArchetype::AeroResonance ||
      spec.standArchetype == story::StandArchetype::PrismGeometric) {
    VoxelGrid hg;
    const float rad = (spec.standArchetype == story::StandArchetype::ApocalypseFourArm) ? 15.0f : 10.0f;
    const int cnt = (spec.standArchetype == story::StandArchetype::ApocalypseFourArm) ? 12 : 8;
    for (int i = 0; i < cnt; ++i) {
      const float a = (static_cast<float>(i) / static_cast<float>(cnt)) * math::PI * 2.0f;
      const float hx = std::round(std::cos(a) * rad);
      const float hy = std::round(std::sin(a) * rad);
      hg.box(hx - 1, hy - 1, -1, hx + 1, hy + 1, 1, p.standArmor, MatKind::Metal, 0.02f);
      hg.set(hx, hy, 2, p.standGlow, MatKind::Emissive, 0.0f);
    }
    cm.standHalo = lib.registerMesh(hg.build(svox, {0, 0, 0}, 2.8f));
  }
  return cm;
}

BuiltMesh buildKatakanaMesh(const std::string& label, uint32_t colorHex) {
  struct Glyph { const char* utf8; const char* rows[7]; };
  static constexpr Glyph GLYPHS[] = {
    {"ゴ", {"11111","00001","00001","00001","11111","00000","00000"}},
    {"ド", {"01000","01011","01100","01010","01001","01000","01000"}},
    {"オ", {"00100","11111","00100","01100","10100","00100","01100"}},
    {"ラ", {"01110","00000","11111","00001","00010","00100","01000"}},
    {"ァ", {"00000","11111","00010","00100","00100","01000","00000"}},
    {"バ", {"00011","01010","01010","10001","10001","00000","00000"}},
    {"ン", {"10000","01001","00001","00010","00100","11000","00000"}},
    {"ズ", {"11110","00010","00100","01010","10001","00000","00000"}},
    {"ガ", {"00101","11111","00101","01001","10010","00000","00000"}},
    {"ー", {"00000","00000","11111","00000","00000","00000","00000"}},
    {"!",  {"00100","00100","00100","00100","00100","00000","00100"}},
  };

  std::vector<const Glyph*> seq;
  for (size_t i = 0; i < label.size(); ) {
    const Glyph* found = &GLYPHS[0];
    size_t step = 1;
    for (const auto& gl : GLYPHS) {
      const size_t glen = std::strlen(gl.utf8);
      if (i + glen <= label.size() && label.compare(i, glen, gl.utf8) == 0) {
        found = &gl;
        step = glen;
        break;
      }
    }
    seq.push_back(found);
    i += step;
  }

  VoxelGrid g;
  const int stride = 7;
  const int startX = -static_cast<int>(seq.size() * stride) / 2;
  for (size_t idx = 0; idx < seq.size(); ++idx) {
    const int ox = startX + static_cast<int>(idx) * stride;
    const int oy = static_cast<int>(idx);
    for (int row = 0; row < 7; ++row) {
      for (int col = 0; col < 5; ++col) {
        if (seq[idx]->rows[row][col] == '1') {
          g.box(static_cast<float>(ox + col - 1), static_cast<float>(oy + (6 - row) - 1), -1,
                static_cast<float>(ox + col + 1), static_cast<float>(oy + (6 - row) + 1), -1,
                0x09080cu, MatKind::Matte, 0.0f);
          g.set(static_cast<float>(ox + col), static_cast<float>(oy + (6 - row)), 0,
                colorHex, MatKind::Emissive, 0.0f);
        }
      }
    }
  }
  return g.build(0.12f, {0, 3, 0}, 1.85f);
}

void buildVfxAndDebrisPrimitives(VoxelAssetLibrary& lib) {
  auto addUnitCube = [](std::vector<VfxVertex>& verts, std::vector<uint32_t>& inds, float mode) -> MeshSlice {
    MeshSlice sl;
    sl.firstIndex = static_cast<uint32_t>(inds.size());
    sl.vertexOffset = static_cast<int32_t>(verts.size());
    static constexpr float P[24][3] = {
      // +X
      {0.5f,-0.5f,-0.5f},{0.5f,0.5f,-0.5f},{0.5f,0.5f,0.5f},{0.5f,-0.5f,0.5f},
      // -X
      {-0.5f,-0.5f,0.5f},{-0.5f,0.5f,0.5f},{-0.5f,0.5f,-0.5f},{-0.5f,-0.5f,-0.5f},
      // +Y
      {-0.5f,0.5f,0.5f},{0.5f,0.5f,0.5f},{0.5f,0.5f,-0.5f},{-0.5f,0.5f,-0.5f},
      // -Y
      {-0.5f,-0.5f,-0.5f},{0.5f,-0.5f,-0.5f},{0.5f,-0.5f,0.5f},{-0.5f,-0.5f,0.5f},
      // +Z
      {0.5f,-0.5f,0.5f},{0.5f,0.5f,0.5f},{-0.5f,0.5f,0.5f},{-0.5f,-0.5f,0.5f},
      // -Z
      {-0.5f,-0.5f,-0.5f},{-0.5f,0.5f,-0.5f},{0.5f,0.5f,-0.5f},{0.5f,-0.5f,-0.5f},
    };
    static constexpr float N[6][3] = {
      {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}
    };
    for (int f = 0; f < 6; ++f) {
      const uint32_t b = static_cast<uint32_t>(f * 4);
      for (int c = 0; c < 4; ++c) {
        verts.push_back({P[b + c][0], P[b + c][1], P[b + c][2], N[f][0], N[f][1], N[f][2], 1, 1, 1, mode});
      }
      inds.push_back(b + 0); inds.push_back(b + 1); inds.push_back(b + 2);
      inds.push_back(b + 0); inds.push_back(b + 2); inds.push_back(b + 3);
    }
    sl.indexCount = 36;
    return sl;
  };

  lib.vfxBoxSlice = addUnitCube(lib.vfxVerts, lib.vfxIndices, 0.0f);

  // Quad XZ (mode=1: procedural Stand Aura Seal Ring!)
  {
    MeshSlice sl;
    sl.firstIndex = static_cast<uint32_t>(lib.vfxIndices.size());
    sl.vertexOffset = static_cast<int32_t>(lib.vfxVerts.size());
    lib.vfxVerts.push_back({-0.5f, 0,  0.5f, 0, 1, 0, 1, 1, 1, 1.0f});
    lib.vfxVerts.push_back({ 0.5f, 0,  0.5f, 0, 1, 0, 1, 1, 1, 1.0f});
    lib.vfxVerts.push_back({ 0.5f, 0, -0.5f, 0, 1, 0, 1, 1, 1, 1.0f});
    lib.vfxVerts.push_back({-0.5f, 0, -0.5f, 0, 1, 0, 1, 1, 1, 1.0f});
    lib.vfxIndices.insert(lib.vfxIndices.end(), {0, 1, 2, 0, 2, 3, 0, 2, 1, 0, 3, 2});
    sl.indexCount = 12;
    lib.vfxQuadXZSlice = sl;
  }

  // Quad XY (mode=2: feathered volumetric god-ray shaft!)
  {
    MeshSlice sl;
    sl.firstIndex = static_cast<uint32_t>(lib.vfxIndices.size());
    sl.vertexOffset = static_cast<int32_t>(lib.vfxVerts.size());
    lib.vfxVerts.push_back({-0.5f, -0.5f, 0, 0, 0, 1, 1, 1, 1, 2.0f});
    lib.vfxVerts.push_back({ 0.5f, -0.5f, 0, 0, 0, 1, 1, 1, 1, 2.0f});
    lib.vfxVerts.push_back({ 0.5f,  0.5f, 0, 0, 0, 1, 1, 1, 1, 2.0f});
    lib.vfxVerts.push_back({-0.5f,  0.5f, 0, 0, 0, 1, 1, 1, 1, 2.0f});
    lib.vfxIndices.insert(lib.vfxIndices.end(), {0, 1, 2, 0, 2, 3, 0, 2, 1, 0, 3, 2});
    sl.indexCount = 12;
    lib.vfxQuadXYSlice = sl;
  }

  // Shockwave Ring (32-segment flat hollow ring in XZ)
  {
    MeshSlice sl;
    sl.firstIndex = static_cast<uint32_t>(lib.vfxIndices.size());
    sl.vertexOffset = static_cast<int32_t>(lib.vfxVerts.size());
    const int segs = 32;
    for (int i = 0; i <= segs; ++i) {
      const float a = (static_cast<float>(i) / static_cast<float>(segs)) * math::PI * 2.0f;
      const float c = std::cos(a), s = std::sin(a);
      lib.vfxVerts.push_back({c * 0.78f, 0, s * 0.78f, 0, 1, 0, 1, 1, 1, 0.0f});
      lib.vfxVerts.push_back({c * 1.00f, 0, s * 1.00f, 0, 1, 0, 1, 1, 1, 0.0f});
    }
    for (int i = 0; i < segs; ++i) {
      const uint32_t k = static_cast<uint32_t>(i * 2);
      lib.vfxIndices.insert(lib.vfxIndices.end(), {k, k + 1, k + 3, k, k + 3, k + 2, k, k + 3, k + 1, k, k + 2, k + 3});
    }
    sl.indexCount = static_cast<uint32_t>(segs * 12);
    lib.vfxRingSlice = sl;
  }

  // Cone / Crystal Spike (12-segment vertical cone y in [0..1])
  {
    MeshSlice sl;
    sl.firstIndex = static_cast<uint32_t>(lib.vfxIndices.size());
    sl.vertexOffset = static_cast<int32_t>(lib.vfxVerts.size());
    const int segs = 12;
    lib.vfxVerts.push_back({0, 1.0f, 0, 0, 1, 0, 1, 1, 1, 0.0f}); // apex idx 0
    for (int i = 0; i <= segs; ++i) {
      const float a = (static_cast<float>(i) / static_cast<float>(segs)) * math::PI * 2.0f;
      const float c = std::cos(a), s = std::sin(a);
      lib.vfxVerts.push_back({c * 0.5f, 0.0f, s * 0.5f, c, 0.4f, s, 1, 1, 1, 0.0f});
    }
    for (int i = 0; i < segs; ++i) {
      const uint32_t k = static_cast<uint32_t>(1 + i);
      lib.vfxIndices.insert(lib.vfxIndices.end(), {0, k + 1, k, 0, k, k + 1});
    }
    sl.indexCount = static_cast<uint32_t>(segs * 6);
    lib.vfxConeSlice = sl;
  }

  // Unit Cube for 65,536-instance GPU Compute Debris!
  for (size_t i = 0; i < 24; ++i) {
    const auto& v = lib.vfxVerts[i];
    lib.debrisUnitVerts.push_back({v.px, v.py, v.pz, v.nx, v.ny, v.nz});
  }
  lib.debrisUnitIndices.assign(lib.vfxIndices.begin(), lib.vfxIndices.begin() + 36);
}

} // namespace

uint32_t VoxelAssetLibrary::registerMesh(const BuiltMesh& m, bool castsShadow) {
  MeshEntry entry;
  entry.castsShadow = castsShadow;
  if (!m.opaqueIndices.empty()) {
    entry.opaque.firstIndex = static_cast<uint32_t>(allOpaqueIndices.size());
    entry.opaque.vertexOffset = static_cast<int32_t>(allOpaqueVerts.size());
    entry.opaque.indexCount = static_cast<uint32_t>(m.opaqueIndices.size());
    allOpaqueVerts.insert(allOpaqueVerts.end(), m.opaqueVerts.begin(), m.opaqueVerts.end());
    allOpaqueIndices.insert(allOpaqueIndices.end(), m.opaqueIndices.begin(), m.opaqueIndices.end());
  }
  if (!m.translucentIndices.empty()) {
    entry.translucent.firstIndex = static_cast<uint32_t>(allTransIndices.size());
    entry.translucent.vertexOffset = static_cast<int32_t>(allTransVerts.size());
    entry.translucent.indexCount = static_cast<uint32_t>(m.translucentIndices.size());
    allTransVerts.insert(allTransVerts.end(), m.translucentVerts.begin(), m.translucentVerts.end());
    allTransIndices.insert(allTransIndices.end(), m.translucentIndices.begin(), m.translucentIndices.end());
  }
  totalVoxels += m.voxelCount;
  const uint32_t id = static_cast<uint32_t>(meshes.size());
  meshes.push_back(entry);
  return id;
}

VoxelAssetLibrary buildAllVoxelAssets() {
  VoxelAssetLibrary lib;
  SeededRand rand(20261202u);

  // 1. Batched Static Village Outskirts Sanctuary Diorama (~90k+ micro-voxels!)
  BuiltMesh staticVillage;

  // Ground stepped arena & surrounding valley embankment
  {
    VoxelGrid groundG;
    const int radius = 32;
    for (int x = -radius; x <= radius; ++x) {
      for (int z = -radius; z <= radius; ++z) {
        const float dist = std::hypot(static_cast<float>(x), static_cast<float>(z));
        if (dist > static_cast<float>(radius)) continue;
        uint32_t color = 0x2b3b29u;
        int h = 0;
        if (dist < 13.0f) {
          const int checker = ((x + 100) % 2) ^ ((z + 100) % 2);
          color = checker ? 0x4e5259u : 0x44484fu;
          if (std::abs(dist - 9.5f) < 0.7f || std::abs(dist - 4.2f) < 0.5f) color = 0x676b73u;
        } else if (std::abs(x) <= 2 && z < 16 && z > -24) {
          color = 0x555961u;
        } else if (dist > 20.0f) {
          h = std::min(5, static_cast<int>(std::floor((dist - 20.0f) * 0.42f + (std::sin(x * 0.4f) + std::cos(z * 0.4f)) * 0.6f)));
          color = (h >= 3) ? 0x3b4047u : 0x283827u;
        }
        groundG.set(static_cast<float>(x), static_cast<float>(h), static_cast<float>(z), color, MatKind::Matte, 0.065f);
        for (int fy = 0; fy < h; ++fy) {
          groundG.set(static_cast<float>(x), static_cast<float>(fy), static_cast<float>(z), 0x34302du, MatKind::Matte, 0.06f);
        }
      }
    }
    VoxelGrid::appendTransformed(staticVillage, groundG.build(1.15f, {0, 1, 0}), math::Mat4::identity());
  }

  // Torii Gate, Ancient Shrine, Taiko Bridge, Komainu Statues
  VoxelGrid::appendTransformed(staticVillage, buildToriiGate(), math::translate(0, 0, -13.2f));
  VoxelGrid::appendTransformed(staticVillage, buildAncientShrine(), math::translate(0, 0, -22.5f));
  VoxelGrid::appendTransformed(staticVillage, buildTaikoBridge(), math::translate(0, -0.08f, 15.2f));
  VoxelGrid::appendTransformed(staticVillage, buildKomainu(-1), math::translate(-4.6f, 0, -11.4f) * math::rotateY(0.28f));
  VoxelGrid::appendTransformed(staticVillage, buildKomainu(1), math::translate(4.6f, 0, -11.4f) * math::rotateY(-0.28f));

  // 4 Flanking Village Farmhouses
  struct HousePos { float x, z, rotY; int variant; };
  static constexpr HousePos HOUSES[4] = {
    {-18.5f, -8.5f,  0.58f, 0},
    { 19.0f, -7.5f, -0.62f, 1},
    {-20.5f,  7.5f,  1.28f, 1},
    { 20.0f,  8.5f, -1.35f, 0},
  };
  BuiltMesh house0 = buildVillageHouse(0);
  BuiltMesh house1 = buildVillageHouse(1);
  for (const auto& hp : HOUSES) {
    VoxelGrid::appendTransformed(staticVillage, hp.variant == 0 ? house0 : house1, math::translate(hp.x, 0, hp.z) * math::rotateY(hp.rotY));
  }

  // 6 Stone Lanterns
  static constexpr float LANTERNS[6][2] = {
    {-5.5f, -10.5f}, {5.5f, -10.5f}, {-9.5f, -2.5f}, {9.5f, -2.5f}, {-6.5f, 9.5f}, {6.5f, 9.5f}
  };
  BuiltMesh lantern = buildStoneLantern();
  for (const auto& lp : LANTERNS) {
    VoxelGrid::appendTransformed(staticVillage, lantern, math::translate(lp[0], 0, lp[1]));
  }

  // 34 Encircling Ancient Cedar Trees
  BuiltMesh treeVars[3] = {buildCedarTree(3, rand), buildCedarTree(4, rand), buildCedarTree(5, rand)};
  for (int i = 0; i < 34; ++i) {
    const float angle = (static_cast<float>(i) / 34.0f) * math::PI * 2.0f + (rand.next() - 0.5f) * 0.14f;
    if (std::abs(angle - math::PI * 1.5f) < 0.25f) continue;
    const float dist = 22.5f + rand.next() * 12.5f;
    const float tx = std::cos(angle) * dist;
    const float tz = std::sin(angle) * dist;
    const float sc = 0.85f + rand.next() * 0.55f;
    const float ry = rand.next() * math::PI * 2.0f;
    const math::Mat4 xf = math::translate(tx, dist > 26.0f ? 1.2f : 0.0f, tz) * math::rotateY(ry) * math::scale(sc);
    VoxelGrid::appendTransformed(staticVillage, treeVars[i % 3], xf);
  }
  lib.villageStaticMesh = lib.registerMesh(staticVillage, true);

  // Flowing Mountain Stream & Molten Fissure Planes
  lib.streamMesh = lib.registerMesh(buildPlaneXZMesh(46.0f, 5.2f, 0x3b8ca3u, 0.14f, 0.42f, 2.0f, true), false);
  lib.fissureMesh = lib.registerMesh(buildPlaneXZMesh(24.0f, 24.0f, 0xff441fu, 0.2f, 0.0f, 3.0f, true), false);

  // Swaying Shimenawa Rope & White Paper Shide
  {
    VoxelGrid sg;
    for (int x = -11; x <= 11; ++x) {
      const float sag = std::round(std::cos((static_cast<float>(x) / 11.0f) * math::PI * 0.5f) * -2.0f);
      const float thick = (std::abs(x) < 6) ? 1.0f : 0.0f;
      sg.box(static_cast<float>(x), sag - thick, 0, static_cast<float>(x), sag, 1, 0xc7a35eu, MatKind::Matte, 0.06f);
    }
    for (int sx : {-7, -2, 2, 7}) {
      sg.set(static_cast<float>(sx), -2, 1, 0xf7f4ebu, MatKind::Matte, 0.01f);
      sg.set(static_cast<float>(sx + 1), -3, 1, 0xf7f4ebu, MatKind::Matte, 0.01f);
      sg.set(static_cast<float>(sx), -4, 1, 0xf7f4ebu, MatKind::Matte, 0.01f);
      sg.set(static_cast<float>(sx + 1), -5, 1, 0xf7f4ebu, MatKind::Matte, 0.01f);
    }
    lib.shimenawaMesh = lib.registerMesh(sg.build(0.24f), true);
  }

  // Torii Battle-Damage Fracture Wing
  {
    VoxelGrid fg;
    fg.box(0, 0, -2, 8, 2, 2, 0xb5241bu, MatKind::Matte, 0.04f);
    fg.box(1, 2, -2, 10, 4, 2, 0x1b1718u, MatKind::Matte, 0.04f);
    fg.box(0, 0, 2, 3, 2, 2, 0xff4622u, MatKind::Emissive, 0.0f);
    lib.toriiFractureMesh = lib.registerMesh(fg.build(0.28f, {0, 0, 0}, 1.9f), true);
  }

  // 42 Anti-Gravity Destructible Voxel Rock Chunks
  for (int i = 0; i < 3; ++i) {
    lib.rockSlabMeshes[i] = lib.registerMesh(buildDestructibleRockSlab(i, rand), true);
  }
  for (int i = 0; i < 42; ++i) {
    const float ang = (static_cast<float>(i) / 42.0f) * math::PI * 2.0f + (rand.next() - 0.5f) * 0.25f;
    const float rad = 8.2f + rand.next() * 11.5f;
    const float liftHeight = 4.5f + rand.next() * 12.5f;
    const float liftRad = rad * (0.72f + rand.next() * 0.45f);
    DestructibleChunkInfo info;
    info.meshId = lib.rockSlabMeshes[i % 3];
    info.restPos = {std::cos(ang) * rad, -0.15f, std::sin(ang) * rad};
    info.restRotY = rand.next() * math::PI * 2.0f;
    info.liftPos = {std::cos(ang + 0.35f) * liftRad, liftHeight, std::sin(ang + 0.35f) * liftRad};
    info.spinAxis = math::normalize({rand.next() - 0.5f, rand.next() - 0.5f, rand.next() - 0.5f});
    info.spinSpeed = 0.4f + rand.next() * 1.1f;
    info.threshold = 0.12f + (static_cast<float>(i) / 42.0f) * 0.65f;
    lib.destructibleChunks.push_back(info);
  }

  // 2. Build ALL 10 Articulated Micro-Voxel Characters & Stands!
  for (uint32_t i = 0; i < story::CHARACTER_COUNT; ++i) {
    lib.characters[i] = buildCharacterMeshes(lib, story::CHARACTER_SPECS[i]);
  }

  // 3. Pre-build unique 3D extruded JoJo katakana onomatopoeia meshes from VFX events
  for (const auto& ev : story::getVfxEvents()) {
    if (ev.type == story::VfxType::Onomatopoeia && ev.label && ev.label[0] != '\0') {
      const std::string key = std::string(ev.label) + "_" + std::to_string(ev.color);
      if (lib.onomatopoeiaMeshes.find(key) == lib.onomatopoeiaMeshes.end()) {
        lib.onomatopoeiaMeshes[key] = lib.registerMesh(buildKatakanaMesh(ev.label, ev.color), false);
      }
    }
  }

  // 4. VFX & 65,536-Debris Unit Primitives
  buildVfxAndDebrisPrimitives(lib);

  return lib;
}

} // namespace ie10::voxel
