#include "StoryEngine.hpp"
#include <algorithm>
#include <cmath>
#include <string>

namespace ie10::story {

namespace {

constexpr float CHAR_VOX = 0.052f;
constexpr float NEAR_PLANE = 0.18f;
constexpr float FAR_PLANE = 240.0f;

float easeValue(float u, EaseMode mode) {
  const float c = std::clamp(u, 0.0f, 1.0f);
  if (mode == EaseMode::Linear) return c;
  if (mode == EaseMode::EaseOut) return 1.0f - std::pow(1.0f - c, 3.0f);
  if (mode == EaseMode::EaseInOut) {
    return c < 0.5f ? 4.0f * c * c * c : 1.0f - std::pow(-2.0f * c + 2.0f, 3.0f) * 0.5f;
  }
  return c * c * (3.0f - 2.0f * c);
}

struct EnvEval {
  int phase = 0; // 0=dusk, 1=storm, 2=apocalypse, 3=dawn
  math::Vec3 skyTop;
  math::Vec3 skyHorizon;
  math::Vec3 fogColor;
  float fogDensity = 0.012f;
  math::Vec3 sunColor;
  float sunIntensity = 3.5f;
  math::Vec3 sunDir;
  math::Vec3 ambientColor;
  float ambientIntensity = 1.2f;
  math::Vec3 rimColor;
  float rimIntensity = 1.65f;
  float destructionLevel = 0.0f;
  float skyRiftIntensity = 0.0f;
  float lightningFlash = 0.0f;
  float godRayIntensity = 0.5f;
};

EnvEval evaluateEnvironment(float t) {
  EnvEval e;
  if (t < 60.0f) {
    const float u = t / 60.0f;
    e.phase = 0;
    e.skyTop = math::lerpHexLinear(0x1f284du, 0x161933u, u);
    e.skyHorizon = math::lerpHexLinear(0xe07a45u, 0x8a3742u, u);
    e.fogColor = math::lerpHexLinear(0x452d30u, 0x262030u, u);
    e.fogDensity = 0.011f + u * 0.004f;
    e.sunColor = math::lerpHexLinear(0xffb56eu, 0xe86c54u, u);
    e.sunIntensity = 3.6f - u * 0.45f;
    e.sunDir = math::normalize({18.0f - u * 4.0f, 24.0f - u * 4.0f, 16.0f});
    e.ambientColor = math::hexToLinear(0x9aa3cfu);
    e.ambientIntensity = 1.28f - u * 0.12f;
    e.rimColor = math::hexToLinear(0x75c3ffu);
    e.rimIntensity = 1.55f;
    e.godRayIntensity = 0.78f - u * 0.25f;
    return e;
  }
  if (t < 210.0f) {
    const float u = (t - 60.0f) / 150.0f;
    const float pulseA = std::max(0.0f, std::sin(t * 2.1f) * std::sin(t * 7.3f) - 0.86f) * 4.5f;
    e.phase = 1;
    e.skyTop = math::lerpHexLinear(0x161a33u, 0x101726u, u);
    e.skyHorizon = math::lerpHexLinear(0x573445u, 0x293d54u, u);
    e.fogColor = math::lerpHexLinear(0x242030u, 0x1a2430u, u);
    e.fogDensity = 0.015f + std::sin(u * math::PI) * 0.003f;
    e.sunColor = math::lerpHexLinear(0x9fc2f0u, 0x8cc2f5u, u);
    e.sunIntensity = 2.95f;
    e.sunDir = math::normalize({15.0f, 26.0f, 15.0f});
    e.ambientColor = math::hexToLinear(0x839cc4u);
    e.ambientIntensity = 1.22f;
    e.rimColor = math::hexToLinear(0x75c3ffu);
    e.rimIntensity = 1.75f;
    e.destructionLevel = (t > 142.0f) ? std::min(0.24f, ((t - 142.0f) / 30.0f) * 0.24f) : 0.0f;
    e.lightningFlash = std::min(1.0f, pulseA);
    e.godRayIntensity = 0.18f;
    return e;
  }
  if (t < 318.0f) {
    const float u = (t - 210.0f) / 108.0f;
    const float ramp = std::min(1.0f, (t - 210.0f) / 18.0f);
    const float pulse = std::max(0.0f, std::sin(t * 3.7f) * std::cos(t * 9.1f) - 0.85f) * 4.0f;
    e.phase = 2;
    e.skyTop = math::lerpHexLinear(0x121524u, 0x240910u, ramp);
    e.skyHorizon = math::lerpHexLinear(0x471a24u, 0xa8281cu, ramp);
    e.fogColor = math::lerpHexLinear(0x211921u, 0x331216u, ramp);
    e.fogDensity = 0.013f + ramp * 0.003f;
    e.sunColor = math::lerpHexLinear(0xe87354u, 0xff6b45u, ramp);
    e.sunIntensity = 3.2f + ramp * 0.4f;
    e.sunDir = math::normalize({12.0f, 28.0f, 16.0f});
    e.ambientColor = math::hexToLinear(0xba6660u);
    e.ambientIntensity = 1.25f;
    e.rimColor = math::hexToLinear(0xffb357u);
    e.rimIntensity = 1.95f;
    e.destructionLevel = std::min(1.0f, 0.24f + u * 0.95f);
    e.skyRiftIntensity = ramp;
    e.lightningFlash = std::min(1.0f, pulse);
    e.godRayIntensity = 0.28f;
    return e;
  }
  const float u = std::min(1.0f, (t - 318.0f) / 36.0f);
  const float s = u * u * (3.0f - 2.0f * u);
  e.phase = 3;
  e.skyTop = math::lerpHexLinear(0x240910u, 0x285ba3u, s);
  e.skyHorizon = math::lerpHexLinear(0xa8281cu, 0xffcf82u, s);
  e.fogColor = math::lerpHexLinear(0x331216u, 0x73635du, s);
  e.fogDensity = 0.016f - s * 0.007f;
  e.sunColor = math::lerpHexLinear(0xff724au, 0xffe4adu, s);
  e.sunIntensity = 3.4f + s * 0.7f;
  e.sunDir = math::normalize({-14.0f + s * 28.0f, 15.0f + s * 12.0f, 16.0f});
  e.ambientColor = math::lerpHexLinear(0xba6660u, 0xb0cff0u, s);
  e.ambientIntensity = 1.18f + s * 0.32f;
  e.rimColor = math::hexToLinear(0x9edcffu);
  e.rimIntensity = 1.65f;
  e.destructionLevel = std::max(0.18f, 1.0f - s * 0.82f);
  e.skyRiftIntensity = std::max(0.0f, 1.0f - s * 1.4f);
  e.godRayIntensity = 0.35f + s * 0.72f;
  return e;
}

} // namespace

StoryEngine::StoryEngine() {
  resetSimulationState();
}

void StoryEngine::resetSimulationState() {
  needsDebrisReset_ = true;
  lastTime_ = -1.0f;
  for (auto& cs : charState_) {
    cs.trailInit = false;
    cs.vel = {0, 0, 0};
  }
}

void StoryEngine::setCameraMode(CameraMode mode, int32_t standCharIndex) {
  if (mode == CameraMode::StandCam && standCharIndex >= 0 && standCharIndex < static_cast<int32_t>(CHARACTER_COUNT)) {
    if (standTargetIdx_ != standCharIndex) {
      standYawOffset_ = 0.0f;
      standPitchOffset_ = 0.14f;
    }
    camMode_ = CameraMode::StandCam;
    standTargetIdx_ = standCharIndex;
  } else if (mode == CameraMode::Free) {
    camMode_ = CameraMode::Free;
    standTargetIdx_ = -1;
    freeTarget_ = camLook_;
    const math::Vec3 rel = camPos_ - freeTarget_;
    freeDist_ = std::clamp(math::length(rel), 3.0f, 38.0f);
    freeYaw_ = std::atan2(rel.x, rel.z);
    freePitch_ = std::clamp(std::asin(std::clamp(rel.y / std::max(0.1f, freeDist_), -0.95f, 0.95f)), 0.06f, 1.35f);
  } else {
    camMode_ = CameraMode::Cinematic;
    standTargetIdx_ = -1;
  }
}

void StoryEngine::onTouchDrag(float dxNorm, float dyNorm) {
  if (camMode_ == CameraMode::StandCam) {
    standYawOffset_ = std::clamp(standYawOffset_ - dxNorm * 3.2f, -1.6f, 1.6f);
    standPitchOffset_ = std::clamp(standPitchOffset_ + dyNorm * 2.2f, -0.35f, 0.75f);
  } else if (camMode_ == CameraMode::Free) {
    freeYaw_ -= dxNorm * 4.2f;
    freePitch_ = std::clamp(freePitch_ + dyNorm * 2.8f, 0.06f, 1.42f);
  }
}

void StoryEngine::onTouchPinch(float scaleFactor) {
  if (camMode_ == CameraMode::Free && scaleFactor > 0.1f) {
    freeDist_ = std::clamp(freeDist_ / scaleFactor, 2.8f, 42.0f);
  }
}

EvaluatedCharState StoryEngine::evaluateCharacterTrack(uint32_t charIdx, float t) {
  const auto& track = getCharacterTrack(charIdx);
  EvaluatedCharState s;
  if (track.empty()) return s;

  if (t <= track.front().t) {
    const auto& f = track.front();
    return {f.x, f.y, f.z, f.rotY, f.visible, f.action, f.standAction, f.standDeploy, f.auraIntensity, f.awakened, f.afterimage, 0.0f};
  }
  if (t >= track.back().t) {
    const auto& l = track.back();
    return {l.x, l.y, l.z, l.rotY, l.visible, l.action, l.standAction, l.standDeploy, l.auraIntensity, l.awakened, l.afterimage, 1.0f};
  }

  size_t lo = 0, hi = track.size() - 1;
  while (lo + 1 < hi) {
    const size_t mid = (lo + hi) >> 1;
    if (track[mid].t <= t) lo = mid; else hi = mid;
  }
  const auto& k0 = track[lo];
  const auto& k1 = track[hi];
  const float span = std::max(0.0001f, k1.t - k0.t);
  const float rawU = (t - k0.t) / span;
  const float u = math::smoothstep(rawU);

  if (!k0.visible && k1.visible) {
    return {k1.x, k1.y, k1.z, k1.rotY, rawU > 0.92f, k1.action, k1.standAction, k1.standDeploy * rawU, k1.auraIntensity * rawU, k1.awakened, k1.afterimage, rawU};
  }

  float y = math::lerpf(k0.y, k1.y, u);
  if (k0.action == CharPose::Leap || k0.action == CharPose::Backflip || k0.action == CharPose::WallKick) {
    const float arcH = (k0.action == CharPose::WallKick) ? 4.4f : (k0.action == CharPose::Leap ? 3.2f : 2.6f);
    y += std::sin(rawU * math::PI) * arcH;
  }

  return {
    math::lerpf(k0.x, k1.x, u), y, math::lerpf(k0.z, k1.z, u),
    math::lerpAngle(k0.rotY, k1.rotY, u),
    k0.visible, k0.action, k0.standAction,
    math::lerpf(k0.standDeploy, k1.standDeploy, u),
    math::lerpf(k0.auraIntensity, k1.auraIntensity, u),
    math::lerpf(k0.awakened, k1.awakened, u),
    math::lerpf(k0.afterimage, k1.afterimage, u),
    rawU
  };
}

void StoryEngine::evaluateFrame(
  const voxel::VoxelAssetLibrary& assets,
  float t,
  float dt,
  float aspect,
  uint32_t renderW,
  uint32_t renderH,
  float activeDebrisRatio,
  bool snapCamera,
  FrameSceneOutput& out
) {
  t = std::clamp(t, 0.0f, STORY_DURATION);
  const float clampedDt = std::clamp(dt, 0.001f, 0.05f);
  const bool bigJump = (lastTime_ < 0.0f) || (std::abs(t - lastTime_) > 1.5f);
  lastTime_ = t;

  out.opaqueDraws.clear();
  out.translucentDraws.clear();
  out.ep2OpaqueDraws.clear();
  out.ep2TransDraws.clear();
  out.vfxDraws.clear();
  out.ep2AudioEvents.clear();
  out.opaqueDraws.reserve(420);
  out.translucentDraws.reserve(80);
  out.vfxDraws.reserve(180);
  out.episodeIndex = 1;
  out.activeStageIndex = 0;
  out.activeBattleIndex = 0;
  out.storyTime = t;
  out.activeCharacters = 0;
  out.activeStands = 0;

  const EnvEval env = evaluateEnvironment(t);

  // 1. Static Village Sanctuary, Stream, Molten Fissures, Shimenawa, Torii Fracture, Rock Slabs
  out.opaqueDraws.push_back({assets.villageStaticMesh, math::Mat4::identity(), {1, 1, 1, 1}, true});
  out.translucentDraws.push_back({assets.streamMesh, math::translate(0.0f, 0.04f, 15.2f), {1, 1, 1, 0.86f}, false});
  if (env.destructionLevel > 0.12f) {
    out.translucentDraws.push_back({assets.fissureMesh, math::translate(0.0f, 0.06f, 0.0f), {1, 1, 1, 1}, false});
  }

  // Swaying Shimenawa under Torii Gate
  {
    const float windAmp = 0.06f + env.destructionLevel * 0.22f + env.lightningFlash * 0.14f;
    const math::Mat4 m = math::translate(0.0f, 6.25f, -13.15f)
      * math::rotateX(std::sin(t * 2.4f) * windAmp)
      * math::rotateZ(std::cos(t * 1.9f) * windAmp * 0.6f);
    out.opaqueDraws.push_back({assets.shimenawaMesh, m, {1, 1, 1, 1}, true});
  }

  // Progressive Act IV Torii Battle-Damage Fracture Wing
  if (env.destructionLevel > 0.35f) {
    const float frac = std::clamp((env.destructionLevel - 0.35f) * 1.55f, 0.0f, 1.0f);
    const math::Mat4 m = math::translate(3.2f + frac * 1.6f, 7.8f + frac * 2.2f + std::sin(t * 2.1f) * 0.25f, -13.2f + frac * 1.1f)
      * math::eulerXYZ(frac * 0.24f, frac * 0.32f, -frac * 0.42f);
    out.opaqueDraws.push_back({assets.toriiFractureMesh, m, {1, 1, 1, 1}, true});
  }

  // 42 Anti-Gravity Destructible Rock Slabs
  for (size_t i = 0; i < assets.destructibleChunks.size(); ++i) {
    const auto& ch = assets.destructibleChunks[i];
    const float lift = std::clamp((env.destructionLevel - ch.threshold) / std::max(0.08f, 1.0f - ch.threshold), 0.0f, 1.0f);
    const float s = lift * lift * (3.0f - 2.0f * lift);
    math::Vec3 pos = math::lerp(ch.restPos, ch.liftPos, s);
    if (s > 0.01f) pos.y += std::sin(t * 1.6f + static_cast<float>(i)) * 0.42f * s;
    math::Mat4 rot = math::rotateY(ch.restRotY);
    if (s > 0.01f) rot = math::rotateAxis(ch.spinAxis, t * ch.spinSpeed * s) * rot;
    out.opaqueDraws.push_back({ch.meshId, math::translate(pos) * rot, {1, 1, 1, 1}, true});
  }

  // Volumetric God-Ray Light Shafts (crossed soft-feathered planes)
  if (env.godRayIntensity > 0.05f) {
    static constexpr float RAYS[5][4] = {
      {-11.0f, 14.0f, -12.0f, 0.10f},
      {  0.0f, 15.0f, -16.0f, 0.00f},
      { 11.0f, 14.0f, -10.0f, -0.15f},
      { -6.0f, 14.0f,   2.0f, 0.25f},
      {  7.0f, 14.0f,   3.0f, -0.25f},
    };
    const math::Vec3 rayCol = env.sunColor * 1.15f;
    const float rayAlpha = std::min(0.24f, env.godRayIntensity * 0.16f);
    for (const auto& r : RAYS) {
      const math::Mat4 base = math::translate(r[0], r[1], r[2]) * math::eulerXYZ(0.12f, r[3], -0.26f) * math::scale(9.5f, 32.0f, 1.0f);
      const math::Mat4 cross = math::translate(r[0], r[1], r[2]) * math::eulerXYZ(0.12f, r[3] + 1.5f, -0.26f) * math::scale(9.5f, 32.0f, 1.0f);
      out.vfxDraws.push_back({VfxGeomKind::GodRayXY, base, {rayCol, rayAlpha}});
      out.vfxDraws.push_back({VfxGeomKind::GodRayXY, cross, {rayCol, rayAlpha}});
    }
  }

  // 3D Jagged Storm/Apocalypse Lightning Bolts
  if (env.lightningFlash > 0.45f) {
    static constexpr float BOLTS[3][2] = {{-14.0f, -15.0f}, {13.0f, -14.0f}, {0.0f, -18.0f}};
    const int activeIdx = static_cast<int>(t * 4.0f) % 3;
    float cx = BOLTS[activeIdx][0], cz = BOLTS[activeIdx][1];
    for (int seg = 0; seg < 9; ++seg) {
      const float y0 = 28.0f - static_cast<float>(seg) * 3.0f;
      const float y1 = y0 - 3.0f;
      const float nx = cx + std::sin(static_cast<float>(seg * 7 + activeIdx * 3)) * 1.5f;
      const float nz = cz + std::cos(static_cast<float>(seg * 5 + activeIdx * 2)) * 1.1f;
      out.vfxDraws.push_back({VfxGeomKind::Box, math::alignYAxis({cx, y0, cz}, {nx, y1, nz}, 0.24f, 0.24f), {1.8f, 2.0f, 2.6f, env.lightningFlash}});
      cx = nx; cz = nz;
    }
  }

  // Act IV Sky Rift Ring & Orbiting Shards overhead
  if (env.skyRiftIntensity > 0.02f) {
    const math::Mat4 riftBase = math::translate(0.0f, 20.0f, -6.0f) * math::rotateY(t * 0.45f);
    out.vfxDraws.push_back({VfxGeomKind::Ring, riftBase * math::rotateX(math::PI * 0.42f) * math::scale(9.5f * env.skyRiftIntensity), {2.8f, 0.35f, 0.18f, 0.85f * env.skyRiftIntensity}});
    for (int i = 0; i < 12; ++i) {
      const float a = (static_cast<float>(i) / 12.0f) * math::PI * 2.0f + t * 0.6f;
      const math::Mat4 sm = math::translate(std::cos(a) * 8.5f, 20.0f + std::sin(a * 2.0f + t) * 1.2f, -6.0f + std::sin(a) * 8.5f)
        * math::eulerXYZ(a, a * 0.7f, 0.4f) * math::scale(0.9f, 2.4f, 0.9f);
      out.vfxDraws.push_back({VfxGeomKind::Box, sm, {2.5f, 1.3f, 0.35f, env.skyRiftIntensity}});
    }
  }

  // VXGI Emitters + Dynamic Battle Point Lights collectors
  uint32_t vxgiCount = 0;
  auto pushVxgi = [&](const math::Vec3& pos, float radius, const math::Vec3& col, float intensity) {
    if (vxgiCount >= 24 || intensity <= 0.02f) return;
    out.vxgiUbo.emitterPosRadius[vxgiCount] = {pos, radius};
    out.vxgiUbo.emitterColInt[vxgiCount] = {col, intensity};
    ++vxgiCount;
  };

  // Lantern point lights (indices 0..3) + VXGI injection
  static constexpr float LANTERN_POS[4][3] = {
    {-5.5f, 2.0f, -10.5f}, {5.5f, 2.0f, -10.5f}, {-9.5f, 2.0f, -2.5f}, {9.5f, 2.0f, -2.5f}
  };
  const math::Vec3 lanternCol = math::hexToLinear(0xff9c3bu);
  for (int i = 0; i < 4; ++i) {
    const float flick = 3.8f + std::sin(t * 7.3f + static_cast<float>(i) * 1.9f) * 0.65f;
    out.frameUbo.pointLightsPos[i] = {LANTERN_POS[i][0], LANTERN_POS[i][1], LANTERN_POS[i][2], 15.0f};
    out.frameUbo.pointLightsCol[i] = {lanternCol, flick};
    pushVxgi({LANTERN_POS[i][0], LANTERN_POS[i][1], LANTERN_POS[i][2]}, 11.0f, lanternCol, 1.35f);
  }
  for (int i = 4; i < 16; ++i) {
    out.frameUbo.pointLightsPos[i] = {0, 0, 0, 1.0f};
    out.frameUbo.pointLightsCol[i] = {0, 0, 0, 0.0f};
  }
  int nextBattleLight = 4;
  auto pushBattleLight = [&](const math::Vec3& pos, float range, const math::Vec3& col, float intensity) {
    if (nextBattleLight < 8 && intensity > 0.1f) {
      out.frameUbo.pointLightsPos[nextBattleLight] = {pos, range};
      out.frameUbo.pointLightsCol[nextBattleLight] = {col, intensity};
      ++nextBattleLight;
    }
  };

  // 2. Evaluate & Animate ALL 10 Characters + ALL 10 Articulated Voxel Stands!
  for (uint32_t ci = 0; ci < CHARACTER_COUNT; ++ci) {
    const auto& spec = CHARACTER_SPECS[ci];
    const auto& meshes = assets.characters[ci];
    auto& rt = charState_[ci];
    const EvaluatedCharState st = evaluateCharacterTrack(ci, t);

    rt.charVisible = st.visible;
    rt.standVisible = false;
    rt.lastRotY = st.rotY;
    if (!st.visible) continue;
    ++out.activeCharacters;

    const math::Vec3 curPos{st.x, st.y, st.z};
    if (bigJump || !rt.trailInit) {
      rt.vel = {0, 0, 0};
    } else {
      rt.vel = (curPos - rt.prevPos) * (1.0f / clampedDt);
      if (math::lengthSq(rt.vel) > 2500.0f) rt.vel = {0, 0, 0};
    }
    rt.prevPos = curPos;

    const float s = spec.heightScale;
    const float vox = CHAR_VOX * s;
    const float basePelvisY = 17.0f * vox;
    const float phase = t + static_cast<float>(spec.keyLen) * 0.7f;

    float pelvY = basePelvisY, pelvRx = 0, pelvRy = 0, pelvRz = 0;
    math::Vec3 pelvScale{1, 1, 1};
    float torRx = 0, torRy = 0, torRz = 0;
    float headRx = 0, headRy = 0, headRz = 0;
    float lShRx = 0, lShRy = 0, lShRz = 0.08f, lFoRx = -0.2f, lFoRz = 0;
    float rShRx = 0, rShRy = 0, rShRz = -0.08f, rFoRx = -0.2f;
    float lHipRx = 0, lHipRz = 0, lShinRx = 0;
    float rHipRx = 0, rHipRz = 0, rShinRx = 0;

    // Squash & stretch kinematics on acrobatic leaps/flips
    if (st.action == CharPose::Leap || st.action == CharPose::Backflip || st.action == CharPose::WallKick) {
      const float u = st.segProgress;
      if (u < 0.14f || u > 0.86f) {
        const float k = (u < 0.14f) ? (1.0f - u / 0.14f) : ((u - 0.86f) / 0.14f);
        pelvScale = {1.0f + 0.14f * k, 1.0f - 0.16f * k, 1.0f + 0.14f * k};
      } else if (u > 0.3f && u < 0.7f) {
        pelvScale = {0.94f, 1.09f, 0.94f};
      }
    }

    // All 17 Articulated Character Poses!
    switch (st.action) {
      case CharPose::Idle: {
        const float br = std::sin(phase * 2.8f);
        pelvY = basePelvisY + br * 0.025f;
        torRx = 0.04f + br * 0.02f;
        lShRx = 0.08f; lShRz = 0.14f; lFoRx = -0.35f;
        rShRx = 0.08f; rShRz = -0.14f; rFoRx = -0.35f;
        headRy = std::sin(phase * 1.1f) * 0.12f;
        break;
      }
      case CharPose::Walk: {
        const float w = t * 6.5f;
        const float sw = std::sin(w) * 0.58f;
        pelvY = basePelvisY + std::abs(std::cos(w)) * 0.06f;
        torRy = -sw * 0.25f; torRx = 0.08f;
        lHipRx = sw; lShinRx = std::max(0.0f, -sw * 0.9f);
        rHipRx = -sw; rShinRx = std::max(0.0f, sw * 0.9f);
        lShRx = -sw * 0.75f; lFoRx = -0.45f;
        rShRx = sw * 0.75f; rFoRx = -0.45f;
        break;
      }
      case CharPose::Sprint: {
        const float w = t * 14.5f;
        const float sw = std::sin(w) * 1.1f;
        pelvY = basePelvisY - 0.08f + std::abs(std::cos(w)) * 0.14f;
        pelvRx = 0.28f; torRx = 0.22f; torRy = -sw * 0.35f; headRx = -0.28f;
        lHipRx = sw; lShinRx = std::max(0.1f, -std::cos(w) * 1.2f);
        rHipRx = -sw; rShinRx = std::max(0.1f, std::cos(w) * 1.2f);
        lShRx = -sw * 1.05f; lFoRx = -1.25f;
        rShRx = sw * 1.05f; rFoRx = -1.25f;
        break;
      }
      case CharPose::Leap:
        pelvRx = 0.34f; torRx = 0.18f;
        lHipRx = -1.1f; lShinRx = 1.35f; rHipRx = 0.55f; rShinRx = 0.7f;
        lShRx = -1.35f; lShRz = 0.45f; rShRx = 0.85f; rShRz = -0.4f;
        lFoRx = -0.7f; rFoRx = -0.9f;
        break;
      case CharPose::Backflip:
        pelvRx = -st.segProgress * math::PI * 2.0f;
        lHipRx = -1.45f; lShinRx = 1.85f; rHipRx = -1.45f; rShinRx = 1.85f;
        lShRx = -1.8f; lShRz = 0.35f; rShRx = -1.8f; rShRz = -0.35f;
        break;
      case CharPose::WallKick:
        pelvRz = std::sin(st.segProgress * math::PI) * 0.55f;
        pelvRx = 0.45f; torRy = 0.5f;
        rHipRx = -1.42f; rShinRx = 0.15f; lHipRx = 0.4f; lShinRx = 1.3f;
        lShRx = 0.7f; lShRz = 0.9f; rShRx = -1.1f; rShRz = -0.5f;
        break;
      case CharPose::MartialCombo: {
        const float c = t * 15.0f;
        const float punch = std::sin(c);
        pelvY = basePelvisY - 0.08f; torRy = punch * 0.65f; torRx = 0.16f;
        lShRx = -1.5f + punch * 0.85f; lShRz = 0.25f; lFoRx = -0.35f - std::max(0.0f, -punch) * 1.1f;
        rShRx = -1.5f - punch * 0.85f; rShRz = -0.25f; rFoRx = -0.35f - std::max(0.0f, punch) * 1.1f;
        if (std::sin(c * 0.5f) > 0.45f) {
          rHipRx = -1.35f; rShinRx = 0.2f; pelvRz = 0.28f;
        } else {
          lHipRx = -0.35f; lShinRx = 0.45f; rHipRx = 0.35f; rShinRx = 0.25f;
        }
        break;
      }
      case CharPose::Guard:
        pelvY = basePelvisY - 0.14f; torRx = 0.22f; torRy = -0.32f;
        lShRx = -1.35f; lShRy = 0.55f; lShRz = 0.35f; lFoRx = -1.45f;
        rShRx = -1.25f; rShRy = -0.55f; rShRz = -0.35f; rFoRx = -1.45f;
        lHipRx = -0.5f; lShinRx = 0.7f; rHipRx = 0.4f; rShinRx = 0.35f;
        break;
      case CharPose::Stagger:
        pelvY = basePelvisY - 0.12f; pelvRx = -0.32f + std::sin(t * 42.0f) * 0.08f;
        torRx = -0.25f; headRx = -0.35f;
        lShRx = -0.4f; lShRz = 0.75f; rShRx = -0.3f; rShRz = -0.8f;
        lHipRx = 0.35f; rHipRx = -0.25f;
        break;
      case CharPose::Kneel:
        pelvY = basePelvisY - 0.38f; torRx = 0.32f; headRx = -0.22f;
        lHipRx = -1.35f; lShinRx = 1.4f; rHipRx = 0.15f; rShinRx = 1.55f;
        lShRx = -0.6f; lShRz = 0.25f; rShRx = -0.9f; rShRz = -0.15f;
        break;
      case CharPose::JojoPose:
        pelvY = basePelvisY - 0.04f;
        pelvRx = -0.18f; pelvRy = 0.35f; pelvRz = -0.14f;
        torRx = -0.28f + std::sin(phase * 2.2f) * 0.04f; torRy = -0.45f; torRz = 0.22f;
        headRx = 0.18f; headRy = 0.28f; headRz = -0.18f;
        rShRx = -2.25f; rShRy = -0.15f; rShRz = -0.38f; rFoRx = -0.22f;
        lShRx = -1.75f; lShRy = 0.65f; lShRz = 0.45f; lFoRx = -1.55f; lFoRz = -0.45f;
        lHipRx = -0.28f; lHipRz = 0.22f; lShinRx = 0.35f;
        rHipRx = 0.28f; rHipRz = -0.22f; rShinRx = 0.15f;
        break;
      case CharPose::StandCommand:
        pelvY = basePelvisY - 0.06f; torRx = 0.14f; torRy = -0.42f; headRy = 0.38f;
        rShRx = -1.55f; rShRy = 0.12f; rShRz = -0.08f; rFoRx = -0.05f;
        lShRx = 0.35f; lShRz = 0.42f; lFoRx = -0.8f;
        lHipRx = -0.35f; lShinRx = 0.42f; rHipRx = 0.35f; rShinRx = 0.22f;
        break;
      case CharPose::BarrageSync: {
        const float pl = std::sin(t * 24.0f) * 0.07f;
        pelvY = basePelvisY - 0.1f; torRx = 0.24f; torRy = pl;
        rShRx = -1.65f; rShRz = -0.2f + pl; lShRx = -1.45f; lShRz = 0.3f - pl;
        lFoRx = -0.8f; rFoRx = -0.5f;
        lHipRx = -0.42f; lShinRx = 0.55f; rHipRx = 0.42f; rShinRx = 0.25f;
        break;
      }
      case CharPose::UltimateBurst:
        pelvY = basePelvisY + 0.08f + std::sin(t * 16.0f) * 0.04f;
        torRx = -0.24f; headRx = -0.32f;
        lShRx = -2.55f; lShRz = 0.55f; rShRx = -2.55f; rShRz = -0.55f;
        lFoRx = -0.3f; rFoRx = -0.3f;
        lHipRx = 0.18f; lHipRz = 0.2f; rHipRx = 0.18f; rHipRz = -0.2f;
        break;
      case CharPose::FloatMenacing:
        pelvY = basePelvisY + 0.25f + std::sin(t * 2.6f) * 0.16f;
        torRx = -0.1f;
        lShRx = -0.35f; lShRz = 0.62f; rShRx = -0.35f; rShRz = -0.62f;
        lFoRx = -0.35f; rFoRx = -0.35f;
        lHipRx = 0.22f; lShinRx = 0.35f; rHipRx = 0.08f; rShinRx = 0.2f;
        break;
      case CharPose::Defeated:
        pelvY = 0.22f; pelvRx = -math::PI * 0.46f;
        lShRx = -0.4f; lShRz = 0.9f; rShRx = -0.3f; rShRz = -0.8f;
        lHipRx = 0.2f; rHipRx = -0.15f;
        break;
      case CharPose::VictorySalute:
        pelvY = basePelvisY + std::sin(t * 2.2f) * 0.02f;
        torRx = -0.08f; torRy = -0.18f;
        rShRx = -2.75f; rShRz = -0.18f; rFoRx = -0.15f;
        lShRx = 0.15f; lShRz = 0.28f; lFoRx = -0.65f;
        break;
    }

    const math::Mat4 mRoot = math::translate(curPos) * math::rotateY(st.rotY);
    const math::Mat4 mPelvis = mRoot * math::translate(0, pelvY, 0) * math::eulerXYZ(pelvRx, pelvRy, pelvRz) * math::scale(pelvScale.x, pelvScale.y, pelvScale.z);
    const math::Mat4 mTorso = mPelvis * math::eulerXYZ(torRx, torRy, torRz);
    const math::Mat4 mHead = mTorso * math::translate(0, 14.5f * vox, 0) * math::eulerXYZ(headRx, headRy, headRz);

    const float charGlowBoost = 0.85f + st.auraIntensity * 0.25f + st.awakened * 0.4f;
    const math::Vec4 charTint{1.0f, 1.0f, 1.0f, charGlowBoost};

    out.opaqueDraws.push_back({meshes.torso, mTorso, charTint, true});
    out.opaqueDraws.push_back({meshes.head, mHead, charTint, true});

    // Dynamic expressive eyebrows
    if (spec.hairStyle != HairStyle::HornedCrown && spec.hairStyle != HairStyle::HoodedVisor) {
      float browAng = 0.08f, browLift = 0.0f;
      if (st.action == CharPose::BarrageSync || st.action == CharPose::UltimateBurst || st.action == CharPose::MartialCombo || st.action == CharPose::StandCommand) {
        browAng = 0.38f; browLift = -0.022f;
      } else if (st.action == CharPose::Stagger || st.action == CharPose::Kneel) {
        browAng = -0.26f; browLift = 0.025f;
      } else if (st.action == CharPose::JojoPose || st.action == CharPose::VictorySalute) {
        browAng = 0.18f; browLift = 0.01f;
      }
      out.opaqueDraws.push_back({meshes.brow, mHead * math::translate(-2.3f * vox, 6.4f * vox + browLift, 4.7f * vox) * math::rotateZ(-browAng), charTint, false});
      out.opaqueDraws.push_back({meshes.brow, mHead * math::translate( 2.3f * vox, 6.4f * vox + browLift, 4.7f * vox) * math::rotateZ( browAng), charTint, false});
    }

    // Articulated Arms & Legs
    const float armOffX = (std::round(5.0f * spec.shoulderWidth) + 2.0f) * vox;
    const math::Mat4 mLSh = mTorso * math::translate(-armOffX, 12.2f * vox, 0) * math::eulerXYZ(lShRx, lShRy, lShRz);
    const math::Mat4 mLFo = mLSh * math::translate(0, -6.5f * vox, 0) * math::eulerXYZ(lFoRx, 0, lFoRz);
    const math::Mat4 mRSh = mTorso * math::translate( armOffX, 12.2f * vox, 0) * math::eulerXYZ(rShRx, rShRy, rShRz);
    const math::Mat4 mRFo = mRSh * math::translate(0, -6.5f * vox, 0) * math::eulerXYZ(rFoRx, 0, 0);

    const math::Mat4 mLHip = mPelvis * math::translate(-2.5f * vox, 0, 0) * math::eulerXYZ(lHipRx, 0, lHipRz);
    const math::Mat4 mLShin = mLHip * math::translate(0, -8.2f * vox, 0) * math::rotateX(lShinRx);
    const math::Mat4 mRHip = mPelvis * math::translate( 2.5f * vox, 0, 0) * math::eulerXYZ(rHipRx, 0, rHipRz);
    const math::Mat4 mRShin = mRHip * math::translate(0, -8.2f * vox, 0) * math::rotateX(rShinRx);

    out.opaqueDraws.push_back({meshes.upperArm, mLSh, charTint, true});
    out.opaqueDraws.push_back({meshes.forearm,  mLFo, charTint, true});
    out.opaqueDraws.push_back({meshes.upperArm, mRSh, charTint, true});
    out.opaqueDraws.push_back({meshes.forearm,  mRFo, charTint, true});
    out.opaqueDraws.push_back({meshes.thigh,    mLHip, charTint, true});
    out.opaqueDraws.push_back({meshes.shin,     mLShin, charTint, true});
    out.opaqueDraws.push_back({meshes.thigh,    mRHip, charTint, true});
    out.opaqueDraws.push_back({meshes.shin,     mRShin, charTint, true});

    // Spring-damper capes / scarves / twin-tails
    const float speed = std::min(20.0f, math::length(rt.vel));
    const float auraUp = st.auraIntensity * 0.35f;
    size_t spIdx = 0;
    auto updateChain = [&](const math::Mat4& anchor, int count, float x0, float y0, float z0, float stepY, float baseRx, float baseRz) {
      math::Mat4 parent = anchor;
      for (int i = 0; i < count && spIdx < meshes.springMeshes.size(); ++i, ++spIdx) {
        auto& sp = rt.springs[std::min<size_t>(spIdx, rt.springs.size() - 1)];
        const float tgtX = baseRx + static_cast<float>(i) * 0.05f + speed * 0.055f + auraUp + std::sin(t * 5.2f - static_cast<float>(i) * 0.9f) * (0.09f + speed * 0.015f + auraUp * 0.4f);
        const float tgtZ = baseRz + std::cos(t * 4.1f - static_cast<float>(i) * 1.1f) * (0.06f + auraUp * 0.25f);
        sp.velX += (tgtX - sp.rotX) * 62.0f * clampedDt;
        sp.velZ += (tgtZ - sp.rotZ) * 62.0f * clampedDt;
        sp.velX *= std::max(0.0f, 1.0f - 9.5f * clampedDt);
        sp.velZ *= std::max(0.0f, 1.0f - 9.5f * clampedDt);
        sp.rotX = std::clamp(sp.rotX + sp.velX * clampedDt, -0.4f, 1.55f);
        sp.rotZ = std::clamp(sp.rotZ + sp.velZ * clampedDt, -0.85f, 0.85f);
        parent = parent * math::translate(i == 0 ? x0 : 0.0f, i == 0 ? y0 : stepY, i == 0 ? z0 : 0.0f) * math::eulerXYZ(sp.rotX, 0.0f, sp.rotZ);
        out.opaqueDraws.push_back({meshes.springMeshes[spIdx], parent, charTint, true});
      }
    };
    if (spec.hasCape) {
      updateChain(mTorso, (spec.id == CharId::Memen) ? 4 : 3, 0, 12.5f * vox, -4.2f * vox, -5.5f * vox, 0.16f, 0.0f);
    } else if (spec.hasScarf) {
      updateChain(mTorso, 3, 1.5f * vox, 13.0f * vox, -4.2f * vox, -4.5f * vox, 0.25f, 0.08f);
    }
    if (spec.hairStyle == HairStyle::TwinTails) {
      updateChain(mHead, 2, -5.2f * vox, 7.5f * vox, -1.5f * vox, -5.5f * vox, 0.14f,  0.22f);
      updateChain(mHead, 2,  5.2f * vox, 7.5f * vox, -1.5f * vox, -5.5f * vox, 0.14f, -0.22f);
    }

    // Character Ground Aura Seal Ring
    const math::Vec3 glowCol = math::hexToLinear(spec.palette.standGlow);
    if (st.auraIntensity > 0.05f) {
      const float pulse = 1.0f + std::sin(t * 14.0f) * 0.12f;
      const float sc = (0.75f + st.auraIntensity * 0.5f) * 1.9f * s * pulse;
      out.vfxDraws.push_back({VfxGeomKind::AuraSealXZ, math::translate(curPos.x, curPos.y + 0.05f, curPos.z) * math::rotateY(t * 2.5f) * math::scale(sc), {glowCol * 1.45f, std::min(0.85f, st.auraIntensity * 0.52f)}});
    }

    // Superhuman Speed Afterimages (Assault & Mention!)
    if (st.afterimage > 0.08f && speed > 2.2f) {
      for (int gi = 0; gi < 3; ++gi) {
        const float lag = static_cast<float>(gi + 1) * 0.075f;
        const math::Vec3 offset{-rt.vel.x * lag, -rt.vel.y * lag * 0.5f, -rt.vel.z * lag};
        if (math::length(offset) < 0.42f) continue;
        const math::Vec3 gp{curPos.x + offset.x, curPos.y + 0.95f * s + offset.y, curPos.z + offset.z};
        out.vfxDraws.push_back({VfxGeomKind::Box, math::translate(gp) * math::rotateY(st.rotY) * math::scale(0.42f * s, 1.48f * s, 0.24f * s), {glowCol * 1.4f, st.afterimage * (0.20f - static_cast<float>(gi) * 0.05f)}});
      }
    }

    // 3D Kinetic Smear Hand Ribbon Trails
    const math::Vec3 rTip = mRFo.transformPoint({0, -6.2f * vox, 0});
    const math::Vec3 lTip = mLFo.transformPoint({0, -6.2f * vox, 0});
    if (!rt.trailInit || bigJump) {
      rt.rightHandTrail.fill(rTip);
      rt.leftHandTrail.fill(lTip);
      rt.trailInit = true;
    } else {
      for (int k = 7; k > 0; --k) {
        rt.rightHandTrail[k] = rt.rightHandTrail[k - 1];
        rt.leftHandTrail[k] = rt.leftHandTrail[k - 1];
      }
      rt.rightHandTrail[0] = rTip;
      rt.leftHandTrail[0] = lTip;
      const bool emitTrail = (st.action == CharPose::MartialCombo || st.action == CharPose::BarrageSync || st.action == CharPose::Sprint || st.action == CharPose::Leap || st.action == CharPose::WallKick || st.action == CharPose::UltimateBurst);
      if (emitTrail) {
        for (int k = 0; k < 5; ++k) {
          const float lenR = math::length(rt.rightHandTrail[k] - rt.rightHandTrail[k + 1]);
          if (lenR > 0.04f && lenR < 3.5f) {
            const float a = (1.0f - static_cast<float>(k) / 5.0f) * 0.55f;
            out.vfxDraws.push_back({VfxGeomKind::Box, math::alignYAxis(rt.rightHandTrail[k + 1], rt.rightHandTrail[k], 0.085f, 0.085f), {glowCol * 1.6f, a}});
          }
          const float lenL = math::length(rt.leftHandTrail[k] - rt.leftHandTrail[k + 1]);
          if (lenL > 0.04f && lenL < 3.5f) {
            const float a = (1.0f - static_cast<float>(k) / 5.0f) * 0.55f;
            out.vfxDraws.push_back({VfxGeomKind::Box, math::alignYAxis(rt.leftHandTrail[k + 1], rt.leftHandTrail[k], 0.085f, 0.085f), {glowCol * 1.6f, a}});
          }
        }
      }
    }

    // 3. Articulated Voxel Stand Rig + VXGI Radiance Injection!
    if (st.standDeploy > 0.02f && st.standAction != StandPose::Hidden) {
      rt.standVisible = true;
      ++out.activeStands;

      const math::Vec3 fwd{std::sin(st.rotY), 0, std::cos(st.rotY)};
      const math::Vec3 right{std::cos(st.rotY), 0, -std::sin(st.rotY)};
      const bool isAtk = (st.standAction == StandPose::Barrage || st.standAction == StandPose::HeavyStrike ||
                          st.standAction == StandPose::BeamCast || st.standAction == StandPose::DrillSurge ||
                          st.standAction == StandPose::Cataclysm || st.standAction == StandPose::AwakenedStrike);
      const float fwdDist = isAtk ? 1.85f : -0.95f;
      const float sideDist = isAtk ? 0.0f : 0.72f;
      const float hoverBase = (spec.standArchetype == StandArchetype::ApocalypseFourArm) ? 2.55f : (isAtk ? 1.45f : 1.78f);
      const float hoverBob = std::sin(t * 3.8f + static_cast<float>(spec.keyLen)) * 0.18f;

      const math::Vec3 stPos{
        st.x + fwd.x * fwdDist * st.standDeploy + right.x * sideDist * st.standDeploy,
        st.y + hoverBase * st.standDeploy + hoverBob,
        st.z + fwd.z * fwdDist * st.standDeploy + right.z * sideDist * st.standDeploy
      };
      rt.standWorldPos = stPos;

      const float popScale = 0.25f + 0.75f * st.standDeploy;
      const float finalStScale = (st.standAction == StandPose::Shatter) ? std::max(0.05f, popScale * (1.0f - st.segProgress * 0.85f)) : popScale;
      const float svox = CHAR_VOX * spec.standScale;

      float stTorRx = 0, stTorRy = 0, stTorRz = 0;
      float stLShRx = -0.35f, stLShRy = 0, stLShRz = 0.35f, stLFoRx = -0.6f;
      float stRShRx = -0.35f, stRShRy = 0, stRShRz = -0.35f, stRFoRx = -0.6f;
      float exLShRx = -0.5f, exLShRz = 0.65f, exRShRx = -0.5f, exRShRz = -0.65f;
      bool showBarrage = false;
      bool isCataclysm = false;

      switch (st.standAction) {
        case StandPose::Summon:
          stTorRx = -0.22f; stLShRx = -0.9f; stLShRz = 0.85f; stRShRx = -0.9f; stRShRz = -0.85f;
          break;
        case StandPose::HoverGuard:
          stTorRy = std::sin(t * 2.1f) * 0.14f;
          stLShRx = -0.95f; stLShRy = 0.45f; stLShRz = 0.4f; stLFoRx = -1.1f;
          stRShRx = -0.95f; stRShRy = -0.45f; stRShRz = -0.4f; stRFoRx = -1.1f;
          break;
        case StandPose::Barrage:
        case StandPose::AwakenedStrike: {
          const float alt = std::sin(t * 44.0f);
          stTorRx = 0.25f; stTorRy = alt * 0.35f;
          stLShRx = -1.55f + alt * 0.55f; stLShRz = 0.25f; stLFoRx = -0.25f - std::max(0.0f, -alt) * 0.9f;
          stRShRx = -1.55f - alt * 0.55f; stRShRz = -0.25f; stRFoRx = -0.25f - std::max(0.0f, alt) * 0.9f;
          exLShRx = -1.5f - alt * 0.6f; exLShRz = 0.45f;
          exRShRx = -1.5f + alt * 0.6f; exRShRz = -0.45f;
          showBarrage = true;
          break;
        }
        case StandPose::HeavyStrike:
        case StandPose::DrillSurge: {
          const float lunge = std::sin(t * 12.0f) * 0.25f;
          stTorRx = 0.35f; stTorRy = -0.45f;
          stRShRx = -1.75f + lunge; stRShRz = -0.15f; stRFoRx = -0.1f;
          stLShRx = -1.55f - lunge; stLShRz = 0.2f; stLFoRx = -0.15f;
          break;
        }
        case StandPose::BeamCast:
        case StandPose::DomainPulse:
        case StandPose::TimeCone:
          stTorRx = -0.16f;
          stLShRx = -1.55f; stLShRy = 0.2f; stLShRz = 0.35f; stLFoRx = -0.15f;
          stRShRx = -1.55f; stRShRy = -0.2f; stRShRz = -0.35f; stRFoRx = -0.15f;
          break;
        case StandPose::Cataclysm:
          stTorRx = -0.24f;
          stLShRx = -2.45f; stLShRz = 0.65f; stRShRx = -2.45f; stRShRz = -0.65f;
          exLShRx = -1.45f; exLShRz = 0.95f; exRShRx = -1.45f; exRShRz = -0.95f;
          showBarrage = true;
          isCataclysm = true;
          break;
        case StandPose::Shatter:
          stTorRx = std::sin(t * 45.0f) * 0.25f; stTorRy = t * 4.5f; stTorRz = std::cos(t * 39.0f) * 0.25f;
          stLShRx = -1.9f; stLShRz = 1.1f; stRShRx = -1.9f; stRShRz = -1.1f;
          break;
        default: break;
      }

      const math::Mat4 mStRoot = math::translate(stPos) * math::rotateY(st.rotY) * math::scale(finalStScale);
      const math::Mat4 mStTorso = mStRoot * math::eulerXYZ(stTorRx, stTorRy, stTorRz);
      const float headY = (spec.standArchetype == StandArchetype::ApocalypseFourArm ? 11.0f : 8.0f) * svox;
      const math::Mat4 mStHead = mStTorso * math::translate(0, headY, 0);

      const float stEmissiveScale = 0.72f + st.auraIntensity * 0.24f + st.awakened * 0.42f;
      const math::Vec4 stTint{
        st.awakened > 0.25f ? (0.95f + st.awakened * 0.45f) : 1.0f,
        st.awakened > 0.25f ? (0.90f + st.awakened * 0.38f) : 1.0f,
        st.awakened > 0.25f ? (0.85f + st.awakened * 0.35f) : 1.0f,
        stEmissiveScale
      };
      const math::Vec4 stTransTint{stTint.x, stTint.y, stTint.z, 0.56f};

      out.opaqueDraws.push_back({meshes.standTorso, mStTorso, stTint, true});
      out.translucentDraws.push_back({meshes.standTorso, mStTorso, stTransTint, false});
      out.opaqueDraws.push_back({meshes.standHead, mStHead, stTint, true});

      const float xDist = (spec.standArchetype == StandArchetype::ApocalypseFourArm ? 10.0f : 7.5f) * svox;
      const float yArm = (spec.standArchetype == StandArchetype::ApocalypseFourArm ? 9.0f : 6.0f) * svox;
      const float drillSpin = (spec.standArchetype == StandArchetype::DrillTitan) ? (t * (st.standAction == StandPose::DrillSurge ? 28.0f : 9.0f)) : 0.0f;

      const math::Mat4 mSLSh = mStTorso * math::translate(-xDist, yArm, 0) * math::eulerXYZ(stLShRx, stLShRy, stLShRz);
      const math::Mat4 mSLFo = mSLSh * math::translate(0, -7.0f * svox, 0) * math::rotateX(stLFoRx) * math::rotateY(drillSpin);
      const math::Mat4 mSRSh = mStTorso * math::translate( xDist, yArm, 0) * math::eulerXYZ(stRShRx, stRShRy, stRShRz);
      const math::Mat4 mSRFo = mSRSh * math::translate(0, -7.0f * svox, 0) * math::rotateX(stRFoRx) * math::rotateY(-drillSpin);

      out.opaqueDraws.push_back({meshes.standUpperArm, mSLSh, stTint, true});
      out.opaqueDraws.push_back({meshes.standForearm,  mSLFo, stTint, true});
      out.opaqueDraws.push_back({meshes.standUpperArm, mSRSh, stTint, true});
      out.opaqueDraws.push_back({meshes.standForearm,  mSRFo, stTint, true});

      // Memen's Extra Lower Arms!
      if (meshes.standExtraUpper != voxel::INVALID_MESH) {
        const math::Mat4 mExL = mStTorso * math::translate(-xDist, 3.0f * svox, -1.8f * svox) * math::eulerXYZ(exLShRx, 0, exLShRz);
        const math::Mat4 mExLFo = mExL * math::translate(0, -7.0f * svox, 0) * math::rotateX(-0.45f);
        const math::Mat4 mExR = mStTorso * math::translate( xDist, 3.0f * svox, -1.8f * svox) * math::eulerXYZ(exRShRx, 0, exRShRz);
        const math::Mat4 mExRFo = mExR * math::translate(0, -7.0f * svox, 0) * math::rotateX(-0.45f);
        out.opaqueDraws.push_back({meshes.standExtraUpper, mExL, stTint, true});
        out.opaqueDraws.push_back({meshes.standExtraFore,  mExLFo, stTint, true});
        out.opaqueDraws.push_back({meshes.standExtraUpper, mExR, stTint, true});
        out.opaqueDraws.push_back({meshes.standExtraFore,  mExRFo, stTint, true});
      }

      // Rotating Stand Halo / Gear Ring
      if (meshes.standHalo != voxel::INVALID_MESH) {
        const float hSpin = t * (st.standAction == StandPose::Cataclysm ? 3.8f : 1.2f);
        out.opaqueDraws.push_back({meshes.standHalo, mStTorso * math::translate(0, 7.0f * svox, -7.0f * svox) * math::rotateZ(hSpin), stTint, false});
      }

      // Iconic 8-Fist Barrage Rush Fan (ORA / MUDA!)
      if (showBarrage) {
        const math::Mat4 mBarBase = mStTorso * math::translate(0, 5.0f * svox, 5.0f * svox);
        for (int fi = 0; fi < 8; ++fi) {
          math::Mat4 fm;
          if (isCataclysm) {
            const float a = (static_cast<float>(fi) / 8.0f) * math::PI * 2.0f + t * 5.0f;
            fm = mBarBase * math::translate(std::cos(a) * 1.4f, std::sin(a) * 1.1f, 0.9f + std::sin(t * 14.0f + static_cast<float>(fi)) * 0.5f)
               * math::scale(svox * 5.2f, svox * 5.2f, svox * 10.5f);
          } else {
            const float cyc = std::fmod(t * 16.0f + static_cast<float>(fi) * 0.37f, 1.0f);
            const float sx = (static_cast<float>(fi % 4) - 1.5f) * 0.44f + std::sin(t * 32.0f + static_cast<float>(fi) * 2.0f) * 0.14f;
            const float sy = (static_cast<float>(fi / 4) - 0.5f) * 0.55f + std::cos(t * 29.0f + static_cast<float>(fi)) * 0.14f;
            fm = mBarBase * math::translate(sx, sy, cyc * 1.95f) * math::scale(svox * 3.8f, svox * 3.8f, svox * (7.2f + cyc * 7.0f));
          }
          out.vfxDraws.push_back({VfxGeomKind::Box, fm, {glowCol * 2.2f, 0.72f}});
        }
      }

      // Stand Ground/Hover Seal Ring
      const float rSc = (0.85f + st.standDeploy * 0.4f + std::sin(t * 10.0f) * 0.1f) * 2.1f * spec.standScale;
      out.vfxDraws.push_back({VfxGeomKind::AuraSealXZ, math::translate(stPos.x, stPos.y + 0.05f, stPos.z) * math::rotateY(-t * 3.2f) * math::scale(rSc), {glowCol * 1.5f, 0.52f}});

      // Inject Stand HDR Color Bleeding into 32x16x32 GPU 3D VXGI Radiance Volume!
      const float vxgiInt = (1.6f + st.auraIntensity * 1.2f + st.awakened * 1.5f) * st.standDeploy;
      pushVxgi(stPos + math::Vec3{0, 0.5f, 0}, 12.0f * spec.standScale, glowCol, vxgiInt);
      if (isAtk || spec.id == CharId::Memen || st.awakened > 0.2f) {
        pushBattleLight(stPos + math::Vec3{0, 0.6f, 0}, 20.0f, glowCol, 3.8f + st.auraIntensity * 2.4f);
      }
    }
  }

  // 4. Deterministic Timeline VFX Events + Active Combat Debris Impulse + VXGI Bursts!
  float extraShake = 0.0f;
  math::Vec3 burstOrigin{0, 2, 0};
  float burstStrength = 0.0f;
  math::Vec3 burstColor{1.0f, 0.45f, 0.15f};

  for (const auto& ev : getVfxEvents()) {
    if (t < ev.t || t > ev.t + ev.duration) continue;
    const float localT = t - ev.t;
    const float u = std::clamp(localT / std::max(0.01f, ev.duration), 0.0f, 1.0f);
    const float fade = std::sin(u * math::PI);
    const math::Vec3 orig{ev.origin[0], ev.origin[1], ev.origin[2]};
    const math::Vec3 tgt = ev.hasTarget ? math::Vec3{ev.target[0], ev.target[1], ev.target[2]} : (orig + math::Vec3{0, 0, 5});
    const math::Vec3 colA = math::hexToLinear(ev.color);
    const math::Vec3 colB = math::hexToLinear(ev.secondaryColor);
    const float sc = ev.scale;

    // Feed bright VFX into 3D VXGI Radiance Volume & dynamic battle lights!
    pushVxgi(orig + math::Vec3{0, 1.5f, 0}, 15.0f * sc, colA, 2.8f * fade);
    if (fade > 0.25f) {
      pushBattleLight(orig + math::Vec3{0, 2.0f, 0}, 24.0f, colA, 5.5f * fade);
    }

    switch (ev.type) {
      case VfxType::Shockwave:
      case VfxType::DrillQuake: {
        const float r = (0.8f + u * 11.5f) * sc;
        out.vfxDraws.push_back({VfxGeomKind::Ring, math::translate(orig.x, orig.y + 0.15f, orig.z) * math::scale(r, 1.0f, r), {colA * 2.2f, (1.0f - u) * 0.85f}});
        out.vfxDraws.push_back({VfxGeomKind::Ring, math::translate(orig.x, orig.y + 0.35f, orig.z) * math::scale(r * 0.65f, 1.0f, r * 0.65f), {colB * 1.9f, (1.0f - u) * 0.65f}});
        extraShake = std::max(extraShake, (1.0f - u) * 0.35f);
        if (1.0f - u > burstStrength) { burstStrength = 1.0f - u; burstOrigin = orig; burstColor = colA; }
        break;
      }
      case VfxType::StandAuraBurst: {
        for (int i = 0; i < 4; ++i) {
          const float r = (1.0f + u * 3.8f + static_cast<float>(i) * 0.45f) * sc;
          const float h = 0.3f + static_cast<float>(i) * 1.25f + u * 2.2f;
          out.vfxDraws.push_back({VfxGeomKind::Ring, math::translate(orig.x, orig.y + h, orig.z) * math::rotateY(t * 4.0f + static_cast<float>(i)) * math::scale(r, 1.0f, r), {colA * 1.85f, fade * 0.72f}});
        }
        break;
      }
      case VfxType::CrimsonSpikes: {
        for (int i = 0; i < 8; ++i) {
          const float frac = static_cast<float>(i + 1) / 8.0f;
          const math::Vec3 p = math::lerp(orig, tgt, frac);
          const float grow = std::clamp((u * 1.6f - frac * 0.45f) * 2.5f, 0.0f, 1.0f);
          if (grow > 0.02f) {
            const float h = (1.6f + std::sin(static_cast<float>(i) * 1.9f) * 0.7f) * sc * grow;
            out.vfxDraws.push_back({VfxGeomKind::Cone, math::translate(p.x, 0.0f, p.z) * math::rotateZ(std::sin(static_cast<float>(i)) * 0.25f) * math::scale(0.55f * sc, h, 0.55f * sc), {colA * 2.1f, fade * 0.9f}});
          }
        }
        break;
      }
      case VfxType::PrismLasers:
      case VfxType::AwakeningBeam: {
        const float thick = (ev.type == VfxType::AwakeningBeam ? 0.85f : 0.22f) * sc * (0.4f + 0.6f * fade);
        out.vfxDraws.push_back({VfxGeomKind::Box, math::alignYAxis(orig, tgt, thick, thick), {colA * 2.5f, fade * 0.92f}});
        out.vfxDraws.push_back({VfxGeomKind::Box, math::alignYAxis(orig, tgt, thick * 0.42f, thick * 0.42f), {math::Vec3{1.0f, 0.98f, 0.95f} * 3.0f, fade}});
        if (ev.type == VfxType::PrismLasers) {
          for (int k = -1; k <= 1; k += 2) {
            const math::Vec3 sideMid = (orig + tgt) * 0.5f + math::Vec3{static_cast<float>(k) * 3.5f, 2.2f, 0};
            out.vfxDraws.push_back({VfxGeomKind::Box, math::alignYAxis(orig, sideMid, thick * 0.6f, thick * 0.6f), {colB * 2.0f, fade * 0.78f}});
            out.vfxDraws.push_back({VfxGeomKind::Box, math::alignYAxis(sideMid, tgt, thick * 0.6f, thick * 0.6f), {colB * 2.0f, fade * 0.78f}});
          }
        } else {
          extraShake = std::max(extraShake, fade * 0.45f);
          burstStrength = std::max(burstStrength, fade * 1.4f);
          burstOrigin = tgt;
          burstColor = colA;
        }
        break;
      }
      case VfxType::PhantomSlash: {
        for (int i = 0; i < 3; ++i) {
          const float ang = static_cast<float>(i - 1) * 0.55f + u * 0.8f;
          out.vfxDraws.push_back({VfxGeomKind::Box, math::translate(orig.x, orig.y + 1.4f, orig.z) * math::eulerXYZ(0.3f, ang, 0.65f) * math::scale(4.6f * sc, 0.14f, 0.55f), {colA * 2.4f, fade * 0.88f}});
        }
        break;
      }
      case VfxType::MeltEruption: {
        for (int i = 0; i < 6; ++i) {
          const float a = (static_cast<float>(i) / 6.0f) * math::PI * 2.0f + localT * 0.6f;
          const float rad = (1.2f + u * 4.5f) * sc;
          const float h = (2.8f + std::sin(t * 8.0f + static_cast<float>(i)) * 0.8f) * fade * sc;
          out.vfxDraws.push_back({VfxGeomKind::Cone, math::translate(orig.x + std::cos(a) * rad, 0.0f, orig.z + std::sin(a) * rad) * math::scale(0.8f * sc, h, 0.8f * sc), {colA * 2.3f, fade * 0.88f}});
        }
        break;
      }
      case VfxType::WestBarrier: {
        out.vfxDraws.push_back({VfxGeomKind::Box, math::translate(orig.x, orig.y + 2.2f, orig.z) * math::scale(6.8f * sc, 4.4f * sc, 0.25f), {colA * 1.75f, fade * 0.48f}});
        out.vfxDraws.push_back({VfxGeomKind::Ring, math::translate(orig.x, orig.y + 2.2f, orig.z + 0.2f) * math::rotateX(math::PI * 0.5f) * math::scale(2.8f * sc), {colB * 2.2f, fade * 0.82f}});
        break;
      }
      case VfxType::ChronoCone: {
        const float r = 7.5f * sc * (0.4f + 0.6f * fade);
        out.vfxDraws.push_back({VfxGeomKind::Ring, math::translate(orig.x, 0.12f, orig.z) * math::rotateY(t * 2.5f) * math::scale(r, 1.0f, r), {colA * 2.0f, fade * 0.78f}});
        out.vfxDraws.push_back({VfxGeomKind::Cone, math::translate(orig.x, 0.0f, orig.z) * math::rotateY(-t * 1.8f) * math::scale(r * 1.3f, 8.5f * sc, r * 1.3f), {colA * 1.35f, fade * 0.26f}});
        break;
      }
      case VfxType::MemenCataclysm:
      case VfxType::SkyRift: {
        // Obsidian void core elevated at y = orig.y + 4.6 so Stand-Cam framing stays unobstructed!
        const float coreR = (1.6f + fade * 2.8f) * sc;
        const math::Vec3 corePos = orig + math::Vec3{0, 4.6f, 0};
        out.vfxDraws.push_back({VfxGeomKind::Ring, math::translate(corePos) * math::rotateX(t * 2.4f) * math::rotateY(t * 1.8f) * math::scale(coreR * 1.55f), {colA * 2.4f, fade * 0.88f}});
        out.vfxDraws.push_back({VfxGeomKind::Ring, math::translate(corePos) * math::rotateZ(t * 2.1f) * math::scale(coreR * 1.2f), {colB * 2.1f, fade * 0.75f}});
        out.vfxDraws.push_back({VfxGeomKind::Ring, math::translate(orig.x, 0.18f, orig.z) * math::scale((2.0f + u * 15.0f) * sc), {colA * 2.2f, (1.0f - u) * 0.85f}});
        extraShake = std::max(extraShake, fade * 0.55f);
        burstStrength = std::max(burstStrength, fade * 1.8f);
        burstOrigin = orig + math::Vec3{0, 1.5f, 0};
        burstColor = colA;
        break;
      }
      case VfxType::BarrageClash:
      case VfxType::HitSparks: {
        for (int i = 0; i < 6; ++i) {
          const float a = static_cast<float>(i) * 1.047f + t * 14.0f;
          const float r = (0.5f + std::fmod(t * 5.0f + static_cast<float>(i) * 0.23f, 1.0f) * 2.6f) * sc;
          const math::Vec3 p = orig + math::Vec3{std::cos(a) * r, 1.5f + std::sin(a * 2.0f) * 0.8f, std::sin(a) * r};
          out.vfxDraws.push_back({VfxGeomKind::Box, math::translate(p) * math::eulerXYZ(a, t * 8.0f, a) * math::scale(0.32f * sc), {(i % 2 == 0 ? colA : colB) * 2.4f, fade * 0.9f}});
        }
        extraShake = std::max(extraShake, fade * 0.24f);
        break;
      }
      case VfxType::Onomatopoeia: {
        if (ev.label && ev.label[0] != '\0') {
          const std::string key = std::string(ev.label) + "_" + std::to_string(ev.color);
          auto it = assets.onomatopoeiaMeshes.find(key);
          if (it != assets.onomatopoeiaMeshes.end()) {
            const float pop = std::min(1.0f, u * 5.0f) * (1.0f - std::max(0.0f, (u - 0.8f) * 5.0f));
            const float vib = std::sin(t * 34.0f) * 0.08f;
            const math::Mat4 om = math::translate(orig.x + vib, orig.y + u * 0.75f, orig.z) * math::scale(sc * pop * 1.15f);
            out.opaqueDraws.push_back({it->second, om, {1.0f, 1.0f, 1.0f, 1.4f}, false});
          }
        }
        break;
      }
      default: break;
    }
  }

  // 5. Evaluate CameraDirector (Cinematic / Stand-Cam / Free-Cam)
  float dofFocus = 12.0f, dofBokeh = 0.0f, camRoll = 0.0f;

  if (camMode_ == CameraMode::Free) {
    camPos_ = {
      freeTarget_.x + std::sin(freeYaw_) * std::cos(freePitch_) * freeDist_,
      std::max(0.5f, freeTarget_.y + std::sin(freePitch_) * freeDist_),
      freeTarget_.z + std::cos(freeYaw_) * std::cos(freePitch_) * freeDist_
    };
    camLook_ = freeTarget_;
    camFov_ = 48.0f;
    dofFocus = freeDist_;
    dofBokeh = 0.0f;
  } else if (camMode_ == CameraMode::StandCam && standTargetIdx_ >= 0 && standTargetIdx_ < static_cast<int32_t>(CHARACTER_COUNT) && charState_[standTargetIdx_].charVisible) {
    const auto& rt = charState_[standTargetIdx_];
    const auto& sp = CHARACTER_SPECS[standTargetIdx_];
    const bool useStand = rt.standVisible;
    const math::Vec3 anchor = useStand ? rt.standWorldPos : rt.prevPos;
    const float baseYaw = rt.lastRotY + standYawOffset_;
    const float sc = useStand ? sp.standScale : sp.heightScale;

    const math::Vec3 fwd{std::sin(baseYaw), 0, std::cos(baseYaw)};
    const math::Vec3 right{std::cos(baseYaw), 0, -std::sin(baseYaw)};

    const float distBack = 4.3f * sc;
    const float sideShift = 1.75f * sc;
    const float heightOff = (useStand ? 1.55f : 2.2f) * sc + standPitchOffset_ * 2.2f;

    math::Vec3 desiredPos{
      anchor.x - fwd.x * distBack + right.x * sideShift,
      std::max(0.75f, anchor.y + heightOff),
      anchor.z - fwd.z * distBack + right.z * sideShift
    };
    const math::Vec3 desiredLook{
      anchor.x + fwd.x * 4.8f,
      std::max(0.6f, anchor.y + (useStand ? 0.25f : 1.35f) - standPitchOffset_ * 1.4f),
      anchor.z + fwd.z * 4.8f
    };
    if (extraShake > 0.001f) {
      desiredPos.x += std::sin(t * 71.3f) * extraShake * 0.7f;
      desiredPos.y += std::cos(t * 63.1f) * extraShake * 0.7f;
    }

    const float alpha = (snapCamera || bigJump) ? 1.0f : std::min(1.0f, 1.0f - std::exp(-8.5f * clampedDt));
    camPos_ = math::lerp(camPos_, desiredPos, alpha);
    camLook_ = math::lerp(camLook_, desiredLook, alpha);
    camFov_ = math::lerpf(camFov_, 54.0f, alpha);
    dofFocus = math::length(camPos_ - anchor);
    dofBokeh = 0.42f;
  } else {
    // Cinematic Timeline Shot Mode
    const auto& shots = getCameraShots();
    const CameraShot* shot = &shots.back();
    for (size_t i = 0; i < shots.size(); ++i) {
      if (t >= shots[i].start && t < shots[i].end) { shot = &shots[i]; break; }
      if (i == 0 && t < shots[i].start) { shot = &shots[i]; break; }
    }
    const float span = std::max(0.001f, shot->end - shot->start);
    const float u = easeValue((t - shot->start) / span, shot->ease);

    const float px = math::lerpf(shot->posStart[0], shot->posEnd[0], u);
    const float py = std::max(0.45f, math::lerpf(shot->posStart[1], shot->posEnd[1], u));
    const float pz = math::lerpf(shot->posStart[2], shot->posEnd[2], u);
    const float lx = math::lerpf(shot->lookStart[0], shot->lookEnd[0], u);
    const float ly = math::lerpf(shot->lookStart[1], shot->lookEnd[1], u);
    const float lz = math::lerpf(shot->lookStart[2], shot->lookEnd[2], u);

    const float shakeMag = shot->shake + extraShake;
    const float sx = (shakeMag > 0.001f) ? (std::sin(t * 71.3f) * 0.6f + std::cos(t * 113.7f) * 0.4f) * shakeMag : 0.0f;
    const float sy = (shakeMag > 0.001f) ? (std::cos(t * 63.1f) * 0.6f + std::sin(t * 97.9f) * 0.4f) * shakeMag : 0.0f;

    camPos_ = {px + sx, std::max(0.42f, py + sy), pz};
    camLook_ = {lx, ly, lz};
    camFov_ = math::lerpf(shot->fovStart, shot->fovEnd, u);
    camRoll = math::lerpf(shot->rollStart, shot->rollEnd, u);
    dofFocus = (shot->dofFocus > 0.0f) ? shot->dofFocus : math::length(camPos_ - camLook_);
    dofBokeh = shot->dofBokeh;
  }

  // 6. Visual Grading Cues (JoJo hue/sat, radial blur, chromatic, speedlines, shockwave, flash)
  float hueShift = 0.0f, saturation = 1.08f, radialBlur = 0.0f, chromatic = 0.0f, speedlines = 0.0f, flash = 0.0f;
  float shockX = 0.5f, shockY = 0.5f, shockStrength = 0.0f, shockPhase = 0.0f;
  float storyTimeScale = 1.0f;

  for (const auto& cue : getVisualGradeCues()) {
    if (t >= cue.start && t <= cue.end) {
      const float span = std::max(0.01f, cue.end - cue.start);
      const float u = (t - cue.start) / span;
      const float envW = std::min(1.0f, u * 5.0f) * std::min(1.0f, (1.0f - u) * 5.0f);
      const float flashW = std::max(0.0f, 1.0f - u * 4.2f);
      hueShift += cue.hueShift * envW;
      saturation = std::max(saturation, 1.08f + (cue.saturation - 1.08f) * envW);
      radialBlur = std::max(radialBlur, cue.radialBlur * envW);
      chromatic = std::max(chromatic, cue.chromatic * envW);
      speedlines = std::max(speedlines, cue.speedlines * envW);
      flash = std::max(flash, cue.flash * flashW);
      if (cue.timeScale < storyTimeScale) storyTimeScale = cue.timeScale;
      if (cue.hasShock) {
        shockStrength = std::max(shockStrength, cue.shockStrength * (1.0f - u));
        shockPhase = u * 0.95f;
        shockX = cue.shockX;
        shockY = cue.shockY;
      }
    }
  }
  out.effectiveTimeScale = storyTimeScale;

  // 7. Assemble FrameUBO, VxgiUBO, and 65,536-Debris Push Constants
  math::Vec3 upVec{0.0f, 1.0f, 0.0f};
  if (std::abs(camRoll) > 0.0005f) {
    upVec = {std::sin(camRoll), std::cos(camRoll), 0.0f};
  }
  const math::Mat4 view = math::lookAt(camPos_, camLook_, upVec);
  const math::Mat4 proj = math::perspectiveVulkan(camFov_, aspect, NEAR_PLANE, FAR_PLANE);
  const math::Mat4 vp = proj * view;

  const math::Vec3 sunEye = env.sunDir * 38.0f;
  const math::Mat4 lightView = math::lookAt(sunEye, {0.0f, 1.5f, -3.0f}, {0.0f, 1.0f, 0.0f});
  const math::Mat4 lightProj = math::orthoVulkan(-28.0f, 28.0f, -28.0f, 28.0f, 4.0f, 92.0f);

  out.frameUbo.viewProj = vp;
  out.frameUbo.invViewProj = math::invertMat4(vp);
  out.frameUbo.lightViewProj = lightProj * lightView;
  out.frameUbo.cameraPos = {camPos_, t};
  out.frameUbo.sunDirIntensity = {env.sunDir, env.sunIntensity};
  out.frameUbo.sunColorPhase = {env.sunColor, static_cast<float>(env.phase)};
  out.frameUbo.skyTopColor = {env.skyTop, env.godRayIntensity};
  out.frameUbo.skyHorizonColor = {env.skyHorizon, env.destructionLevel};
  out.frameUbo.fogColorDensity = {env.fogColor, env.fogDensity};
  out.frameUbo.ambientColorInt = {env.ambientColor, env.ambientIntensity};
  out.frameUbo.rimColorInt = {env.rimColor, env.rimIntensity};
  out.frameUbo.gradeParams0 = {hueShift, saturation, radialBlur, chromatic};
  out.frameUbo.gradeParams1 = {speedlines, flash, env.skyRiftIntensity, env.lightningFlash};
  out.frameUbo.dofParams = {dofFocus, dofBokeh, NEAR_PLANE, FAR_PLANE};
  out.frameUbo.screenParams = {static_cast<float>(renderW), static_cast<float>(renderH), 0.0f, 1.08f};
  out.frameUbo.shockParams = {shockX, shockY, shockStrength, shockPhase};
  out.frameUbo.ep2EnvParams = {0.0f, 0.0f, 0.0f, 0.0f};
  out.cameraPosOut = camPos_;
  out.cameraLookOut = camLook_;

  // Fill 32x16x32 VXGI Radiance Volume UBO
  if (env.skyRiftIntensity > 0.05f) {
    pushVxgi({0.0f, 18.0f, -6.0f}, 24.0f, {2.4f, 0.25f, 0.12f}, env.skyRiftIntensity * 2.2f);
  }
  out.vxgiUbo.gridMinSize = {-28.0f, 0.0f, -28.0f, static_cast<float>(vxgiCount)};
  out.vxgiUbo.gridExtent = {56.0f, 24.0f, 56.0f, env.destructionLevel};
  out.vxgiUbo.skyTopBounce = {env.skyHorizon * 0.65f + env.ambientColor * 0.45f, t};
  out.vxgiUbo.fissureGlow = {math::hexToLinear(0xff4a1eu), env.destructionLevel > 0.15f ? env.destructionLevel : 0.0f};
  out.vxgiEmitterCount = vxgiCount;

  // Fill 65,536-Voxel GPU Compute Debris Push Constants
  const float dawnSettle = (t >= 342.0f) ? std::clamp((t - 342.0f) / 10.0f, 0.0f, 1.0f) : 0.0f;
  out.debrisPush.timeParams = {clampedDt, t, env.destructionLevel, env.skyRiftIntensity};
  out.debrisPush.burstPosStr = {burstOrigin, burstStrength};
  out.debrisPush.burstColor = {burstColor, (needsDebrisReset_ || bigJump) ? 1.0f : 0.0f};
  out.debrisPush.particleCount = 65536u;
  out.debrisPush.dawnSettle = dawnSettle;
  out.debrisPush.activeRatio = std::clamp(activeDebrisRatio, 0.25f, 1.0f);
  out.debrisPush.pad0 = 0.0f;
  needsDebrisReset_ = false;
}

} // namespace ie10::story
