#pragma once
#include <cstdint>
#include <vector>

namespace ie10::ep2 {

enum class PbrMaterial : uint8_t {
  WetAsphalt = 0,
  ReinforcedConcrete = 1,
  BrushedSteel = 2,
  CurtainGlass = 3,
  SubwayTile = 4,
  MoltenFoundry = 5,
  ShrineTimberStone = 6,
  BasaltCavern = 7,
  ShippingContainer = 8,
  TacticalCarbonArmor = 9,
  CombatClothSkin = 10,
  OrbitalTitaniumCore = 11,
  Count = 12,
};

struct MipLevelData {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> rgba; // width * height * 4 bytes
};

struct PbrTextureArrayData {
  uint32_t baseSize = 512;
  uint32_t layerCount = static_cast<uint32_t>(PbrMaterial::Count);
  uint32_t mipLevels = 10; // log2(512) + 1
  // Indexed as [layer * mipLevels + mip]
  std::vector<MipLevelData> albedoSrgb;
  std::vector<MipLevelData> normalLinear;
  std::vector<MipLevelData> ormLinear; // R=AO, G=Roughness, B=Metallic, A=EmissiveMask
};

// Generates 12 tileable 512x512 PBR material layers (Albedo, Tangent Normal, ORM) with full mip chains.
PbrTextureArrayData generatePbrTextureBank(uint32_t baseSize = 512);

} // namespace ie10::ep2
