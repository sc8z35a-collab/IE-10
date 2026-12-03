#pragma once
#include "../story/StoryEngine.hpp"
#include "PbrMeshBuilder.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace ie10::ep2 {

inline constexpr float EP2_DURATION = 360.0f;
inline constexpr float EP2_CAMERA_SHAKE_AMPLITUDE = 0.0f; // Hard invariant: ZERO camera shake

struct Ep2StageTiming {
  uint32_t stageIndex;
  uint32_t battleIndex; // 0..5 (6 continuous battles across 12 stages)
  float startSec;
  float endSec;
  float wetness;        // 0..1 wet clearcoat reflection on floors/roads
  float skyMode;        // 1=NeonNightRain, 2=SubwayEnclosed, 3=SkyscraperNight, 4=StormOcean, 5=FoundryInferno, 6=DamMist, 7=MistyShrine, 8=MagmaCavern, 9=StormPort, 10=RooftopStorm, 11=Stratosphere, 12=CoreDawn
  float rainIntensity;  // 0..1 driving rain/mist particles
  float emberIntensity; // 0..1 sparks/embers/crystal motes
  uint32_t bossIdx;     // 5..10
  uint32_t allyCount;   // 2..5 active heroes (0..allyCount-1)
};

const std::array<Ep2StageTiming, EP2_STAGE_COUNT>& getEp2StageTimings();

struct DestructBlockRuntime {
  math::Vec3 pos{0, 0, 0};
  math::Vec3 vel{0, 0, 0};
  math::Mat4 rot = math::Mat4::identity();
  math::Vec3 angVel{0, 0, 0};
  float hp = 100.0f;
  bool fractured = false;
  bool useShardMesh = false;
  bool collapsedPending = false;
  float collapseDelay = 0.0f;
  float heatFlash = 0.0f;
  uint32_t bounceCount = 0;
};

struct FighterClothSpring {
  float rotX = 0.14f, rotZ = 0.0f;
  float velX = 0.0f, velZ = 0.0f;
};

struct FighterSimState {
  math::Vec3 pos{0, 0, 0};
  math::Vec3 prevPos{0, 0, 0};
  math::Vec3 vel{0, 0, 0};
  float yaw = 0.0f;
  bool visible = false;
  std::array<FighterClothSpring, 3> cloth{};
  std::array<math::Vec3, 8> rightTrail{};
  std::array<math::Vec3, 8> leftTrail{};
  bool trailInit = false;
};

class Ep2Engine {
public:
  Ep2Engine();

  void setCameraMode(story::CameraMode mode, int32_t fighterIndex = -1);
  story::CameraMode getCameraMode() const { return camMode_; }
  int32_t getFighterCamTarget() const { return fighterTargetIdx_; }

  void onTouchDrag(float dxNorm, float dyNorm);
  void onTouchPinch(float scaleFactor);
  void resetSimulationState();

  void evaluateFrame(
    const Ep2AssetLibrary& assets,
    float t,
    float dt,
    float aspect,
    uint32_t renderW,
    uint32_t renderH,
    float activeDebrisRatio,
    bool snapCamera,
    story::FrameSceneOutput& out
  );

  static uint32_t findStageIndex(float t);

private:
  struct DebrisBurstRec {
    math::Vec3 pos;
    float radius;
    math::Vec3 vel;
    float strength;
    math::Vec3 color;
    float glow;
  };

  void resetStageDestruction(const Ep2StageAssets& stageAssets, uint32_t stageIdx);
  void applyDestructionImpulse(const Ep2StageAssets& stageAssets, const math::Vec3& origin,
                               const math::Vec3& dir, float radius, float impulse, float damage,
                               bool emitAudio, std::vector<DebrisBurstRec>& bursts,
                               std::vector<story::Ep2AudioEvent>& audioEvents, uint32_t eventSalt);
  void stepDestructionPhysics(const Ep2StageAssets& stageAssets, float dt,
                              std::vector<DebrisBurstRec>& bursts,
                              std::vector<story::Ep2AudioEvent>& audioEvents, uint32_t frameSalt);
  void advanceStageSimulationTo(const Ep2AssetLibrary& assets, uint32_t stageIdx, float localT,
                                std::vector<DebrisBurstRec>& bursts,
                                std::vector<story::Ep2AudioEvent>& audioEvents, bool emitAudio);

  story::CameraMode camMode_ = story::CameraMode::Cinematic;
  int32_t fighterTargetIdx_ = -1;
  float targetYawOffset_ = 0.0f;
  float targetPitchOffset_ = 0.14f;

  float freeYaw_ = 0.42f;
  float freePitch_ = 0.28f;
  float freeDist_ = 14.5f;
  math::Vec3 freeTarget_{0.0f, 1.8f, 0.0f};

  math::Vec3 camPos_{0.0f, 4.2f, 13.0f};
  math::Vec3 camLook_{0.0f, 1.6f, 0.0f};
  float camFov_ = 46.0f;

  uint32_t currentStageIdx_ = 0xFFFFFFFFu;
  float stageSimLocalT_ = 0.0f;
  int32_t lastBeatTriggered_ = -1;
  bool needsDebrisReset_ = true;

  std::vector<DestructBlockRuntime> blocks_;
  std::array<FighterSimState, EP2_FIGHTER_COUNT> fighters_{};
};

} // namespace ie10::ep2
