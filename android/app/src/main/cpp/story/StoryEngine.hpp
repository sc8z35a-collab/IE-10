#pragma once
#include "../core/Math3D.hpp"
#include "../voxel/VoxelSceneBuilder.hpp"
#include "StoryDataGenerated.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace ie10::story {

enum class CameraMode : uint8_t {
  Cinematic = 0,
  StandCam = 1,
  Free = 2,
};

struct alignas(16) FrameUBO {
  math::Mat4 viewProj;
  math::Mat4 invViewProj;
  math::Mat4 lightViewProj;
  math::Vec4 cameraPos;       // xyz, w = time
  math::Vec4 sunDirIntensity; // xyz, w = intensity
  math::Vec4 sunColorPhase;   // rgb, w = phase
  math::Vec4 skyTopColor;     // rgb, w = godRayIntensity
  math::Vec4 skyHorizonColor; // rgb, w = destructionLevel
  math::Vec4 fogColorDensity; // rgb, w = fogDensity
  math::Vec4 ambientColorInt; // rgb, w = ambientIntensity
  math::Vec4 rimColorInt;     // rgb, w = rimIntensity
  math::Vec4 gradeParams0;    // hueShift, saturation, radialBlur, chromatic
  math::Vec4 gradeParams1;    // speedlines, flash, skyRiftIntensity, lightningFlash
  math::Vec4 dofParams;       // dofFocus, dofBokeh, nearPlane, farPlane
  math::Vec4 screenParams;    // renderW, renderH, preRotateMode, exposure
  math::Vec4 shockParams;     // shockX, shockY, shockStrength, shockPhase
  math::Vec4 ep2EnvParams;    // x=wetness, y=skyMode (0=Ep1, 1..6=Ep2 biomes), z=rainIntensity, w=cutFade
  math::Vec4 pointLightsPos[16];
  math::Vec4 pointLightsCol[16];
};

struct alignas(16) VxgiUBO {
  math::Vec4 gridMinSize;          // (-28, 0, -28, emitterCount)
  math::Vec4 gridExtent;           // (56, 24, 56, destructionLevel)
  math::Vec4 skyTopBounce;         // (rgb, time)
  math::Vec4 fissureGlow;          // (rgb, fissureIntensity)
  math::Vec4 emitterPosRadius[24]; // (xyz, radius)
  math::Vec4 emitterColInt[24];    // (rgb, intensity)
};

struct alignas(16) DebrisPushParams {
  math::Vec4 timeParams;  // dt, time, destructionLevel, skyRiftIntensity
  math::Vec4 burstPosStr; // xyz, strength
  math::Vec4 burstColor;  // rgb, resetFlag
  uint32_t particleCount;
  float dawnSettle;
  float activeRatio;
  float pad0;
};

struct alignas(16) Ep2DebrisUBO {
  math::Vec4 simParams;       // x=dt, y=time, z=stageIndex, w=resetFlag
  math::Vec4 weatherParams;   // x=rainIntensity, y=emberIntensity, z=activeRatio, w=burstCount
  math::Vec4 stageFloorColor; // rgb=ambientDebrisColor, w=floorY
  math::Vec4 burstPosRad[8];  // xyz=world break/clash pos, w=radius
  math::Vec4 burstVelStr[8];  // xyz=impulse dir, w=strength
  math::Vec4 burstColGlow[8]; // rgb=material color, w=emissive glow
};

enum class Ep2FoleyKind : uint8_t {
  None = 0,
  StrikeHit = 1,
  HeavySlam = 2,
  MetalParry = 3,
  GlassShatter = 4,
  ConcreteCollapse = 5,
  WoodSplinter = 6,
  CrystalBreak = 7,
  ShockwaveBoom = 8,
  DashWhoosh = 9,
  StageCut = 10,
};

struct Ep2AudioEvent {
  uint32_t eventId = 0;
  Ep2FoleyKind kind = Ep2FoleyKind::None;
  float intensity = 1.0f;
  float pan = 0.0f;
};

struct MeshDrawItem {
  uint32_t meshId = voxel::INVALID_MESH;
  math::Mat4 model;
  math::Vec4 tintEmissive{1.0f, 1.0f, 1.0f, 1.0f};
  bool castsShadow = true;
};

enum class VfxGeomKind : uint8_t {
  Box = 0,
  AuraSealXZ = 1,
  GodRayXY = 2,
  Ring = 3,
  Cone = 4,
};

struct VfxDrawItem {
  VfxGeomKind geom = VfxGeomKind::Box;
  math::Mat4 model;
  math::Vec4 colorAlpha{1.0f, 1.0f, 1.0f, 1.0f};
};

struct FrameSceneOutput {
  FrameUBO frameUbo{};
  VxgiUBO vxgiUbo{};
  DebrisPushParams debrisPush{};
  Ep2DebrisUBO ep2DebrisUbo{};
  std::vector<MeshDrawItem> opaqueDraws;
  std::vector<MeshDrawItem> translucentDraws;
  std::vector<MeshDrawItem> ep2OpaqueDraws;
  std::vector<MeshDrawItem> ep2TransDraws;
  std::vector<VfxDrawItem> vfxDraws;
  std::vector<Ep2AudioEvent> ep2AudioEvents;
  uint32_t episodeIndex = 1; // 1 = Episode 1 (Voxel), 2 = Episode 2 (High-Poly PBR)
  uint32_t activeStageIndex = 0;
  uint32_t activeBattleIndex = 0;
  uint32_t fracturedBlockCount = 0;
  uint32_t totalStageBlocks = 0;
  uint32_t activeStrikeCount = 0;
  float cameraShakeAmplitude = 0.0f; // STRICTLY 0.0f for Episode 2 (verified by QA invariant)
  math::Vec3 cameraPosOut{0, 0, 0};
  math::Vec3 cameraLookOut{0, 0, 0};
  uint32_t cameraShotId = 0;
  float storyTime = 0.0f;
  float effectiveTimeScale = 1.0f;
  uint32_t activeCharacters = 0;
  uint32_t activeStands = 0;
  uint32_t vxgiEmitterCount = 0;
};

struct EvaluatedCharState {
  float x = 0, y = 0, z = 0, rotY = 0;
  bool visible = false;
  CharPose action = CharPose::Idle;
  StandPose standAction = StandPose::Hidden;
  float standDeploy = 0;
  float auraIntensity = 0;
  float awakened = 0;
  float afterimage = 0;
  float segProgress = 0;
};

struct SpringState {
  float rotX = 0.16f, rotZ = 0.0f;
  float velX = 0.0f, velZ = 0.0f;
};

struct CharRuntime {
  math::Vec3 prevPos{0, 0, 0};
  math::Vec3 vel{0, 0, 0};
  math::Vec3 standWorldPos{0, 0, 0};
  bool standVisible = false;
  bool charVisible = false;
  float lastRotY = 0.0f;
  std::array<SpringState, 4> springs{};
  // Ring buffer for 3D kinetic smear hand trail
  std::array<math::Vec3, 8> rightHandTrail{};
  std::array<math::Vec3, 8> leftHandTrail{};
  bool trailInit = false;
};

class StoryEngine {
public:
  StoryEngine();

  void setCameraMode(CameraMode mode, int32_t standCharIndex = -1);
  CameraMode getCameraMode() const { return camMode_; }
  int32_t getStandCamTarget() const { return standTargetIdx_; }

  void onTouchDrag(float dxNorm, float dyNorm);
  void onTouchPinch(float scaleFactor);
  void resetSimulationState();

  void evaluateFrame(
    const voxel::VoxelAssetLibrary& assets,
    float t,
    float dt,
    float aspect,
    uint32_t renderW,
    uint32_t renderH,
    float activeDebrisRatio,
    bool snapCamera,
    FrameSceneOutput& out
  );

  static EvaluatedCharState evaluateCharacterTrack(uint32_t charIdx, float t);

private:
  CameraMode camMode_ = CameraMode::Cinematic;
  int32_t standTargetIdx_ = -1;
  float standYawOffset_ = 0.0f;
  float standPitchOffset_ = 0.14f;

  // Free orbit camera parameters
  float freeYaw_ = 0.35f;
  float freePitch_ = 0.28f;
  float freeDist_ = 16.5f;
  math::Vec3 freeTarget_{0.0f, 1.8f, 0.0f};

  math::Vec3 camPos_{0.0f, 4.5f, 16.0f};
  math::Vec3 camLook_{0.0f, 1.8f, 0.0f};
  float camFov_ = 48.0f;
  float lastTime_ = -1.0f;
  bool needsDebrisReset_ = true;

  std::array<CharRuntime, CHARACTER_COUNT> charState_{};
};

} // namespace ie10::story
