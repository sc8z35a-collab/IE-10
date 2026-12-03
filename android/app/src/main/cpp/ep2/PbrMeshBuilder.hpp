#pragma once
#include "../core/Math3D.hpp"
#include "../voxel/VoxelSceneBuilder.hpp"
#include "PbrTextureBank.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace ie10::ep2 {

inline constexpr uint32_t EP2_STAGE_COUNT = 12u;
inline constexpr uint32_t EP2_BATTLE_COUNT = 6u;
inline constexpr uint32_t EP2_FIGHTER_COUNT = 11u;
inline constexpr uint32_t EP2_INVALID_MESH = 0xFFFFFFFFu;

struct PbrVertex {
  float px, py, pz;     // position
  float nx, ny, nz;     // smooth normal
  float tx, ty, tz, tw; // tangent + bitangent handedness
  float u, v;           // tiled UV
  float r, g, b, ao;    // linear tint + cavity AO
  float matLayer;       // PbrMaterial index [0..11]
  float roughMul;       // roughness multiplier
  float metalMul;       // metallic multiplier
  float emissive;       // HDR emissive multiplier
};

static_assert(sizeof(PbrVertex) == 80, "PbrVertex must be tightly packed 80 bytes");

struct PbrMeshSlice {
  uint32_t firstIndex = 0;
  uint32_t indexCount = 0;
  int32_t vertexOffset = 0;
};

struct PbrMeshEntry {
  PbrMeshSlice opaque;
  PbrMeshSlice translucent;
  bool castsShadow = true;
};

struct PbrBuiltMesh {
  std::vector<PbrVertex> opaqueVerts;
  std::vector<uint32_t> opaqueIndices;
  std::vector<PbrVertex> transVerts;
  std::vector<uint32_t> transIndices;
};

enum class DestructMat : uint8_t {
  Concrete = 0,
  Glass = 1,
  Steel = 2,
  Wood = 3,
  Crystal = 4,
  Container = 5,
  Titanium = 6,
};

struct DestructibleBlueprint {
  uint32_t meshId = EP2_INVALID_MESH;
  uint32_t shardMeshId = EP2_INVALID_MESH;
  math::Vec3 restPos{0, 0, 0};
  float restRotY = 0.0f;
  math::Vec3 halfExtents{0.5f, 0.5f, 0.5f};
  float mass = 400.0f;
  float maxHp = 100.0f;
  DestructMat mat = DestructMat::Concrete;
  math::Vec3 debrisColor{0.55f, 0.56f, 0.58f};
  float debrisGlow = 0.0f;
  // Structural load-bearing support indices within the same stage (-1 = anchored to ground)
  int32_t supportIds[4] = {-1, -1, -1, -1};
  bool isTranslucent = false;
};

struct Ep2FighterMeshes {
  uint32_t pelvis = EP2_INVALID_MESH;
  uint32_t abdomen = EP2_INVALID_MESH;
  uint32_t chest = EP2_INVALID_MESH;
  uint32_t head = EP2_INVALID_MESH;
  uint32_t pauldronL = EP2_INVALID_MESH;
  uint32_t pauldronR = EP2_INVALID_MESH;
  uint32_t upperArm = EP2_INVALID_MESH;
  uint32_t forearm = EP2_INVALID_MESH;
  uint32_t thigh = EP2_INVALID_MESH;
  uint32_t shin = EP2_INVALID_MESH;
  uint32_t boot = EP2_INVALID_MESH;
  uint32_t weaponL = EP2_INVALID_MESH;
  uint32_t weaponR = EP2_INVALID_MESH;
  uint32_t backRig = EP2_INVALID_MESH;      // halo, chrono ring, rail wings, or extra arms base
  uint32_t extraUpperArm = EP2_INVALID_MESH; // Omega Memen 4-arm extra upper
  uint32_t extraForearm = EP2_INVALID_MESH;  // Omega Memen 4-arm extra forearm
  std::array<uint32_t, 3> clothSegs = {EP2_INVALID_MESH, EP2_INVALID_MESH, EP2_INVALID_MESH};
  float heightScale = 1.0f;
  float shoulderHalfW = 0.25f;
  float hipHalfW = 0.12f;
  float upperArmLen = 0.34f;
  float forearmLen = 0.32f;
  float thighLen = 0.44f;
  float shinLen = 0.44f;
  math::Vec3 accentColor{1.0f, 0.25f, 0.15f};
  math::Vec3 glowColor{1.0f, 0.45f, 0.2f};
  bool hasFourArms = false;
  bool spinsWeapons = false;
};

struct Ep2StageAssets {
  uint32_t staticMesh = EP2_INVALID_MESH;
  float floorY = 0.0f;
  float arenaHalfX = 16.0f;
  float arenaHalfZ = 16.0f;
  std::vector<DestructibleBlueprint> destructibles;
};

struct Ep2AssetLibrary {
  std::vector<PbrVertex> allOpaqueVerts;
  std::vector<uint32_t> allOpaqueIndices;
  std::vector<PbrVertex> allTransVerts;
  std::vector<uint32_t> allTransIndices;
  std::vector<PbrMeshEntry> meshes;

  std::array<Ep2FighterMeshes, EP2_FIGHTER_COUNT> fighters{};
  std::array<Ep2StageAssets, EP2_STAGE_COUNT> stages{};

  // Pre-baked 12-layer 512x512 mipmapped PBR texture bank
  PbrTextureArrayData textureBank;

  uint32_t registerMesh(const PbrBuiltMesh& m, bool castsShadow = true);
};

// Builds all Episode 2 smooth PBR characters, 12 stages, structural destruction blueprints, and 512x512 PBR textures.
Ep2AssetLibrary buildAllEp2Assets(uint32_t textureBaseSize = 512);

} // namespace ie10::ep2
