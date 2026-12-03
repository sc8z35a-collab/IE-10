#include "Ep2Engine.hpp"
#include <algorithm>
#include <cmath>

namespace ie10::ep2 {

namespace {

constexpr float NEAR_PLANE = 0.16f;
constexpr float FAR_PLANE = 260.0f;

static constexpr std::array<Ep2StageTiming, EP2_STAGE_COUNT> STAGE_TIMINGS = {{
  // idx, battle, start,  end,   wet,  sky,  rain, ember, boss, allies
  { 0, 0,   0.0f,  28.0f, 0.92f,  1.0f, 0.95f, 0.25f,  5, 2}, // St 01: Rainy Neon Downtown (Battle 1a)
  { 1, 0,  28.0f,  58.0f, 0.40f,  2.0f, 0.00f, 0.45f,  5, 2}, // St 02: Underground Subway Station (Battle 1b)
  { 2, 1,  58.0f,  88.0f, 0.35f,  3.0f, 0.25f, 0.55f,  6, 3}, // St 03: Glass Skyscraper 42F (Battle 2a)
  { 3, 1,  88.0f, 118.0f, 0.85f,  4.0f, 0.90f, 0.35f,  6, 3}, // St 04: Collapsing Suspension Bridge (Battle 2b)
  { 4, 2, 118.0f, 148.0f, 0.28f,  5.0f, 0.00f, 1.00f,  7, 4}, // St 05: Heavy Steel Foundry Plant (Battle 3a)
  { 5, 2, 148.0f, 178.0f, 0.78f,  6.0f, 0.55f, 0.30f,  7, 4}, // St 06: Mega Dam Spillway (Battle 3b)
  { 6, 3, 178.0f, 208.0f, 0.45f,  7.0f, 0.15f, 0.55f,  8, 5}, // St 07: Misty Canyon Shrine Approach (Battle 4a)
  { 7, 3, 208.0f, 238.0f, 0.30f,  8.0f, 0.00f, 0.85f,  8, 5}, // St 08: Subterranean Crystal Cavern (Battle 4b)
  { 8, 4, 238.0f, 268.0f, 0.90f,  9.0f, 0.95f, 0.40f,  9, 5}, // St 09: Stormy Container Port (Battle 5a)
  { 9, 4, 268.0f, 298.0f, 0.82f, 10.0f, 0.85f, 0.50f,  9, 5}, // St 10: Skyscraper Rooftop Helipad (Battle 5b)
  {10, 5, 298.0f, 328.0f, 0.20f, 11.0f, 0.00f, 0.90f, 10, 5}, // St 11: Orbital Elevator Stratosphere (Battle 6a)
  {11, 5, 328.0f, 360.0f, 0.25f, 12.0f, 0.00f, 0.95f, 10, 5}, // St 12: Collapsing Core Chamber & Dawn (Battle 6b + Epilogue)
}};

struct StageAtmosphere {
  math::Vec3 skyTop;
  math::Vec3 skyHorizon;
  math::Vec3 fogColor;
  float fogDensity;
  math::Vec3 sunDir;
  math::Vec3 sunColor;
  float sunIntensity;
  math::Vec3 ambientColor;
  float ambientIntensity;
  math::Vec3 rimColor;
  float rimIntensity;
  float godRayIntensity;
  float lightningFlash;
  float skyRift;
  math::Vec3 debrisBaseCol;
};

StageAtmosphere evaluateStageAtmosphere(uint32_t stageIdx, float localT, float stageDur, float t) {
  StageAtmosphere a{};
  const float u = std::clamp(localT / std::max(1.0f, stageDur), 0.0f, 1.0f);
  switch (stageIdx) {
    case 0: // Rainy Neon Downtown
      a.skyTop = math::hexToLinear(0x0b1224u); a.skyHorizon = math::hexToLinear(0x1f2b48u);
      a.fogColor = math::hexToLinear(0x151e34u); a.fogDensity = 0.014f;
      a.sunDir = math::normalize({-0.35f, 0.72f, 0.58f}); a.sunColor = math::hexToLinear(0x78c8ffu); a.sunIntensity = 2.6f;
      a.ambientColor = math::hexToLinear(0x5274a8u); a.ambientIntensity = 1.25f;
      a.rimColor = math::hexToLinear(0x28e4ffu); a.rimIntensity = 1.95f;
      a.godRayIntensity = 0.30f; a.debrisBaseCol = {0.42f, 0.46f, 0.54f};
      break;
    case 1: // Underground Subway Station
      a.skyTop = math::hexToLinear(0x0a0e16u); a.skyHorizon = math::hexToLinear(0x182230u);
      a.fogColor = math::hexToLinear(0x141c28u); a.fogDensity = 0.017f;
      a.sunDir = math::normalize({0.20f, 0.92f, 0.34f}); a.sunColor = math::hexToLinear(0xc8ecffu); a.sunIntensity = 2.9f;
      a.ambientColor = math::hexToLinear(0x6e88a4u); a.ambientIntensity = 1.35f;
      a.rimColor = math::hexToLinear(0xffb848u); a.rimIntensity = 1.65f;
      a.godRayIntensity = 0.18f; a.debrisBaseCol = {0.65f, 0.70f, 0.76f};
      break;
    case 2: // Glass Skyscraper 42F
      a.skyTop = math::hexToLinear(0x0c1832u); a.skyHorizon = math::hexToLinear(0x28446cu);
      a.fogColor = math::hexToLinear(0x16243cu); a.fogDensity = 0.009f;
      a.sunDir = math::normalize({0.55f, 0.62f, 0.56f}); a.sunColor = math::hexToLinear(0xa8dcffu); a.sunIntensity = 3.2f;
      a.ambientColor = math::hexToLinear(0x6a90c4u); a.ambientIntensity = 1.35f;
      a.rimColor = math::hexToLinear(0x4cf0ffu); a.rimIntensity = 2.05f;
      a.godRayIntensity = 0.45f; a.debrisBaseCol = {0.58f, 0.86f, 0.98f};
      break;
    case 3: // Collapsing Suspension Bridge (Lightning Storm)
      a.skyTop = math::hexToLinear(0x0d1522u); a.skyHorizon = math::hexToLinear(0x2c3c4eu);
      a.fogColor = math::hexToLinear(0x1d2938u); a.fogDensity = 0.013f;
      a.sunDir = math::normalize({-0.48f, 0.74f, 0.46f}); a.sunColor = math::hexToLinear(0x98c4eeu); a.sunIntensity = 2.85f;
      a.ambientColor = math::hexToLinear(0x68829cu); a.ambientIntensity = 1.28f;
      a.rimColor = math::hexToLinear(0x8cd8ffu); a.rimIntensity = 1.95f;
      a.godRayIntensity = 0.22f;
      a.lightningFlash = std::min(1.0f, std::max(0.0f, std::sin(t * 2.9f) * std::cos(t * 7.7f) - 0.84f) * 5.2f);
      a.debrisBaseCol = {0.55f, 0.36f, 0.32f};
      break;
    case 4: // Heavy Steel Foundry Plant
      a.skyTop = math::hexToLinear(0x1e0e0au); a.skyHorizon = math::hexToLinear(0x6e2612u);
      a.fogColor = math::hexToLinear(0x2e150eu); a.fogDensity = 0.016f;
      a.sunDir = math::normalize({0.18f, 0.88f, 0.44f}); a.sunColor = math::hexToLinear(0xff9448u); a.sunIntensity = 3.2f;
      a.ambientColor = math::hexToLinear(0xa85a38u); a.ambientIntensity = 1.25f;
      a.rimColor = math::hexToLinear(0xffb43cu); a.rimIntensity = 2.15f;
      a.godRayIntensity = 0.42f; a.debrisBaseCol = {0.72f, 0.44f, 0.24f};
      break;
    case 5: // Mega Dam Spillway (High-Contrast Daylight Mist)
      a.skyTop = math::hexToLinear(0x28568au); a.skyHorizon = math::hexToLinear(0x8cc2e0u);
      a.fogColor = math::hexToLinear(0x527690u); a.fogDensity = 0.011f;
      a.sunDir = math::normalize({0.52f, 0.72f, 0.46f}); a.sunColor = math::hexToLinear(0xfff0d2u); a.sunIntensity = 4.1f;
      a.ambientColor = math::hexToLinear(0x88b4d8u); a.ambientIntensity = 1.40f;
      a.rimColor = math::hexToLinear(0xb4ebffu); a.rimIntensity = 1.65f;
      a.godRayIntensity = 0.65f; a.debrisBaseCol = {0.66f, 0.70f, 0.74f};
      break;
    case 6: // Misty Canyon Shrine Approach (Golden Sunset Fog)
      a.skyTop = math::hexToLinear(0x24344eu); a.skyHorizon = math::hexToLinear(0xe8904cu);
      a.fogColor = math::hexToLinear(0x54443eu); a.fogDensity = 0.014f;
      a.sunDir = math::normalize({-0.58f, 0.56f, 0.58f}); a.sunColor = math::hexToLinear(0xffc272u); a.sunIntensity = 3.85f;
      a.ambientColor = math::hexToLinear(0x9a8ea4u); a.ambientIntensity = 1.32f;
      a.rimColor = math::hexToLinear(0xffcf78u); a.rimIntensity = 1.85f;
      a.godRayIntensity = 0.85f; a.debrisBaseCol = {0.72f, 0.24f, 0.18f};
      break;
    case 7: // Subterranean Crystal Cavern
      a.skyTop = math::hexToLinear(0x0b1624u); a.skyHorizon = math::hexToLinear(0x22384cu);
      a.fogColor = math::hexToLinear(0x162432u); a.fogDensity = 0.015f;
      a.sunDir = math::normalize({0.25f, 0.90f, 0.35f}); a.sunColor = math::hexToLinear(0x62e6ffu); a.sunIntensity = 3.0f;
      a.ambientColor = math::hexToLinear(0x4c7c98u); a.ambientIntensity = 1.30f;
      a.rimColor = math::hexToLinear(0xff7238u); a.rimIntensity = 1.95f;
      a.godRayIntensity = 0.35f; a.debrisBaseCol = {0.38f, 0.84f, 0.96f};
      break;
    case 8: // Stormy Container Port
      a.skyTop = math::hexToLinear(0x0e1828u); a.skyHorizon = math::hexToLinear(0x283e54u);
      a.fogColor = math::hexToLinear(0x1b2c3cu); a.fogDensity = 0.012f;
      a.sunDir = math::normalize({0.42f, 0.78f, 0.46f}); a.sunColor = math::hexToLinear(0xacd4f8u); a.sunIntensity = 3.1f;
      a.ambientColor = math::hexToLinear(0x6a8aa8u); a.ambientIntensity = 1.32f;
      a.rimColor = math::hexToLinear(0x74d2ffu); a.rimIntensity = 1.90f;
      a.godRayIntensity = 0.26f;
      a.lightningFlash = std::min(1.0f, std::max(0.0f, std::sin(t * 3.3f) * std::sin(t * 8.1f) - 0.85f) * 5.0f);
      a.debrisBaseCol = {0.62f, 0.38f, 0.28f};
      break;
    case 9: // Skyscraper Rooftop Helipad (Typhoon Midnight + Neon Skyline)
      a.skyTop = math::hexToLinear(0x0c142au); a.skyHorizon = math::hexToLinear(0x3a2852u);
      a.fogColor = math::hexToLinear(0x1c1c36u); a.fogDensity = 0.010f;
      a.sunDir = math::normalize({-0.46f, 0.76f, 0.45f}); a.sunColor = math::hexToLinear(0xc4b8ffu); a.sunIntensity = 3.1f;
      a.ambientColor = math::hexToLinear(0x747cb2u); a.ambientIntensity = 1.35f;
      a.rimColor = math::hexToLinear(0xff4c78u); a.rimIntensity = 2.05f;
      a.godRayIntensity = 0.35f;
      a.lightningFlash = std::min(1.0f, std::max(0.0f, std::cos(t * 2.7f) * std::sin(t * 9.3f) - 0.86f) * 5.2f);
      a.debrisBaseCol = {0.58f, 0.62f, 0.70f};
      break;
    case 10: // Orbital Elevator Stratosphere (Curved Earth Limb & Blazing Space Sun)
      a.skyTop = math::hexToLinear(0x040712u); a.skyHorizon = math::hexToLinear(0x1c62b8u);
      a.fogColor = math::hexToLinear(0x0c2246u); a.fogDensity = 0.006f;
      a.sunDir = math::normalize({0.64f, 0.58f, 0.50f}); a.sunColor = math::hexToLinear(0xfff4e0u); a.sunIntensity = 4.4f;
      a.ambientColor = math::hexToLinear(0x5288d4u); a.ambientIntensity = 1.35f;
      a.rimColor = math::hexToLinear(0x46e6ffu); a.rimIntensity = 2.15f;
      a.godRayIntensity = 0.55f; a.skyRift = 0.45f + u * 0.45f;
      a.debrisBaseCol = {0.72f, 0.82f, 0.94f};
      break;
    default: { // Stage 11: Collapsing Core Chamber (328..350s) -> Golden Orbital Dawn Epilogue (350..360s)
      const float dawnU = std::clamp((localT - 20.0f) / 10.0f, 0.0f, 1.0f);
      const float ds = dawnU * dawnU * (3.0f - 2.0f * dawnU);
      a.skyTop = math::lerpHexLinear(0x1c0814u, 0x1e4c92u, ds);
      a.skyHorizon = math::lerpHexLinear(0xb42e1cu, 0xffd280u, ds);
      a.fogColor = math::lerpHexLinear(0x32141cu, 0x726460u, ds);
      a.fogDensity = 0.011f - ds * 0.004f;
      a.sunDir = math::normalize({-0.45f + ds * 0.95f, 0.52f + ds * 0.25f, 0.55f});
      a.sunColor = math::lerpHexLinear(0xff6b3cu, 0xffe8b4u, ds);
      a.sunIntensity = 3.8f + ds * 0.7f;
      a.ambientColor = math::lerpHexLinear(0xb86458u, 0xb4d2f4u, ds);
      a.ambientIntensity = 1.35f + ds * 0.25f;
      a.rimColor = math::lerpHexLinear(0xffb848u, 0x9ce2ffu, ds);
      a.rimIntensity = 2.05f - ds * 0.35f;
      a.godRayIntensity = 0.45f + ds * 0.65f;
      a.skyRift = std::max(0.0f, 1.0f - ds * 1.4f);
      a.debrisBaseCol = {0.92f, 0.68f, 0.28f};
      break;
    }
  }
  return a;
}

// Analytical 2-Bone IK Solver (Law of Cosines) — returns exact elbow/knee world position!
struct TwoBoneResult {
  math::Vec3 midJoint;
  math::Vec3 endPos;
};

TwoBoneResult solveTwoBoneIK(const math::Vec3& root, const math::Vec3& target,
                             float L1, float L2, const math::Vec3& poleHint) {
  const math::Vec3 toTarget = target - root;
  const float rawDist = math::length(toTarget);
  const float minD = std::abs(L1 - L2) + 0.02f;
  const float maxD = (L1 + L2) - 0.004f;
  const float d = std::clamp(rawDist, minD, maxD);
  const math::Vec3 dir = (rawDist > 1e-4f) ? (toTarget * (1.0f / rawDist)) : math::Vec3{0, -1, 0};

  const float cosA = std::clamp((L1 * L1 + d * d - L2 * L2) / (2.0f * L1 * d), -1.0f, 1.0f);
  const float sinA = std::sqrt(std::max(0.0f, 1.0f - cosA * cosA));

  math::Vec3 bend = poleHint - dir * math::dot(poleHint, dir);
  if (math::lengthSq(bend) < 1e-5f) {
    const math::Vec3 fallback = (std::abs(dir.y) < 0.9f) ? math::Vec3{0, 1, 0} : math::Vec3{0, 0, 1};
    bend = math::cross(dir, fallback);
  }
  bend = math::normalize(bend);

  return {
    root + dir * (L1 * cosA) + bend * (L1 * sinA),
    root + dir * d
  };
}

// Right-handed bone transform with origin at `start` and local `-Y` pointing to `end`!
math::Mat4 alignBoneDownY(const math::Vec3& start, const math::Vec3& end, const math::Vec3& forwardHint) {
  const math::Vec3 yAxis = math::normalize(start - end); // local +Y points opposite to bone direction (-Y -> end)
  math::Vec3 zAxis = forwardHint - yAxis * math::dot(forwardHint, yAxis);
  if (math::lengthSq(zAxis) < 1e-5f) {
    const math::Vec3 alt = (std::abs(yAxis.z) < 0.9f) ? math::Vec3{0, 0, 1} : math::Vec3{1, 0, 0};
    zAxis = alt - yAxis * math::dot(alt, yAxis);
  }
  zAxis = math::normalize(zAxis);
  const math::Vec3 xAxis = math::normalize(math::cross(yAxis, zAxis));
  zAxis = math::cross(xAxis, yAxis);

  math::Mat4 m = math::Mat4::identity();
  m.m[0] = xAxis.x; m.m[1] = xAxis.y; m.m[2]  = xAxis.z;
  m.m[4] = yAxis.x; m.m[5] = yAxis.y; m.m[6]  = yAxis.z;
  m.m[8] = zAxis.x; m.m[9] = zAxis.y; m.m[10] = zAxis.z;
  m.m[12] = start.x; m.m[13] = start.y; m.m[14] = start.z;
  return m;
}

// Dynamic fighting locus that sweeps continuously across each stage's destructible landmarks!
math::Vec3 computeStageClashCenter(uint32_t stageIdx, float localT, float stageDur) {
  const float u = std::clamp(localT / std::max(1.0f, stageDur), 0.0f, 1.0f);
  const float a = u * math::PI * 2.2f + static_cast<float>(stageIdx) * 0.9f;
  switch (stageIdx) {
    case 0: return {std::sin(a * 1.4f) * 5.8f, 0.0f, -6.5f + u * 13.5f};       // Down neon street past pillars & cars
    case 1: return {std::sin(a * 1.6f) * 4.6f, 0.0f, -9.5f + u * 19.0f};       // Along subway platform & train cars
    case 2: return {std::cos(a * 1.3f) * 8.5f, 0.0f, std::sin(a * 1.3f) * 8.2f}; // Sweeping glass perimeter walls
    case 3: return {std::sin(a * 1.8f) * 5.8f, 0.0f, -10.5f + u * 21.0f};      // Racing down suspension bridge
    case 4: return {std::cos(a * 1.4f) * 6.8f, 0.0f, std::sin(a * 1.5f) * 7.2f}; // Around molten steel trough & furnaces
    case 5: return {std::sin(a * 1.5f) * 8.4f, 0.0f, -5.5f + u * 12.5f};       // Across dam spillway buttresses
    case 6: return {std::sin(a * 1.4f) * 4.8f, 0.0f, -10.0f + u * 20.0f};      // Weaving down torii colonnade
    case 7: return {std::cos(a * 1.5f) * 7.2f, 0.0f, std::sin(a * 1.3f) * 7.8f}; // Among cavern crystals & arches
    case 8: return {std::sin(a * 1.6f) * 6.8f, 0.0f, -8.5f + u * 17.0f};       // Slamming through container stacks
    case 9: return {std::cos(a * 1.4f) * 8.2f, 0.22f, std::sin(a * 1.4f) * 8.2f}; // Orbiting 300m rooftop H-pad
    case 10: return {std::cos(a * 1.3f) * 7.8f, 0.0f, std::sin(a * 1.3f) * 7.8f}; // Orbital climber deck pylons
    default: {
      if (localT >= 22.0f) return {0.0f, 0.0f, 0.0f}; // Dawn Epilogue heroic assembly
      return {std::cos(a * 1.5f) * 7.6f, 0.0f, std::sin(a * 1.5f) * 7.6f};
    }
  }
}

story::Ep2FoleyKind foleyForMaterial(DestructMat mat) {
  switch (mat) {
    case DestructMat::Glass: return story::Ep2FoleyKind::GlassShatter;
    case DestructMat::Wood: return story::Ep2FoleyKind::WoodSplinter;
    case DestructMat::Crystal: return story::Ep2FoleyKind::CrystalBreak;
    case DestructMat::Steel:
    case DestructMat::Container:
    case DestructMat::Titanium: return story::Ep2FoleyKind::MetalParry;
    default: return story::Ep2FoleyKind::ConcreteCollapse;
  }
}

} // namespace

const std::array<Ep2StageTiming, EP2_STAGE_COUNT>& getEp2StageTimings() {
  return STAGE_TIMINGS;
}

uint32_t Ep2Engine::findStageIndex(float t) {
  const float tc = std::clamp(t, 0.0f, EP2_DURATION);
  for (uint32_t i = 0; i < EP2_STAGE_COUNT; ++i) {
    if (tc < STAGE_TIMINGS[i].endSec) return i;
  }
  return EP2_STAGE_COUNT - 1u;
}

Ep2Engine::Ep2Engine() {
  blocks_.reserve(96);
  resetSimulationState();
}

void Ep2Engine::resetSimulationState() {
  currentStageIdx_ = 0xFFFFFFFFu;
  stageSimLocalT_ = 0.0f;
  lastBeatTriggered_ = -1;
  needsDebrisReset_ = true;
  for (auto& f : fighters_) {
    f.trailInit = false;
    f.vel = {0, 0, 0};
  }
}

void Ep2Engine::setCameraMode(story::CameraMode mode, int32_t fighterIndex) {
  if (mode == story::CameraMode::StandCam && fighterIndex >= 0 && fighterIndex < static_cast<int32_t>(EP2_FIGHTER_COUNT)) {
    if (fighterTargetIdx_ != fighterIndex) {
      targetYawOffset_ = 0.0f;
      targetPitchOffset_ = 0.14f;
    }
    camMode_ = story::CameraMode::StandCam;
    fighterTargetIdx_ = fighterIndex;
  } else if (mode == story::CameraMode::Free) {
    camMode_ = story::CameraMode::Free;
    fighterTargetIdx_ = -1;
    freeTarget_ = camLook_;
    const math::Vec3 rel = camPos_ - freeTarget_;
    freeDist_ = std::clamp(math::length(rel), 3.0f, 34.0f);
    freeYaw_ = std::atan2(rel.x, rel.z);
    freePitch_ = std::clamp(std::asin(std::clamp(rel.y / std::max(0.1f, freeDist_), -0.92f, 0.92f)), 0.06f, 1.35f);
  } else {
    camMode_ = story::CameraMode::Cinematic;
    fighterTargetIdx_ = -1;
  }
}

void Ep2Engine::onTouchDrag(float dxNorm, float dyNorm) {
  if (camMode_ == story::CameraMode::StandCam) {
    targetYawOffset_ = std::clamp(targetYawOffset_ - dxNorm * 3.2f, -1.6f, 1.6f);
    targetPitchOffset_ = std::clamp(targetPitchOffset_ + dyNorm * 2.2f, -0.35f, 0.75f);
  } else if (camMode_ == story::CameraMode::Free) {
    freeYaw_ -= dxNorm * 4.2f;
    freePitch_ = std::clamp(freePitch_ + dyNorm * 2.8f, 0.06f, 1.42f);
  }
}

void Ep2Engine::onTouchPinch(float scaleFactor) {
  if (camMode_ == story::CameraMode::Free && scaleFactor > 0.1f) {
    freeDist_ = std::clamp(freeDist_ / scaleFactor, 2.8f, 38.0f);
  }
}

void Ep2Engine::resetStageDestruction(const Ep2StageAssets& stageAssets, uint32_t stageIdx) {
  currentStageIdx_ = stageIdx;
  stageSimLocalT_ = 0.0f;
  lastBeatTriggered_ = -1;
  needsDebrisReset_ = true;
  blocks_.clear();
  blocks_.resize(stageAssets.destructibles.size());
  for (size_t i = 0; i < stageAssets.destructibles.size(); ++i) {
    const auto& bp = stageAssets.destructibles[i];
    auto& rt = blocks_[i];
    rt.pos = bp.restPos;
    rt.vel = {0, 0, 0};
    rt.rot = math::rotateY(bp.restRotY);
    rt.angVel = {0, 0, 0};
    rt.hp = bp.maxHp;
    rt.fractured = false;
    rt.useShardMesh = false;
    rt.collapsedPending = false;
    rt.collapseDelay = 0.0f;
    rt.heatFlash = 0.0f;
    rt.bounceCount = 0;
  }
}

void Ep2Engine::applyDestructionImpulse(
  const Ep2StageAssets& stageAssets, const math::Vec3& origin, const math::Vec3& dir,
  float radius, float impulse, float damage, bool emitAudio,
  std::vector<DebrisBurstRec>& bursts, std::vector<story::Ep2AudioEvent>& audioEvents, uint32_t eventSalt
) {
  const size_t n = std::min(blocks_.size(), stageAssets.destructibles.size());
  bool anyAudio = false;
  for (size_t i = 0; i < n; ++i) {
    const auto& bp = stageAssets.destructibles[i];
    auto& rt = blocks_[i];
    const math::Vec3 delta = rt.pos - origin;
    const float dist = math::length(delta);
    const float effRad = radius + math::length(bp.halfExtents) * 0.65f;
    if (dist > effRad) continue;

    const float falloff = std::clamp(1.0f - dist / std::max(0.5f, effRad), 0.15f, 1.0f);
    rt.hp -= damage * falloff;
    rt.heatFlash = std::max(rt.heatFlash, falloff);

    if (rt.hp <= 0.0f) {
      const bool newlyBroken = !rt.fractured;
      rt.fractured = true;
      if (bp.mat == DestructMat::Glass) rt.useShardMesh = true;
      const math::Vec3 pushDir = math::normalize((dist > 0.1f ? delta * (1.0f / dist) : math::Vec3{0, 1, 0}) * 0.65f + dir * 0.65f + math::Vec3{0, 0.42f, 0});
      const float dv = (impulse * falloff) / std::max(140.0f, bp.mass);
      rt.vel += pushDir * std::clamp(dv * 9.5f, 4.2f, 22.0f);
      rt.vel.y = std::max(rt.vel.y, 3.2f + falloff * 5.2f);
      const math::Vec3 torqueAxis = math::normalize(math::cross({0.0f, 1.0f, 0.12f}, pushDir) + math::Vec3{0.18f, 0.22f, -0.14f});
      rt.angVel += torqueAxis * (2.6f + falloff * 5.2f);

      if (newlyBroken && bursts.size() < 8) {
        bursts.push_back({
          rt.pos, std::max(1.2f, math::length(bp.halfExtents)),
          pushDir, 1.4f + falloff * 1.4f, bp.debrisColor, std::max(bp.debrisGlow, 0.35f)
        });
      }
      if (newlyBroken && emitAudio && !anyAudio) {
        audioEvents.push_back({eventSalt ^ static_cast<uint32_t>(i * 2654435761u), foleyForMaterial(bp.mat), std::min(1.0f, 0.65f + falloff * 0.4f), std::clamp(rt.pos.x / 14.0f, -0.7f, 0.7f)});
        anyAudio = true;
      }
    }
  }
}

void Ep2Engine::stepDestructionPhysics(
  const Ep2StageAssets& stageAssets, float dt,
  std::vector<DebrisBurstRec>& bursts, std::vector<story::Ep2AudioEvent>& audioEvents, uint32_t frameSalt
) {
  const size_t n = std::min(blocks_.size(), stageAssets.destructibles.size());
  constexpr float GRAVITY = -19.2f;

  // 1. Structural Connectivity & Load-Bearing Chain Collapse Pass!
  for (size_t i = 0; i < n; ++i) {
    auto& rt = blocks_[i];
    if (rt.fractured) continue;
    const auto& bp = stageAssets.destructibles[i];
    bool hasAnySupportLink = false;
    bool anySupportIntact = false;
    math::Vec3 lostSupportDir{0, 0, 0};
    for (int s = 0; s < 4; ++s) {
      const int32_t sid = bp.supportIds[s];
      if (sid < 0 || static_cast<size_t>(sid) >= n) continue;
      hasAnySupportLink = true;
      const auto& sup = blocks_[static_cast<size_t>(sid)];
      const bool intact = !sup.fractured && math::lengthSq(sup.pos - stageAssets.destructibles[static_cast<size_t>(sid)].restPos) < 0.25f;
      if (intact) {
        anySupportIntact = true;
      } else {
        lostSupportDir += (stageAssets.destructibles[static_cast<size_t>(sid)].restPos - bp.restPos);
      }
    }
    if (hasAnySupportLink && !anySupportIntact) {
      if (!rt.collapsedPending) {
        rt.collapsedPending = true;
        rt.collapseDelay = 0.05f + static_cast<float>(i % 5) * 0.025f;
      } else {
        rt.collapseDelay -= dt;
        if (rt.collapseDelay <= 0.0f) {
          rt.fractured = true;
          rt.hp = 0.0f;
          rt.heatFlash = 0.85f;
          const math::Vec3 tilt = (math::lengthSq(lostSupportDir) > 0.01f) ? math::normalize(lostSupportDir) : math::Vec3{0.4f, 0.0f, 0.3f};
          rt.vel = {tilt.x * 2.8f, -1.5f, tilt.z * 2.8f};
          rt.angVel = {tilt.z * 3.1f + 0.6f, 0.8f, -tilt.x * 3.1f - 0.5f};
          if (bursts.size() < 8) {
            bursts.push_back({rt.pos, std::max(1.2f, math::length(bp.halfExtents)), {tilt.x, -0.5f, tilt.z}, 1.35f, bp.debrisColor, bp.debrisGlow});
          }
          audioEvents.push_back({frameSalt ^ static_cast<uint32_t>(i * 40503u + 17u), foleyForMaterial(bp.mat), 0.72f, std::clamp(rt.pos.x / 14.0f, -0.7f, 0.7f)});
        }
      }
    }
  }

  // 2. Rigid-Body Integration, Floor Collision, Secondary Shatter & Domino Toppling!
  for (size_t i = 0; i < n; ++i) {
    auto& rt = blocks_[i];
    rt.heatFlash = std::max(0.0f, rt.heatFlash - dt * 1.6f);
    if (!rt.fractured) continue;
    const auto& bp = stageAssets.destructibles[i];

    rt.vel.y += GRAVITY * dt;
    rt.pos += rt.vel * dt;
    const float angSpd = math::length(rt.angVel);
    if (angSpd > 0.01f) {
      rt.rot = math::rotateAxis(rt.angVel * (1.0f / angSpd), angSpd * dt) * rt.rot;
    }

    const float halfScale = rt.useShardMesh ? 0.56f : 1.0f;
    const float effY = std::min(bp.halfExtents.x, std::min(bp.halfExtents.y, bp.halfExtents.z)) * halfScale * 0.92f;
    const float floorLimit = stageAssets.floorY + effY;

    if (rt.pos.y < floorLimit) {
      rt.pos.y = floorLimit;
      const float impactSpd = -rt.vel.y;
      if (impactSpd > 5.8f && rt.bounceCount == 0) {
        // High-speed ground slam splits heavy blocks into fractured rubble shards & sprays dust/sparks!
        if (!rt.useShardMesh && bp.mat != DestructMat::Container) {
          rt.useShardMesh = true;
        }
        if (bursts.size() < 8) {
          bursts.push_back({{rt.pos.x, stageAssets.floorY + 0.25f, rt.pos.z}, 1.6f, {0.0f, 1.0f, 0.0f}, 1.25f, bp.debrisColor, bp.debrisGlow});
        }
      }
      const float restit = (bp.mat == DestructMat::Steel || bp.mat == DestructMat::Container) ? 0.30f
                         : (bp.mat == DestructMat::Glass ? 0.14f : 0.22f);
      rt.vel.y = (impactSpd > 1.2f) ? (impactSpd * restit) : 0.0f;
      rt.vel.x *= 0.74f;
      rt.vel.z *= 0.74f;
      rt.angVel = rt.angVel * 0.68f;
      ++rt.bounceCount;
    }

    // Domino Block-to-Block Collision Transfer (moving heavy debris knocks down adjacent intact structures!)
    const float spdSq = math::lengthSq(rt.vel);
    if (spdSq > 20.0f) {
      const float radA = math::length(bp.halfExtents) * 0.62f;
      for (size_t j = 0; j < n; ++j) {
        if (i == j || blocks_[j].fractured) continue;
        const auto& bpB = stageAssets.destructibles[j];
        const float radSum = radA + math::length(bpB.halfExtents) * 0.58f;
        const math::Vec3 d = blocks_[j].pos - rt.pos;
        if (math::lengthSq(d) < radSum * radSum) {
          blocks_[j].hp -= 65.0f;
          if (blocks_[j].hp <= 0.0f) {
            blocks_[j].fractured = true;
            blocks_[j].heatFlash = 0.75f;
            const math::Vec3 dir = math::normalize(rt.vel + math::Vec3{0, 2.2f, 0});
            blocks_[j].vel = dir * (std::sqrt(spdSq) * 0.58f);
            blocks_[j].angVel = {dir.z * 3.2f, 1.4f, -dir.x * 3.2f};
            rt.vel = rt.vel * 0.65f;
          }
        }
      }
    }

    // Softly contain flying rubble inside extended stage envelope
    const float maxR = std::max(stageAssets.arenaHalfX, stageAssets.arenaHalfZ) + 10.0f;
    if (std::abs(rt.pos.x) > maxR) { rt.pos.x = std::clamp(rt.pos.x, -maxR, maxR); rt.vel.x *= -0.45f; }
    if (std::abs(rt.pos.z) > maxR) { rt.pos.z = std::clamp(rt.pos.z, -maxR, maxR); rt.vel.z *= -0.45f; }
  }
}

void Ep2Engine::advanceStageSimulationTo(
  const Ep2AssetLibrary& assets, uint32_t stageIdx, float localT,
  std::vector<DebrisBurstRec>& bursts, std::vector<story::Ep2AudioEvent>& audioEvents, bool emitAudio
) {
  const auto& stTiming = STAGE_TIMINGS[stageIdx];
  const auto& stAssets = assets.stages[stageIdx];
  const float stageDur = stTiming.endSec - stTiming.startSec;

  if (currentStageIdx_ != stageIdx || localT < stageSimLocalT_ - 0.001f || (localT - stageSimLocalT_) > 1.2f) {
    resetStageDestruction(stAssets, stageIdx);
  }

  constexpr float BEAT_INTERVAL = 0.36f; // ~2.78 simultaneous martial beats/second!
  constexpr float STEP_DT = 1.0f / 45.0f;
  const float targetT = std::clamp(localT, 0.0f, stageDur);

  // Stop new destructive impacts during final 10s Dawn Epilogue (Stage 11, localT > 21.5s)
  const float maxCombatLocalT = (stageIdx == EP2_STAGE_COUNT - 1u) ? 21.5f : stageDur;

  while (stageSimLocalT_ + 1e-4f < targetT) {
    const float step = std::min(STEP_DT, targetT - stageSimLocalT_);
    stageSimLocalT_ += step;

    const bool isFinalFrameStep = (targetT - stageSimLocalT_) <= STEP_DT * 1.1f;
    const bool allowEmit = emitAudio && isFinalFrameStep;

    if (stageSimLocalT_ <= maxCombatLocalT) {
      const int32_t beatIdx = static_cast<int32_t>(std::floor(stageSimLocalT_ / BEAT_INTERVAL));
      if (beatIdx > lastBeatTriggered_) {
        lastBeatTriggered_ = beatIdx;
        const math::Vec3 center = computeStageClashCenter(stageIdx, stageSimLocalT_, stageDur);

        // Every combat beat triggers crisp Foley; every 2nd/3rd beat slams an enemy or shockwave INTO the nearest intact destructible structure!
        if (allowEmit) {
          const story::Ep2FoleyKind fk = (beatIdx % 4 == 0) ? story::Ep2FoleyKind::MetalParry
                                       : (beatIdx % 4 == 2) ? story::Ep2FoleyKind::HeavySlam
                                                            : story::Ep2FoleyKind::StrikeHit;
          audioEvents.push_back({
            static_cast<uint32_t>(stageIdx * 10000 + beatIdx * 31 + 3),
            fk, (beatIdx % 3 == 0) ? 1.0f : 0.78f, std::clamp(center.x / 12.0f, -0.65f, 0.65f)
          });
        }

        // Find the closest intact destructible block to the live combat locus and slam into it!
        // Paced cleanly every 4th beat (~1.44s) so destruction escalates progressively across the full 30s stage
        // (leaving intact architectural landmarks framing actively shattering columns & debris!).
        if (beatIdx >= 2 && (beatIdx % 4 == 1)) {
          size_t bestIdx = stAssets.destructibles.size();
          float bestDistSq = 1e9f;
          for (size_t bi = 0; bi < blocks_.size(); ++bi) {
            if (blocks_[bi].fractured) continue;
            // Prioritize ground/lower support pillars so upper beams/containers cascade naturally!
            const float yBias = (stAssets.destructibles[bi].supportIds[0] < 0) ? 0.65f : 1.35f;
            const float dSq = math::lengthSq(blocks_[bi].pos - center) * yBias;
            if (dSq < bestDistSq) { bestDistSq = dSq; bestIdx = bi; }
          }
          if (bestIdx < blocks_.size()) {
            const math::Vec3 hitPos = blocks_[bestIdx].pos;
            const math::Vec3 blastDir = math::normalize(hitPos - center + math::Vec3{0.0f, 0.38f, 0.0f});
            const bool isBigBreak = (beatIdx % 12 == 5);
            const float dmg = isBigBreak ? 128.0f : 92.0f;
            const float rad = isBigBreak ? 3.8f : 2.6f;
            const float imp = isBigBreak ? 640.0f : 440.0f;
            std::vector<DebrisBurstRec> dummyBursts;
            std::vector<story::Ep2AudioEvent> dummyAudio;
            applyDestructionImpulse(
              stAssets, hitPos, blastDir, rad, imp, dmg, allowEmit,
              isFinalFrameStep ? bursts : dummyBursts,
              allowEmit ? audioEvents : dummyAudio,
              static_cast<uint32_t>(stageIdx * 10000 + beatIdx * 97)
            );
            if (allowEmit && isBigBreak) {
              audioEvents.push_back({static_cast<uint32_t>(stageIdx * 10000 + beatIdx * 53 + 7), story::Ep2FoleyKind::ShockwaveBoom, 0.95f, 0.0f});
            }
          }
        }
      }
    }

    std::vector<DebrisBurstRec> dummyB;
    std::vector<story::Ep2AudioEvent> dummyA;
    stepDestructionPhysics(stAssets, step,
                           isFinalFrameStep ? bursts : dummyB,
                           allowEmit ? audioEvents : dummyA,
                           static_cast<uint32_t>(stageIdx * 20000 + static_cast<uint32_t>(stageSimLocalT_ * 100.0f)));
  }
}

void Ep2Engine::evaluateFrame(
  const Ep2AssetLibrary& assets,
  float t,
  float dt,
  float aspect,
  uint32_t renderW,
  uint32_t renderH,
  float activeDebrisRatio,
  bool snapCamera,
  story::FrameSceneOutput& out
) {
  t = std::clamp(t, 0.0f, EP2_DURATION);
  const float clampedDt = std::clamp(dt, 0.001f, 0.05f);
  const uint32_t stageIdx = findStageIndex(t);
  const auto& stTiming = STAGE_TIMINGS[stageIdx];
  const auto& stAssets = assets.stages[stageIdx];
  const float stageDur = stTiming.endSec - stTiming.startSec;
  const float localT = std::clamp(t - stTiming.startSec, 0.0f, stageDur);
  const bool isEpilogue = (stageIdx == EP2_STAGE_COUNT - 1u && localT >= 22.0f);

  // Clear outputs cleanly (reuse capacity — zero per-frame allocation churn!)
  out.opaqueDraws.clear();
  out.translucentDraws.clear();
  out.ep2OpaqueDraws.clear();
  out.ep2TransDraws.clear();
  out.vfxDraws.clear();
  out.ep2AudioEvents.clear();
  out.ep2OpaqueDraws.reserve(460);
  out.ep2TransDraws.reserve(80);
  out.vfxDraws.reserve(220);

  out.episodeIndex = 2;
  out.activeStageIndex = stageIdx;
  out.activeBattleIndex = stTiming.battleIndex;
  out.storyTime = t;
  out.activeCharacters = 0;
  out.activeStands = 0;
  out.activeStrikeCount = 0;
  out.cameraShakeAmplitude = EP2_CAMERA_SHAKE_AMPLITUDE; // HARD INVARIANT = 0.0f!

  const bool stageChanged = (stageIdx != currentStageIdx_);
  if (stageChanged) {
    out.ep2AudioEvents.push_back({static_cast<uint32_t>(stageIdx * 777 + 1), story::Ep2FoleyKind::StageCut, 0.85f, 0.0f});
    for (auto& f : fighters_) f.trailInit = false;
  }

  // 1. Advance Real Structural Rigid-Body Destruction Physics deterministically to `localT`
  std::vector<DebrisBurstRec> frameBursts;
  frameBursts.reserve(8);
  advanceStageSimulationTo(assets, stageIdx, localT, frameBursts, out.ep2AudioEvents, true);

  // 2. Stage Static PBR Architecture + All Live Structural / Collapsed Rigid-Body Blocks
  out.ep2OpaqueDraws.push_back({stAssets.staticMesh, math::Mat4::identity(), {1, 1, 1, 1}, true});
  if (assets.meshes[stAssets.staticMesh].translucent.indexCount > 0) {
    out.ep2TransDraws.push_back({stAssets.staticMesh, math::Mat4::identity(), {1, 1, 1, 0.72f}, false});
  }

  uint32_t fracturedCount = 0;
  for (size_t i = 0; i < blocks_.size(); ++i) {
    if (blocks_[i].fractured) ++fracturedCount;
  }
  out.fracturedBlockCount = fracturedCount;
  out.totalStageBlocks = static_cast<uint32_t>(blocks_.size());

  // 3. Stage Atmosphere, Dynamic 16 Lights & 3D VXGI Radiance Emitters
  const StageAtmosphere atm = evaluateStageAtmosphere(stageIdx, localT, stageDur, t);

  uint32_t vxgiCount = 0;
  auto pushVxgi = [&](const math::Vec3& pos, float radius, const math::Vec3& col, float intensity) {
    if (vxgiCount >= 24 || intensity <= 0.02f) return;
    out.vxgiUbo.emitterPosRadius[vxgiCount] = {pos, radius};
    out.vxgiUbo.emitterColInt[vxgiCount] = {col, intensity};
    ++vxgiCount;
  };
  for (int i = 0; i < 16; ++i) {
    out.frameUbo.pointLightsPos[i] = {0, 0, 0, 1.0f};
    out.frameUbo.pointLightsCol[i] = {0, 0, 0, 0.0f};
  }
  int nextLight = 0;
  auto pushLight = [&](const math::Vec3& pos, float range, const math::Vec3& col, float intensity) {
    if (nextLight < 16 && intensity > 0.05f) {
      out.frameUbo.pointLightsPos[nextLight] = {pos, range};
      out.frameUbo.pointLightsCol[nextLight] = {col, intensity};
      ++nextLight;
    }
  };

  // Biome-specific environmental practical lights (neon signs, subway fluorescents, foundry lava, cavern crystals, orbital beacons)
  switch (stageIdx) {
    case 0: // Neon Downtown: alternating cyan/magenta/amber street lights
      for (int i = 0; i < 6; ++i) {
        const float lx = (i % 2 == 0) ? -12.5f : 12.5f;
        const float lz = -12.0f + static_cast<float>(i / 2) * 12.0f;
        const math::Vec3 c = (i % 3 == 0) ? math::hexToLinear(0x20e4ffu) : (i % 3 == 1 ? math::hexToLinear(0xff2a78u) : math::hexToLinear(0xff9b28u));
        pushLight({lx, 4.5f, lz}, 22.0f, c, 5.2f);
        pushVxgi({lx, 4.0f, lz}, 16.0f, c, 1.9f);
      }
      break;
    case 1: // Subway fluorescent ceiling banks
      for (int i = 0; i < 6; ++i) {
        const float lz = -15.0f + static_cast<float>(i) * 6.0f;
        const float flick = (i == 2) ? (3.2f + std::sin(t * 27.0f) * 1.4f) : 4.6f;
        const math::Vec3 c = math::hexToLinear(0xd0eeffu);
        pushLight({(i % 2 == 0) ? -4.0f : 4.0f, 8.2f, lz}, 18.0f, c, flick);
        pushVxgi({0.0f, 7.0f, lz}, 14.0f, c, 1.5f);
      }
      break;
    case 4: // Steel Foundry molten channel & furnace glow
      for (int i = 0; i < 6; ++i) {
        const float lz = -12.0f + static_cast<float>(i) * 5.0f;
        const math::Vec3 c = math::hexToLinear(0xff6218u);
        pushLight({0.0f, 1.2f, lz}, 18.0f, c, 6.2f + std::sin(t * 6.0f + static_cast<float>(i)) * 0.8f);
        pushVxgi({0.0f, 1.8f, lz}, 15.0f, c, 2.2f);
      }
      break;
    case 6: // Misty Shrine glowing lanterns
      for (int i = 0; i < 6; ++i) {
        const float lx = (i % 2 == 0) ? -7.8f : 7.8f;
        const float lz = -10.0f + static_cast<float>(i / 2) * 10.0f;
        const math::Vec3 c = math::hexToLinear(0xffb446u);
        pushLight({lx, 2.2f, lz}, 16.0f, c, 4.4f);
        pushVxgi({lx, 2.2f, lz}, 12.0f, c, 1.45f);
      }
      break;
    case 7: // Cavern glowing cyan crystals + abyssal magma underglow
      for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) * math::PI * 0.5f + 0.4f;
        const math::Vec3 c = math::hexToLinear(0x38e4ffu);
        pushLight({std::cos(a) * 9.0f, 3.2f, std::sin(a) * 9.0f}, 19.0f, c, 5.0f);
        pushVxgi({std::cos(a) * 9.0f, 3.2f, std::sin(a) * 9.0f}, 14.0f, c, 1.8f);
      }
      pushLight({0.0f, -2.5f, 0.0f}, 28.0f, math::hexToLinear(0xff4a18u), 5.5f);
      pushVxgi({0.0f, 0.8f, 0.0f}, 18.0f, math::hexToLinear(0xff4a18u), 1.6f);
      break;
    default: // Skyscraper, Bridge, Dam, Port, Rooftop, Orbital, Core
      for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) * math::PI * 0.5f + 0.5f;
        const math::Vec3 c = (stageIdx >= 10) ? math::hexToLinear(0x38e2ffu) : atm.rimColor;
        pushLight({std::cos(a) * 11.0f, 6.0f, std::sin(a) * 11.0f}, 24.0f, c, 4.2f);
        pushVxgi({std::cos(a) * 10.0f, 5.0f, std::sin(a) * 10.0f}, 15.0f, c, 1.4f);
      }
      break;
  }

  // 4. NON-TURN-BASED ULTRA-REALISTIC SIMULTANEOUS COMBAT & 2-BONE IK RIGGING!
  constexpr float BEAT_INTERVAL = 0.36f;
  const float beatFloat = localT / BEAT_INTERVAL;
  const int32_t beatIdx = static_cast<int32_t>(std::floor(beatFloat));
  const float beatU = beatFloat - std::floor(beatFloat); // 0..1 within current simultaneous beat
  const math::Vec3 clashCenter = computeStageClashCenter(stageIdx, localT, stageDur);

  // Subtle authentic Hit-Stop / Micro-SlowMo on heavy simultaneous clashes (zero sluggishness!)
  const bool isHeavyBeat = (!isEpilogue) && ((beatIdx % 3) == 0);
  const float impactEnvelope = std::exp(-std::pow((beatU - 0.50f) * 11.0f, 2.0f));
  const bool isClimaxSlowMo = (!isEpilogue) && (localT > stageDur - 4.0f && localT < stageDur - 2.6f);
  out.effectiveTimeScale = isClimaxSlowMo ? 0.28f : ((isHeavyBeat && impactEnvelope > 0.62f) ? 0.36f : 1.0f);

  // Active combat pair & flanking allies (zero standing idle!)
  const uint32_t bossId = stTiming.bossIdx;
  const uint32_t primaryHeroId = (beatIdx / 4) % stTiming.allyCount; // Seamless live tag-in / flanking handover!
  const int maneuver = isEpilogue ? -1 : ((beatIdx + static_cast<int>(stageIdx) * 3) % 6);
  // Engagement heading rotates smoothly with athletic circling footwork
  const float duelAngle = localT * 0.72f + static_cast<float>(stageIdx) * 1.15f + std::sin(localT * 1.6f) * 0.35f;
  const math::Vec3 duelFwd{std::sin(duelAngle), 0.0f, std::cos(duelAngle)};
  const math::Vec3 duelRight{std::cos(duelAngle), 0.0f, -std::sin(duelAngle)};

  // Determine exact world positions for ALL active fighters (simultaneous engagement!)
  struct FighterFramePose {
    bool active = false;
    math::Vec3 rootPos{0, 0, 0};
    float yaw = 0.0f;
    float crouchDrop = 0.0f;
    float spinePitch = 0.0f;
    float spineYaw = 0.0f;
    float spineRoll = 0.0f;
    math::Vec3 lHandTarget{0, 0, 0};
    math::Vec3 rHandTarget{0, 0, 0};
    math::Vec3 lFootTarget{0, 0, 0};
    math::Vec3 rFootTarget{0, 0, 0};
    math::Vec3 headLookTarget{0, 0, 0};
    float auraStrength = 0.6f;
    bool striking = false;
  };
  std::array<FighterFramePose, EP2_FIGHTER_COUNT> poses{};

  // Compute primary hero & boss positions first so secondary allies target them live!
  const float sepDist = [&]() -> float {
    if (isEpilogue) return 5.5f;
    if (maneuver == 3) return 1.25f + std::sin(beatU * math::PI) * 3.8f; // explosive knockback + spring return!
    if (maneuver == 4) return 1.35f + std::cos(beatU * math::PI) * 0.45f; // aerial intercept clash!
    return 1.15f + (1.0f - std::sin(beatU * math::PI)) * 0.55f; // razor-close realistic melee pocket!
  }();
  const float airLift = (maneuver == 4 && !isEpilogue) ? (std::sin(beatU * math::PI) * 3.4f)
                      : ((maneuver == 3 && !isEpilogue) ? (std::sin(beatU * math::PI) * 1.1f) : 0.0f);

  const math::Vec3 bossBasePos = isEpilogue
    ? math::Vec3{0.0f, -10.0f, 0.0f} // Defeated boss cleared during peaceful dawn finale
    : math::Vec3{clashCenter.x + duelFwd.x * (sepDist * 0.5f), stAssets.floorY + airLift * 0.92f, clashCenter.z + duelFwd.z * (sepDist * 0.5f)};

  const math::Vec3 primaryHeroPos = isEpilogue
    ? math::Vec3{-1.6f, stAssets.floorY, 1.0f}
    : math::Vec3{clashCenter.x - duelFwd.x * (sepDist * 0.5f), stAssets.floorY + airLift, clashCenter.z - duelFwd.z * (sepDist * 0.5f)};

  // Helper to configure athletic IK stance + simultaneous martial strikes/parries/kicks/weaves
  auto configureFighter = [&](uint32_t fi, const math::Vec3& pos, const math::Vec3& opponentPos,
                              int roleMode, float localPhase, float scaleH) {
    auto& fp = poses[fi];
    fp.active = true;
    fp.rootPos = pos;
    const math::Vec3 toOpp = opponentPos - pos;
    fp.yaw = std::atan2(toOpp.x, toOpp.z);
    const math::Vec3 fwd{std::sin(fp.yaw), 0.0f, std::cos(fp.yaw)};
    const math::Vec3 right{std::cos(fp.yaw), 0.0f, -std::sin(fp.yaw)};
    const float hs = scaleH;

    // Athletic stride/pivot grounded feet (shifted with strike cadence so feet plant firmly!)
    const float stepCycle = std::sin(localT * 9.5f + static_cast<float>(fi) * 1.7f);
    const bool inAir = (pos.y > stAssets.floorY + 0.35f);
    const float groundY = inAir ? (pos.y - 0.12f) : stAssets.floorY;

    fp.lFootTarget = pos + right * (-0.24f * hs) + fwd * ((0.22f + stepCycle * 0.14f) * hs);
    fp.rFootTarget = pos + right * ( 0.24f * hs) + fwd * ((-0.26f - stepCycle * 0.14f) * hs);
    fp.lFootTarget.y = groundY + (inAir ? 0.28f : 0.04f);
    fp.rFootTarget.y = groundY + (inAir ? 0.10f : 0.04f);
    fp.crouchDrop = inAir ? 0.08f : 0.11f;
    fp.headLookTarget = opponentPos + math::Vec3{0, 1.48f * hs, 0};

    // Strike impulse curve: crisp 0.18s windup -> snap extension at 0.50 -> recoil recovery
    const float snap = std::pow(std::sin(std::clamp(localPhase, 0.0f, 1.0f) * math::PI), 0.65f);
    const math::Vec3 clashMid = (pos + opponentPos) * 0.5f + math::Vec3{0, 1.28f * hs, 0};
    const math::Vec3 oppChest = opponentPos + math::Vec3{0, 1.26f * hs, 0};
    const math::Vec3 oppHead  = opponentPos + math::Vec3{0, 1.52f * hs, 0};

    // Guard / ready default hand positions
    const math::Vec3 lGuard = pos + math::Vec3{0, 1.26f * hs, 0} + fwd * (0.42f * hs) - right * (0.20f * hs);
    const math::Vec3 rGuard = pos + math::Vec3{0, 1.22f * hs, 0} + fwd * (0.36f * hs) + right * (0.22f * hs);
    fp.lHandTarget = lGuard;
    fp.rHandTarget = rGuard;

    if (roleMode == -1) {
      // Dawn Epilogue heroic standing gaze toward rising sun
      fp.crouchDrop = 0.03f;
      fp.spinePitch = -0.04f;
      fp.lHandTarget = pos + math::Vec3{0, 0.96f * hs, 0} - right * (0.30f * hs) + fwd * (0.12f * hs);
      fp.rHandTarget = pos + math::Vec3{0, 0.96f * hs, 0} + right * (0.30f * hs) + fwd * (0.12f * hs);
      fp.auraStrength = 0.25f;
      return;
    }

    fp.striking = (snap > 0.42f);
    fp.auraStrength = 0.72f + snap * 0.55f;

    switch (roleMode) {
      case 0: // Simultaneous Cross-Clash (Right straight punch / slash meets opponent dead-center!)
        fp.spinePitch = 0.22f * snap;
        fp.spineYaw = -0.68f * snap;
        fp.rHandTarget = math::lerp(rGuard, clashMid + right * (0.05f * hs), snap);
        fp.lHandTarget = lGuard - fwd * (0.14f * snap);
        break;
      case 1: // Active Forearm Parry (Left intercepts) + Inside Rib Counter-Strike (Right drives!)
        fp.spinePitch = 0.18f * snap;
        fp.spineYaw = 0.55f * snap;
        fp.lHandTarget = math::lerp(lGuard, clashMid + math::Vec3{0, 0.14f * hs, 0}, std::min(1.0f, snap * 1.25f));
        fp.rHandTarget = math::lerp(rGuard, oppChest - right * (0.08f * hs), std::max(0.0f, snap * 1.2f - 0.18f));
        break;
      case 2: // Duck/Slip Weave + Rising Uppercut Counter!
        fp.crouchDrop = 0.12f + 0.26f * snap;
        fp.spinePitch = 0.34f * snap;
        fp.spineRoll = 0.26f * snap;
        fp.spineYaw = -0.58f * snap;
        fp.rHandTarget = math::lerp(pos + math::Vec3{0, 0.85f * hs, 0} + right * 0.25f, oppHead, snap);
        fp.lHandTarget = lGuard + math::Vec3{0, -0.15f * snap, 0};
        break;
      case 3: // Spinning High Roundhouse Kick / Driving Wall-Slam Kick!
        fp.spinePitch = -0.22f * snap;
        fp.spineRoll = -0.34f * snap;
        fp.spineYaw = -0.82f * snap;
        fp.rFootTarget = math::lerp(fp.rFootTarget, oppHead + math::Vec3{0, -0.12f * hs, 0}, snap);
        fp.lHandTarget = pos + math::Vec3{0, 1.32f * hs, 0} - right * (0.48f * hs);
        fp.rHandTarget = pos + math::Vec3{0, 1.24f * hs, 0} + right * (0.38f * hs) - fwd * (0.20f * hs);
        break;
      case 4: // Aerial Flying Double-Strike / Diving Slam!
        fp.spinePitch = 0.38f * snap;
        fp.spineYaw = 0.42f * std::sin(localPhase * math::PI * 2.0f);
        fp.lHandTarget = math::lerp(lGuard, oppChest - right * 0.12f, snap);
        fp.rHandTarget = math::lerp(rGuard, oppHead + right * 0.12f, snap);
        fp.rFootTarget.y += 0.36f * snap;
        break;
      default: // Dual-Hand Rapid Barrage Flurry (alternating blazing speed strikes!)
        {
          const float alt = std::sin(localT * 34.0f + static_cast<float>(fi) * 1.4f);
          fp.spinePitch = 0.26f;
          fp.spineYaw = alt * 0.52f;
          fp.lHandTarget = math::lerp(lGuard, oppChest, std::clamp(alt * 0.5f + 0.5f, 0.0f, 1.0f));
          fp.rHandTarget = math::lerp(rGuard, oppChest, std::clamp(-alt * 0.5f + 0.5f, 0.0f, 1.0f));
        }
        break;
    }
  };

  // Place & choreograph ALL active heroes + current battle boss simultaneously!
  if (!isEpilogue) {
    // Boss simultaneously fights back (NEVER passively waiting!)
    const int bossRole = (maneuver == 2) ? 3 : ((maneuver == 3) ? 1 : ((maneuver + 1) % 6));
    configureFighter(bossId, bossBasePos, primaryHeroPos, bossRole, beatU, assets.fighters[bossId].heightScale);

    // Primary hero engaging boss head-on
    configureFighter(primaryHeroId, primaryHeroPos, bossBasePos, maneuver, beatU, assets.fighters[primaryHeroId].heightScale);

    // Every additional active ally flanks on live high-speed orbiting intercept trajectories!
    uint32_t flankIdx = 0;
    for (uint32_t hi = 0; hi < stTiming.allyCount; ++hi) {
      if (hi == primaryHeroId) continue;
      const float flankAng = duelAngle + math::PI * (0.58f + static_cast<float>(flankIdx) * 0.48f) + std::sin(localT * 2.4f + static_cast<float>(hi)) * 0.45f;
      // Alternating dive-ins so allies continuously weave in & strike simultaneously!
      const float diveU = std::fmod(beatFloat * 0.5f + static_cast<float>(flankIdx) * 0.33f, 1.0f);
      const float diveDist = 1.45f + (1.0f - std::sin(diveU * math::PI)) * 2.4f;
      const float leapY = (diveU > 0.2f && diveU < 0.8f && (flankIdx % 2 == 1)) ? std::sin((diveU - 0.2f) / 0.6f * math::PI) * 1.85f : 0.0f;
      const math::Vec3 allyPos{
        bossBasePos.x + std::sin(flankAng) * diveDist,
        stAssets.floorY + leapY,
        bossBasePos.z + std::cos(flankAng) * diveDist
      };
      const int allyRole = (beatIdx + static_cast<int>(hi) * 2) % 6;
      configureFighter(hi, allyPos, bossBasePos, allyRole, diveU, assets.fighters[hi].heightScale);
      ++flankIdx;
    }
  } else {
    // Stage 11 Dawn Epilogue (350..360s): All 5 victorious heroes stand across the reactor terrace watching orbital sunrise!
    const math::Vec3 sunLook{12.0f, 3.0f, 10.0f};
    static constexpr float EPI_X[5] = {0.0f, -1.8f, 1.8f, -3.6f, 3.6f};
    static constexpr float EPI_Z[5] = {0.0f, -0.8f, -0.9f, -1.9f, -2.0f};
    for (uint32_t hi = 0; hi < 5; ++hi) {
      configureFighter(hi, {EPI_X[hi], stAssets.floorY, EPI_Z[hi]}, sunLook, -1, 0.0f, assets.fighters[hi].heightScale);
    }
  }

  // 5. Solve Analytical 2-Bone IK + Cloth Springs + Kinetic Trails + Emit Smooth PBR Draw Calls!
  for (uint32_t fi = 0; fi < EP2_FIGHTER_COUNT; ++fi) {
    const auto& fp = poses[fi];
    auto& rt = fighters_[fi];
    rt.visible = fp.active;
    if (!fp.active) continue;
    ++out.activeCharacters;
    if (fp.striking) ++out.activeStrikeCount;

    const auto& fm = assets.fighters[fi];
    const float hs = fm.heightScale;

    if (stageChanged || !rt.trailInit) {
      rt.vel = {0, 0, 0};
    } else {
      rt.vel = (fp.rootPos - rt.prevPos) * (1.0f / clampedDt);
      if (math::lengthSq(rt.vel) > 3600.0f) rt.vel = {0, 0, 0};
    }
    rt.prevPos = fp.rootPos;
    rt.pos = fp.rootPos;
    rt.yaw = fp.yaw;

    const math::Vec3 fwd{std::sin(fp.yaw), 0.0f, std::cos(fp.yaw)};
    const math::Vec3 right{std::cos(fp.yaw), 0.0f, -std::sin(fp.yaw)};

    const float hipY = (fm.thighLen + fm.shinLen) * 0.96f - fp.crouchDrop;
    const math::Vec3 pelvisPos = fp.rootPos + math::Vec3{0, hipY, 0};

    const math::Mat4 mPelvis = math::translate(pelvisPos) * math::rotateY(fp.yaw)
                             * math::eulerXYZ(fp.spinePitch * 0.30f, fp.spineYaw * 0.30f, fp.spineRoll * 0.45f);
    const math::Mat4 mAbdomen = mPelvis * math::translate(0, 0.07f * hs, 0)
                              * math::eulerXYZ(fp.spinePitch * 0.35f, fp.spineYaw * 0.35f, fp.spineRoll * 0.30f);
    const math::Mat4 mChest = mAbdomen * math::translate(0, 0.16f * hs, 0)
                            * math::eulerXYZ(fp.spinePitch * 0.35f, fp.spineYaw * 0.35f, fp.spineRoll * 0.25f);

    // Head tracks opponent's real world position smoothly
    const math::Vec3 neckWorld = mChest.transformPoint({0, 0.31f * hs, 0});
    const math::Vec3 toHeadLook = fp.headLookTarget - neckWorld;
    const float headTargetYaw = std::atan2(toHeadLook.x, toHeadLook.z);
    const float headRelYaw = std::clamp(std::remainder(headTargetYaw - (fp.yaw + fp.spineYaw), math::PI * 2.0f), -0.75f, 0.75f);
    const math::Mat4 mHead = mChest * math::translate(0, 0.31f * hs, 0) * math::eulerXYZ(-fp.spinePitch * 0.45f, headRelYaw, -fp.spineRoll * 0.35f);

    const math::Vec4 fighterTint{1.0f, 1.0f, 1.0f, 1.0f + fp.auraStrength * 0.32f};
    out.ep2OpaqueDraws.push_back({fm.pelvis,  mPelvis,  fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.abdomen, mAbdomen, fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.chest,   mChest,   fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.head,    mHead,    fighterTint, true});

    // Shoulder Pauldrons
    const math::Mat4 mPauldL = mChest * math::translate(-fm.shoulderHalfW, 0.25f * hs, 0);
    const math::Mat4 mPauldR = mChest * math::translate( fm.shoulderHalfW, 0.25f * hs, 0);
    out.ep2OpaqueDraws.push_back({fm.pauldronL, mPauldL, fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.pauldronR, mPauldR, fighterTint, true});

    // Solve 2-Bone Analytical IK for BOTH Arms (shoulder -> elbow -> wrist)!
    const math::Vec3 shL = mChest.transformPoint({-fm.shoulderHalfW, 0.23f * hs, 0});
    const math::Vec3 shR = mChest.transformPoint({ fm.shoulderHalfW, 0.23f * hs, 0});
    const auto ikArmL = solveTwoBoneIK(shL, fp.lHandTarget, fm.upperArmLen, fm.forearmLen, -right * 0.75f - fwd * 0.55f + math::Vec3{0, -0.35f, 0});
    const auto ikArmR = solveTwoBoneIK(shR, fp.rHandTarget, fm.upperArmLen, fm.forearmLen,  right * 0.75f - fwd * 0.55f + math::Vec3{0, -0.35f, 0});

    const math::Mat4 mUAL = alignBoneDownY(shL, ikArmL.midJoint, fwd);
    const math::Mat4 mFAL = alignBoneDownY(ikArmL.midJoint, ikArmL.endPos, fwd);
    const math::Mat4 mUAR = alignBoneDownY(shR, ikArmR.midJoint, fwd);
    const math::Mat4 mFAR = alignBoneDownY(ikArmR.midJoint, ikArmR.endPos, fwd);
    out.ep2OpaqueDraws.push_back({fm.upperArm, mUAL, fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.forearm,  mFAL, fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.upperArm, mUAR, fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.forearm,  mFAR, fighterTint, true});

    // Weapons attached cleanly to IK wrists (with spinning rotary drills for Giiru!)
    const float wSpin = fm.spinsWeapons ? (t * 32.0f) : 0.0f;
    const math::Mat4 mWristL = mFAL * math::translate(0, -fm.forearmLen, 0) * math::rotateY(wSpin);
    const math::Mat4 mWristR = mFAR * math::translate(0, -fm.forearmLen, 0) * math::rotateY(-wSpin);
    if (fm.weaponL != EP2_INVALID_MESH) {
      out.ep2OpaqueDraws.push_back({fm.weaponL, mWristL, fighterTint, true});
    }
    if (fm.weaponR != EP2_INVALID_MESH) {
      out.ep2OpaqueDraws.push_back({fm.weaponR, mWristR, fighterTint, true});
    }

    // Back Rig (Konikan Chrono-Ring, Leviathan Rail Wings, Omega Memen Halo) + Extra 2 Floating Titan Arms for Omega!
    if (fm.backRig != EP2_INVALID_MESH) {
      const float spinZ = (fi == 4 || fi == 10) ? (t * 2.8f) : 0.0f;
      out.ep2OpaqueDraws.push_back({fm.backRig, mChest * math::translate(0, 0.22f * hs, -0.22f * hs) * math::rotateZ(spinZ), fighterTint, true});
      ++out.activeStands;
    }
    if (fm.hasFourArms && fm.extraUpperArm != EP2_INVALID_MESH) {
      const float alt = std::sin(t * 22.0f);
      const math::Vec3 exShL = mChest.transformPoint({-fm.shoulderHalfW * 1.45f, 0.34f * hs, -0.18f * hs});
      const math::Vec3 exShR = mChest.transformPoint({ fm.shoulderHalfW * 1.45f, 0.34f * hs, -0.18f * hs});
      const math::Vec3 exTgtL = fp.lHandTarget + math::Vec3{0, 0.32f * hs, 0} - right * (0.28f * hs) + fwd * (0.25f * alt);
      const math::Vec3 exTgtR = fp.rHandTarget + math::Vec3{0, 0.32f * hs, 0} + right * (0.28f * hs) - fwd * (0.25f * alt);
      const auto exL = solveTwoBoneIK(exShL, exTgtL, fm.upperArmLen * 1.15f, fm.forearmLen * 1.15f, -right + math::Vec3{0, 0.6f, 0});
      const auto exR = solveTwoBoneIK(exShR, exTgtR, fm.upperArmLen * 1.15f, fm.forearmLen * 1.15f,  right + math::Vec3{0, 0.6f, 0});
      out.ep2OpaqueDraws.push_back({fm.extraUpperArm, alignBoneDownY(exShL, exL.midJoint, fwd), fighterTint, true});
      out.ep2OpaqueDraws.push_back({fm.extraForearm,  alignBoneDownY(exL.midJoint, exL.endPos, fwd), fighterTint, true});
      out.ep2OpaqueDraws.push_back({fm.extraUpperArm, alignBoneDownY(exShR, exR.midJoint, fwd), fighterTint, true});
      out.ep2OpaqueDraws.push_back({fm.extraForearm,  alignBoneDownY(exR.midJoint, exR.endPos, fwd), fighterTint, true});
    }

    // Solve 2-Bone Analytical IK for BOTH Legs (hip -> knee -> grounded foot/high kick)!
    const math::Vec3 hipL = mPelvis.transformPoint({-fm.hipHalfW, -0.02f * hs, 0});
    const math::Vec3 hipR = mPelvis.transformPoint({ fm.hipHalfW, -0.02f * hs, 0});
    const auto ikLegL = solveTwoBoneIK(hipL, fp.lFootTarget, fm.thighLen, fm.shinLen, fwd * 0.90f - right * 0.25f);
    const auto ikLegR = solveTwoBoneIK(hipR, fp.rFootTarget, fm.thighLen, fm.shinLen, fwd * 0.90f + right * 0.25f);
    out.ep2OpaqueDraws.push_back({fm.thigh, alignBoneDownY(hipL, ikLegL.midJoint, fwd), fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.shin,  alignBoneDownY(ikLegL.midJoint, ikLegL.endPos, fwd), fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.thigh, alignBoneDownY(hipR, ikLegR.midJoint, fwd), fighterTint, true});
    out.ep2OpaqueDraws.push_back({fm.shin,  alignBoneDownY(ikLegR.midJoint, ikLegR.endPos, fwd), fighterTint, true});

    // Physically-Simulated 3-Segment Flowing Coat-Tails / Battle Sash (graceful gravity-weighted drape!)
    const float spd = std::min(16.0f, math::length(rt.vel));
    math::Mat4 clothParent = mPelvis * math::translate(0, -0.04f * hs, -0.11f * hs);
    for (int s = 0; s < 3; ++s) {
      auto& sp = rt.cloth[s];
      const float windBoost = stTiming.rainIntensity * 0.08f + fp.auraStrength * 0.06f;
      // Each segment's rotX is RELATIVE to parent: root tilts backward 8-22 deg, child segments add subtle wave!
      const float wave = std::sin(t * 7.2f - static_cast<float>(s) * 1.15f + static_cast<float>(fi)) * (0.055f + spd * 0.004f);
      const float tgtX = (s == 0)
        ? (0.14f + spd * 0.011f + windBoost + wave)
        : (0.045f + spd * 0.005f + wave);
      const float tgtZ = std::cos(t * 5.8f - static_cast<float>(s) * 1.2f) * (0.045f + windBoost * 0.25f);
      sp.velX += (tgtX - sp.rotX) * 55.0f * clampedDt;
      sp.velZ += (tgtZ - sp.rotZ) * 55.0f * clampedDt;
      sp.velX *= std::max(0.0f, 1.0f - 10.0f * clampedDt);
      sp.velZ *= std::max(0.0f, 1.0f - 10.0f * clampedDt);
      const float minX = (s == 0) ? 0.06f : -0.12f;
      const float maxX = (s == 0) ? 0.36f :  0.18f;
      sp.rotX = std::clamp(sp.rotX + sp.velX * clampedDt, minX, maxX);
      sp.rotZ = std::clamp(sp.rotZ + sp.velZ * clampedDt, -0.22f, 0.22f);
      clothParent = clothParent * math::translate(0, s == 0 ? 0.0f : -0.24f * hs, 0) * math::eulerXYZ(sp.rotX, 0.0f, sp.rotZ);
      out.ep2OpaqueDraws.push_back({fm.clothSegs[s], clothParent, fighterTint, true});
    }

    // Dynamic Kinetic Weapon / Fist Ribbon Trails (8-point history ring!)
    const math::Vec3 tipR = mWristR.transformPoint({0, fm.weaponR != EP2_INVALID_MESH ? -0.65f * hs : -0.08f, 0});
    const math::Vec3 tipL = mWristL.transformPoint({0, fm.weaponL != EP2_INVALID_MESH ? -0.65f * hs : -0.08f, 0});
    if (!rt.trailInit || stageChanged) {
      rt.rightTrail.fill(tipR);
      rt.leftTrail.fill(tipL);
      rt.trailInit = true;
    } else {
      for (int k = 7; k > 0; --k) {
        rt.rightTrail[k] = rt.rightTrail[k - 1];
        rt.leftTrail[k]  = rt.leftTrail[k - 1];
      }
      rt.rightTrail[0] = tipR;
      rt.leftTrail[0]  = tipL;
      if (!isEpilogue) {
        for (int k = 0; k < 6; ++k) {
          const float lr = math::length(rt.rightTrail[k] - rt.rightTrail[k + 1]);
          if (lr > 0.03f && lr < 3.6f) {
            const float a = (1.0f - static_cast<float>(k) / 6.0f) * 0.72f;
            out.vfxDraws.push_back({story::VfxGeomKind::Box, math::alignYAxis(rt.rightTrail[k + 1], rt.rightTrail[k], 0.055f, 0.055f), {fm.glowColor * 2.1f, a}});
          }
          const float ll = math::length(rt.leftTrail[k] - rt.leftTrail[k + 1]);
          if (ll > 0.03f && ll < 3.6f) {
            const float a = (1.0f - static_cast<float>(k) / 6.0f) * 0.65f;
            out.vfxDraws.push_back({story::VfxGeomKind::Box, math::alignYAxis(rt.leftTrail[k + 1], rt.leftTrail[k], 0.048f, 0.048f), {fm.accentColor * 1.9f, a}});
          }
        }
      }
    }

    // Inject fighter energy core into 3D VXGI + Dynamic Battle Point Light!
    pushVxgi(pelvisPos + math::Vec3{0, 0.6f, 0}, 9.5f, fm.glowColor, 1.35f + fp.auraStrength * 0.9f);
    if (fi == bossId || fi == primaryHeroId) {
      pushLight(pelvisPos + math::Vec3{0, 0.8f, 0}, 16.0f, fm.glowColor, 3.6f + fp.auraStrength * 2.0f);
    }
  }

  // 6. Real-Time Simultaneous Impact VFX: Radial Clash Sparks, Sleek Shockwaves & God-Rays!
  float screenShockStr = 0.0f;
  float screenShockPhase = 0.0f;
  float impactFlash = 0.0f;
  float speedlines = 0.0f;
  float radialBlur = 0.0f;

  if (!isEpilogue) {
    const math::Vec3 clashMid = (primaryHeroPos + bossBasePos) * 0.5f + math::Vec3{0, 1.35f, 0};
    const math::Vec3 heroCol = assets.fighters[primaryHeroId].glowColor;
    const math::Vec3 bossCol = assets.fighters[bossId].glowColor;

    // Live clash shockwave ring & directional white-hot spark burst on every beat impact!
    if (impactEnvelope > 0.16f) {
      const float ringR = 0.28f + (1.0f - impactEnvelope) * (isHeavyBeat ? 1.55f : 1.05f);
      const math::Mat4 ringM = math::translate(clashMid) * math::rotateY(duelAngle) * math::rotateX(math::PI * 0.5f) * math::scale(ringR);
      out.vfxDraws.push_back({story::VfxGeomKind::Ring, ringM, {(heroCol + bossCol) * 1.15f, impactEnvelope * 0.20f}});
      // Ground pressure ring radiating beneath fighters
      const math::Mat4 gndRing = math::translate(clashMid.x, stAssets.floorY + 0.10f, clashMid.z) * math::scale(ringR * 1.30f, 1.0f, ringR * 1.30f);
      out.vfxDraws.push_back({story::VfxGeomKind::Ring, gndRing, {heroCol * 1.65f, impactEnvelope * 0.22f}});

      // Crisp 10-ray radial impact sparks flying outward from exact clash point!
      for (int sp = 0; sp < 10; ++sp) {
        const float sa = static_cast<float>(sp) * 0.6283f + static_cast<float>(beatIdx) * 1.1f;
        const float elev = std::sin(static_cast<float>(sp * 3 + beatIdx)) * 0.65f;
        const math::Vec3 sDir = math::normalize({std::cos(sa), elev, std::sin(sa)});
        const float d0 = 0.12f + (1.0f - impactEnvelope) * 1.4f;
        const float d1 = d0 + (isHeavyBeat ? 1.25f : 0.72f) * impactEnvelope;
        out.vfxDraws.push_back({
          story::VfxGeomKind::Box,
          math::alignYAxis(clashMid + sDir * d0, clashMid + sDir * d1, 0.026f, 0.026f),
          {(sp % 2 == 0 ? math::Vec3{2.6f, 2.3f, 1.8f} : (heroCol * 2.4f)), impactEnvelope * 0.90f}
        });
      }

      pushLight(clashMid, 22.0f, (heroCol + bossCol) * 0.8f + math::Vec3{0.5f, 0.45f, 0.4f}, impactEnvelope * (isHeavyBeat ? 9.5f : 5.5f));
      pushVxgi(clashMid, 16.0f, (heroCol + bossCol) * 0.7f, impactEnvelope * 2.8f);

      if (isHeavyBeat) {
        screenShockStr = impactEnvelope * 0.48f;
        screenShockPhase = std::clamp((beatU - 0.35f) * 1.8f, 0.0f, 0.95f);
        impactFlash = impactEnvelope * 0.08f;
        radialBlur = impactEnvelope * 0.25f;
        speedlines = impactEnvelope * 0.18f;
        if (frameBursts.size() < 8 && impactEnvelope > 0.72f) {
          frameBursts.push_back({clashMid, 1.1f, {0.0f, 0.6f, 0.0f}, 1.8f, {1.0f, 0.78f, 0.38f}, 2.4f});
        }
      }
    }
  }

  // Volumetric God-Ray Shafts in atmospheric daylight/shrine/dam/orbital/dawn stages
  if (atm.godRayIntensity > 0.28f) {
    static constexpr float RAYS[4][3] = {{-9.0f, 13.5f, -9.0f}, {0.0f, 14.5f, -12.0f}, {9.0f, 13.5f, -8.0f}, {3.0f, 14.0f, 4.0f}};
    const float rayA = std::min(0.18f, atm.godRayIntensity * 0.14f);
    for (int i = 0; i < 4; ++i) {
      const math::Mat4 rm = math::translate(RAYS[i][0], RAYS[i][1], RAYS[i][2]) * math::eulerXYZ(0.14f, static_cast<float>(i) * 0.35f, -0.24f) * math::scale(8.5f, 28.0f, 1.0f);
      out.vfxDraws.push_back({story::VfxGeomKind::GodRayXY, rm, {atm.sunColor * 1.15f, rayA}});
    }
  }

  // 7. STRICT ZERO-SHAKE GIMBAL CINEMA CAMERA DIRECTOR (6 Smooth Curated Shots per Stage = 72 Total Shots!)
  // ZERO positional shake, ZERO rotational shake, ZERO FOV punch — smooth C2 optical steadicam only!
  float dofFocus = 11.0f;
  float dofBokeh = 0.24f;
  uint32_t shotId = stageIdx * 8u;

  if (camMode_ == story::CameraMode::Free) {
    camPos_ = {
      freeTarget_.x + std::sin(freeYaw_) * std::cos(freePitch_) * freeDist_,
      std::max(stAssets.floorY + 0.6f, freeTarget_.y + std::sin(freePitch_) * freeDist_),
      freeTarget_.z + std::cos(freeYaw_) * std::cos(freePitch_) * freeDist_
    };
    camLook_ = freeTarget_;
    camFov_ = 46.0f;
    dofFocus = freeDist_;
    dofBokeh = 0.0f;
  } else if (camMode_ == story::CameraMode::StandCam && fighterTargetIdx_ >= 0 && fighterTargetIdx_ < static_cast<int32_t>(EP2_FIGHTER_COUNT) && fighters_[fighterTargetIdx_].visible) {
    const auto& frt = fighters_[fighterTargetIdx_];
    const float yaw = frt.yaw + targetYawOffset_;
    const math::Vec3 fwd{std::sin(yaw), 0.0f, std::cos(yaw)};
    const math::Vec3 right{std::cos(yaw), 0.0f, -std::sin(yaw)};
    const math::Vec3 desiredPos{
      frt.pos.x - fwd.x * 4.6f + right.x * 1.85f,
      std::max(stAssets.floorY + 1.1f, frt.pos.y + 2.15f + targetPitchOffset_ * 2.0f),
      frt.pos.z - fwd.z * 4.6f + right.z * 1.85f
    };
    const math::Vec3 desiredLook{
      frt.pos.x + fwd.x * 3.8f,
      frt.pos.y + 1.35f - targetPitchOffset_ * 1.1f,
      frt.pos.z + fwd.z * 3.8f
    };
    const float alpha = (snapCamera || stageChanged) ? 1.0f : std::min(1.0f, 1.0f - std::exp(-7.5f * clampedDt));
    camPos_ = math::lerp(camPos_, desiredPos, alpha);
    camLook_ = math::lerp(camLook_, desiredLook, alpha);
    camFov_ = 48.0f;
    dofFocus = math::length(camPos_ - frt.pos);
    dofBokeh = 0.30f;
  } else {
    // 6 Smooth Non-Shake Gimbal Camera Angles per Stage (clean 5-second blocks)
    const uint32_t shotSlot = isEpilogue ? 6u : std::min(5u, static_cast<uint32_t>(localT / 5.0f));
    shotId = stageIdx * 8u + shotSlot;
    const float shotStart = isEpilogue ? 22.0f : static_cast<float>(shotSlot) * 5.0f;
    const float shotSpan = isEpilogue ? 10.0f : 5.0f;
    const float su = std::clamp((localT - shotStart) / shotSpan, 0.0f, 1.0f);
    // Smoothstep C1/C2 easing — strictly smooth gimbal rail, ZERO jitter!
    const float easeU = su * su * (3.0f - 2.0f * su);

    // Strictly smooth C2 gimbal focus point: follows the smooth clashCenter path WITHOUT fast vertical beat bobbing!
    const math::Vec3 focusPt = isEpilogue
      ? math::Vec3{0.0f, 1.65f, -0.6f}
      : math::Vec3{clashCenter.x, stAssets.floorY + 1.72f, clashCenter.z};

    // Keep camera comfortably below indoor roofs (Stage 1 Subway ceiling = 9.0m, Stage 2 Office = 8.8m)
    const float maxCamY = (stageIdx == 1 || stageIdx == 2) ? 6.2f : 11.5f;
    const float stageAngOffset = static_cast<float>(stageIdx) * 0.78f;

    float orbitAng = 0.0f, dist = 10.0f, height = 3.2f, fov = 46.0f;
    switch (shotSlot) {
      case 0: // Sweeping Establishing Gimbal Crane (shows iconic architecture + opening clash!)
        orbitAng = stageAngOffset - 0.55f + easeU * 0.72f;
        dist = 13.8f - easeU * 3.2f;
        height = std::min(maxCamY, 5.4f - easeU * 2.0f);
        fov = 48.0f;
        break;
      case 1: // Low-Angle Heroic Dolly Tracking Simultaneous Close-Quarters Strikes
        orbitAng = stageAngOffset + 0.85f + easeU * 0.55f;
        dist = 6.8f + easeU * 1.0f;
        height = 1.65f + easeU * 0.55f;
        fov = 44.0f;
        break;
      case 2: // Wide Architectural Destruction Framing (captures full pillar/glass/container cascade!)
        orbitAng = stageAngOffset + 2.15f + easeU * 0.65f;
        dist = 12.6f - easeU * 1.4f;
        height = std::min(maxCamY, 4.6f + easeU * 0.8f);
        fov = 50.0f;
        break;
      case 3: // Smooth Side-Profile Martial Steadicam Track (highlights 2-bone IK weaves & kicks!)
        orbitAng = stageAngOffset + 3.45f + easeU * 0.48f;
        dist = 7.4f;
        height = 2.05f + easeU * 0.40f;
        fov = 43.0f;
        break;
      case 4: // Elevated Dynamic Orbital Tracking Multi-Ally Flanking & Collapse
        orbitAng = stageAngOffset + 4.45f + easeU * 0.80f;
        dist = 10.8f - easeU * 1.6f;
        height = std::min(maxCamY, 5.2f - easeU * 1.1f);
        fov = 47.0f;
        break;
      case 5: // Dramatic Climactic Finale Tracking Shot into Stage Cut
        orbitAng = stageAngOffset + 5.55f + easeU * 0.60f;
        dist = 8.4f - easeU * 1.4f;
        height = 2.25f + easeU * 0.75f;
        fov = 45.0f;
        break;
      default: // Dawn Epilogue Slow Heroic Pull-Back Panorama
        orbitAng = 0.25f + easeU * 0.55f;
        dist = 7.2f + easeU * 5.8f;
        height = 1.85f + easeU * 2.8f;
        fov = 46.0f;
        break;
    }

    auto softLimit = [](float val, float lim) -> float {
      return lim * std::tanh(val / lim);
    };

    const float stageHeightBoost = (stageIdx == 8) ? 2.6f : ((stageIdx == 3) ? 1.15f : 0.0f);
    math::Vec3 targetPos{
      focusPt.x + std::sin(orbitAng) * dist,
      std::clamp(focusPt.y + height + stageHeightBoost - 1.3f, stAssets.floorY + 1.15f, maxCamY),
      focusPt.z + std::cos(orbitAng) * dist
    };
    // C-infinity smooth containment inside enclosed rooms & wide open combat avenues (zero lens occlusion!)
    if (stageIdx == 1) targetPos.x = softLimit(targetPos.x, 12.8f);
    if (stageIdx == 2) {
      targetPos.x = softLimit(targetPos.x, 13.8f);
      targetPos.z = softLimit(targetPos.z, 13.8f);
    }
    if (stageIdx == 3) targetPos.x = softLimit(targetPos.x, 6.2f);
    if (stageIdx == 8) targetPos.x = softLimit(targetPos.x, 7.2f);

    // Pure analytical smooth gimbal coordinates (ZERO shake, ZERO noise!)
    camPos_ = targetPos;
    camLook_ = focusPt;
    camFov_ = fov;
    dofFocus = math::length(camPos_ - camLook_);
    dofBokeh = (shotSlot == 1 || shotSlot == 3) ? 0.30f : 0.16f;
  }

  out.cameraPosOut = camPos_;
  out.cameraLookOut = camLook_;
  out.cameraShotId = shotId;
  out.cameraShakeAmplitude = EP2_CAMERA_SHAKE_AMPLITUDE; // Strictly 0.0f

  // Submit all structural & fractured rigid-body blocks with a Camera-Sightline Foreground Guard
  // so no massive tumbling slab or shipping container can ever clip or block the camera lens!
  {
    const math::Vec3 camToLook = camLook_ - camPos_;
    const float rayLen = std::max(0.5f, math::length(camToLook));
    const math::Vec3 rayDir = camToLook * (1.0f / rayLen);
    for (size_t i = 0; i < blocks_.size(); ++i) {
      const auto& bp = stAssets.destructibles[i];
      const auto& rt = blocks_[i];
      const float blockRad = math::length(bp.halfExtents);
      const math::Vec3 toBlock = rt.pos - camPos_;
      const float distCam = math::length(toBlock);
      const float proj = math::dot(toBlock, rayDir);
      const float projU = proj / rayLen;
      const math::Vec3 closestPt = camPos_ + rayDir * std::clamp(proj, 0.0f, rayLen);
      const float distRay = math::length(rt.pos - closestPt);
      if (distCam < blockRad + 1.85f || (projU > -0.10f && projU < 0.74f && distRay < blockRad * 0.92f + 0.45f)) {
        continue; // Keep foreground lens sightline completely unobstructed!
      }
      const uint32_t mid = (rt.useShardMesh && bp.shardMeshId != EP2_INVALID_MESH) ? bp.shardMeshId : bp.meshId;
      const math::Mat4 m = math::translate(rt.pos) * rt.rot;
      const float flash = rt.heatFlash;
      const math::Vec4 tint{
        1.0f + flash * 0.55f,
        1.0f + flash * 0.25f,
        1.0f + flash * 0.08f,
        bp.isTranslucent ? 0.58f : (1.0f + flash * 0.45f)
      };
      if (bp.isTranslucent) {
        out.ep2TransDraws.push_back({mid, m, tint, false});
      } else {
        out.ep2OpaqueDraws.push_back({mid, m, tint, true});
      }
    }
  }

  // Clean 0.18-second cinematic cut fade at stage boundaries (Q9:A)
  float cutFade = 0.0f;
  if (localT < 0.16f && stageIdx > 0) {
    cutFade = 1.0f - (localT / 0.16f);
  } else if (stageDur - localT < 0.16f && stageIdx + 1u < EP2_STAGE_COUNT) {
    cutFade = 1.0f - ((stageDur - localT) / 0.16f);
  }

  // 8. Pack FrameUBO, VxgiUBO & Targeted 8-Burst GPU Compute Debris UBO
  const math::Mat4 view = math::lookAt(camPos_, camLook_, {0.0f, 1.0f, 0.0f});
  const math::Mat4 proj = math::perspectiveVulkan(camFov_, aspect, NEAR_PLANE, FAR_PLANE);
  const math::Mat4 vp = proj * view;

  const math::Vec3 shadowCenter{clashCenter.x * 0.45f, stAssets.floorY + 2.0f, clashCenter.z * 0.45f};
  const math::Vec3 sunEye = shadowCenter + atm.sunDir * 42.0f;
  const math::Mat4 lightView = math::lookAt(sunEye, shadowCenter, {0.0f, 1.0f, 0.0f});
  const math::Mat4 lightProj = math::orthoVulkan(-26.0f, 26.0f, -26.0f, 26.0f, 4.0f, 96.0f);

  out.frameUbo.viewProj = vp;
  out.frameUbo.invViewProj = math::invertMat4(vp);
  out.frameUbo.lightViewProj = lightProj * lightView;
  out.frameUbo.cameraPos = {camPos_, t};
  out.frameUbo.sunDirIntensity = {atm.sunDir, atm.sunIntensity};
  out.frameUbo.sunColorPhase = {atm.sunColor, static_cast<float>(stageIdx)};
  out.frameUbo.skyTopColor = {atm.skyTop, atm.godRayIntensity};
  out.frameUbo.skyHorizonColor = {atm.skyHorizon, static_cast<float>(fracturedCount) / std::max(1.0f, static_cast<float>(blocks_.size()))};
  out.frameUbo.fogColorDensity = {atm.fogColor, atm.fogDensity};
  out.frameUbo.ambientColorInt = {atm.ambientColor, atm.ambientIntensity};
  out.frameUbo.rimColorInt = {atm.rimColor, atm.rimIntensity};
  out.frameUbo.gradeParams0 = {0.0f, 1.12f, radialBlur, isHeavyBeat ? impactEnvelope * 0.18f : 0.0f};
  out.frameUbo.gradeParams1 = {speedlines, impactFlash, atm.skyRift, atm.lightningFlash};
  out.frameUbo.dofParams = {dofFocus, dofBokeh, NEAR_PLANE, FAR_PLANE};
  out.frameUbo.screenParams = {static_cast<float>(renderW), static_cast<float>(renderH), 0.0f, 1.14f};
  out.frameUbo.shockParams = {0.5f, 0.5f, screenShockStr, screenShockPhase};
  out.frameUbo.ep2EnvParams = {stTiming.wetness, stTiming.skyMode, stTiming.rainIntensity, cutFade};

  // 3D VXGI Radiance Volume centered over stage
  out.vxgiUbo.gridMinSize = {-28.0f, -2.0f, -28.0f, static_cast<float>(vxgiCount)};
  out.vxgiUbo.gridExtent = {56.0f, 24.0f, 56.0f, out.frameUbo.skyHorizonColor.w};
  out.vxgiUbo.skyTopBounce = {atm.skyHorizon * 0.55f + atm.ambientColor * 0.50f, t};
  out.vxgiUbo.fissureGlow = {(stageIdx == 4 || stageIdx == 7 || stageIdx == 11) ? math::hexToLinear(0xff521cu) : math::Vec3{0, 0, 0},
                             (stageIdx == 4 || stageIdx == 7 || (stageIdx == 11 && !isEpilogue)) ? 0.65f : 0.0f};
  out.vxgiEmitterCount = vxgiCount;

  // Pack up to 8 real world-space fracture/clash bursts for ep2_debris_sim.comp!
  const uint32_t bCount = static_cast<uint32_t>(std::min<size_t>(8, frameBursts.size()));
  const float simDt = (dt <= 0.0f) ? 0.0f : clampedDt;
  out.ep2DebrisUbo.simParams = {simDt, t, static_cast<float>(stageIdx), (needsDebrisReset_ || stageChanged) ? 1.0f : 0.0f};
  out.ep2DebrisUbo.weatherParams = {stTiming.rainIntensity, stTiming.emberIntensity, std::clamp(activeDebrisRatio, 0.35f, 1.0f), static_cast<float>(bCount)};
  out.ep2DebrisUbo.stageFloorColor = {atm.debrisBaseCol, stAssets.floorY};
  for (uint32_t i = 0; i < 8; ++i) {
    if (i < bCount) {
      out.ep2DebrisUbo.burstPosRad[i]  = {frameBursts[i].pos, frameBursts[i].radius};
      out.ep2DebrisUbo.burstVelStr[i]  = {frameBursts[i].vel, frameBursts[i].strength};
      out.ep2DebrisUbo.burstColGlow[i] = {frameBursts[i].color, frameBursts[i].glow};
    } else {
      out.ep2DebrisUbo.burstPosRad[i]  = {0, -50, 0, 1.0f};
      out.ep2DebrisUbo.burstVelStr[i]  = {0, 0, 0, 0.0f};
      out.ep2DebrisUbo.burstColGlow[i] = {0, 0, 0, 0.0f};
    }
  }
  needsDebrisReset_ = false;
}

} // namespace ie10::ep2
