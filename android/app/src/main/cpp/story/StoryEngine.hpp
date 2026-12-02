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
  math::Vec4 pointLightsPos[8];
  math::Vec4 pointLightsCol[8];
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
  std::vector<MeshDrawItem> opaqueDraws;
  std::vector<MeshDrawItem> translucentDraws;
  std::vector<VfxDrawItem> vfxDraws;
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
