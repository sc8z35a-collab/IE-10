#pragma once
#include "../story/StoryDataGenerated.hpp"
#include "VoxelGrid.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ie10::voxel {

inline constexpr uint32_t INVALID_MESH = 0xFFFFFFFFu;

struct MeshSlice {
  uint32_t firstIndex = 0;
  uint32_t indexCount = 0;
  int32_t vertexOffset = 0;
};

struct MeshEntry {
  MeshSlice opaque;
  MeshSlice translucent;
  bool castsShadow = true;
};

struct CharacterMeshSet {
  uint32_t torso = INVALID_MESH;
  uint32_t head = INVALID_MESH;
  uint32_t brow = INVALID_MESH;
  uint32_t upperArm = INVALID_MESH;
  uint32_t forearm = INVALID_MESH;
  uint32_t thigh = INVALID_MESH;
  uint32_t shin = INVALID_MESH;
  std::vector<uint32_t> springMeshes; // cape, scarf, or twin-tail segments

  // Articulated Stand meshes
  uint32_t standTorso = INVALID_MESH;
  uint32_t standHead = INVALID_MESH;
  uint32_t standUpperArm = INVALID_MESH;
  uint32_t standForearm = INVALID_MESH; // or spinning drill for Giiru
  uint32_t standExtraUpper = INVALID_MESH;
  uint32_t standExtraFore = INVALID_MESH;
  uint32_t standHalo = INVALID_MESH;
};

struct DestructibleChunkInfo {
  uint32_t meshId = INVALID_MESH;
  math::Vec3 restPos;
  float restRotY = 0.0f;
  math::Vec3 liftPos;
  math::Vec3 spinAxis;
  float spinSpeed = 1.0f;
  float threshold = 0.2f;
};

struct VoxelAssetLibrary {
  std::vector<VoxelVertex> allOpaqueVerts;
  std::vector<uint32_t> allOpaqueIndices;
  std::vector<VoxelVertex> allTransVerts;
  std::vector<uint32_t> allTransIndices;
  std::vector<MeshEntry> meshes;

  // VFX & Debris geometry buffers
  std::vector<VfxVertex> vfxVerts;
  std::vector<uint32_t> vfxIndices;
  MeshSlice vfxBoxSlice;
  MeshSlice vfxQuadXZSlice; // mode=1 aura seal ring
  MeshSlice vfxQuadXYSlice; // mode=2 feathered god-ray plane
  MeshSlice vfxRingSlice;   // shockwave torus/ring
  MeshSlice vfxConeSlice;   // spikes & chrono cone

  std::vector<DebrisVertex> debrisUnitVerts;
  std::vector<uint32_t> debrisUnitIndices;

  // Environment mesh IDs
  uint32_t villageStaticMesh = INVALID_MESH;
  uint32_t streamMesh = INVALID_MESH;
  uint32_t fissureMesh = INVALID_MESH;
  uint32_t shimenawaMesh = INVALID_MESH;
  uint32_t toriiFractureMesh = INVALID_MESH;
  std::array<uint32_t, 3> rockSlabMeshes = {INVALID_MESH, INVALID_MESH, INVALID_MESH};
  std::vector<DestructibleChunkInfo> destructibleChunks;

  // All 10 characters & Stands
  std::array<CharacterMeshSet, story::CHARACTER_COUNT> characters;

  // 3D extruded Japanese katakana onomatopoeia meshes keyed by UTF-8 label
  std::unordered_map<std::string, uint32_t> onomatopoeiaMeshes;

  uint32_t totalVoxels = 0;

  uint32_t registerMesh(const BuiltMesh& m, bool castsShadow = true);
};

VoxelAssetLibrary buildAllVoxelAssets();

} // namespace ie10::voxel
