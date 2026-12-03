#include "audio/NativeSynthAudio.hpp"
#include "ep2/Ep2Engine.hpp"
#include "ep2/PbrMeshBuilder.hpp"
#include "story/StoryEngine.hpp"
#include "voxel/VoxelSceneBuilder.hpp"
#include "vulkan/VulkanRenderer.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

bool writePpm(const std::string& path, const std::vector<uint8_t>& rgba, uint32_t w, uint32_t h) {
  std::ofstream f(path, std::ios::binary);
  if (!f) return false;
  f << "P6\n" << w << " " << h << "\n255\n";
  std::vector<uint8_t> rgb(static_cast<size_t>(w) * h * 3u);
  for (size_t i = 0, n = static_cast<size_t>(w) * h; i < n; ++i) {
    rgb[i * 3 + 0] = rgba[i * 4 + 0];
    rgb[i * 3 + 1] = rgba[i * 4 + 1];
    rgb[i * 3 + 2] = rgba[i * 4 + 2];
  }
  f.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
  return f.good();
}

double computeMeanLuma(const std::vector<uint8_t>& rgba) {
  double sum = 0.0;
  const size_t n = rgba.size() / 4;
  for (size_t i = 0; i < n; ++i) {
    sum += 0.2126 * rgba[i * 4 + 0] + 0.7152 * rgba[i * 4 + 1] + 0.0722 * rgba[i * 4 + 2];
  }
  return n > 0 ? sum / static_cast<double>(n) : 0.0;
}

} // namespace

int main(int argc, char** argv) {
  const std::string outDir = (argc > 1) ? argv[1] : "test-artifacts/native-vulkan";
  std::error_code dirEc;
  std::filesystem::create_directories(outDir, dirEc);

  // 1. Build Episode 1 (Voxel) & Episode 2 (High-Poly PBR + 512x512x12 Texture Arrays)
  const auto t0 = std::chrono::steady_clock::now();
  std::printf("[QA] Building Episode 1 voxel assets...\n");
  const auto assets = ie10::voxel::buildAllVoxelAssets();
  const auto t1 = std::chrono::steady_clock::now();
  std::printf("[QA] Ep1 built in %.0fms: totalVoxels=%u, opaqueVerts=%zu, opaqueTris=%zu, meshes=%zu\n",
              std::chrono::duration<double, std::milli>(t1 - t0).count(),
              assets.totalVoxels, assets.allOpaqueVerts.size(), assets.allOpaqueIndices.size() / 3,
              assets.meshes.size());

  if (assets.totalVoxels < 80000u) {
    std::fprintf(stderr, "[QA FAIL] Expected >= 80,000 Ep1 micro-voxels, got %u\n", assets.totalVoxels);
    return 1;
  }

  std::printf("[QA] Building Episode 2 PBR assets (12 stages, 11 fighters, 512x512x12 PBR arrays)...\n");
  const auto ep2Assets = ie10::ep2::buildAllEp2Assets(512u);
  const auto t2 = std::chrono::steady_clock::now();
  std::printf("[QA] Ep2 built in %.0fms: opaqueVerts=%zu, opaqueTris=%zu, transTris=%zu, meshes=%zu, tex=%ux%ux%u (%u mips)\n",
              std::chrono::duration<double, std::milli>(t2 - t1).count(),
              ep2Assets.allOpaqueVerts.size(), ep2Assets.allOpaqueIndices.size() / 3,
              ep2Assets.allTransIndices.size() / 3, ep2Assets.meshes.size(),
              ep2Assets.textureBank.baseSize, ep2Assets.textureBank.baseSize,
              ep2Assets.textureBank.layerCount, ep2Assets.textureBank.mipLevels);

  // Structural asset invariants
  if (ie10::ep2::EP2_STAGE_COUNT < 10u || ie10::ep2::EP2_BATTLE_COUNT < 5u) {
    std::fprintf(stderr, "[QA FAIL] Episode 2 must have >=10 stages and >=5 battles!\n");
    return 1;
  }
  for (uint32_t s = 0; s < ie10::ep2::EP2_STAGE_COUNT; ++s) {
    const auto& st = ep2Assets.stages[s];
    if (st.staticMesh == ie10::ep2::EP2_INVALID_MESH || st.destructibles.size() < 16u) {
      std::fprintf(stderr, "[QA FAIL] Ep2 Stage %02u invalid staticMesh or too few destructibles (%zu)\n",
                   s + 1u, st.destructibles.size());
      return 1;
    }
  }

  // 2. Episode 2 Full-Timeline Automated Invariant Suite (18,000 samples @ 50Hz across 360.0s)
  {
    ie10::ep2::Ep2Engine ep2InvEngine;
    ie10::story::FrameSceneOutput invOut;
    std::array<bool, ie10::ep2::EP2_STAGE_COUNT> stageVisited{};
    std::array<bool, ie10::ep2::EP2_BATTLE_COUNT> battleVisited{};
    std::array<uint32_t, ie10::ep2::EP2_STAGE_COUNT> maxFracturedPerStage{};
    std::array<uint32_t, ie10::ep2::EP2_STAGE_COUNT> totalBlocksPerStage{};
    std::array<uint32_t, ie10::ep2::EP2_BATTLE_COUNT> activeStrikeFramesPerBattle{};
    uint32_t totalFoleyEvents = 0u;
    float maxCameraShake = 0.0f;
    float maxCamSecondDiff = 0.0f;
    uint32_t maxSimultaneousStrikes = 0u;

    ie10::math::Vec3 p0{0, 0, 0}, p1{0, 0, 0};
    uint32_t shot0 = 0xFFFFFFFFu, shot1 = 0xFFFFFFFFu;
    uint32_t stage0 = 0xFFFFFFFFu, stage1 = 0xFFFFFFFFu;

    constexpr int TOTAL_STEPS = 18000; // 360.0s / 0.02s
    constexpr float STEP_DT = 0.02f;
    for (int step = 0; step < TOTAL_STEPS; ++step) {
      const float t = static_cast<float>(step) * STEP_DT;
      ep2InvEngine.evaluateFrame(ep2Assets, t, STEP_DT, 1386.0f / 640.0f, 1386u, 640u, 1.0f, step == 0, invOut);

      if (invOut.episodeIndex != 2u) {
        std::fprintf(stderr, "[QA FAIL] Ep2 invariant: episodeIndex=%u at t=%.2f\n", invOut.episodeIndex, t);
        return 1;
      }
      if (invOut.cameraShakeAmplitude != 0.0f) {
        std::fprintf(stderr, "[QA FAIL] Ep2 invariant VIOLATION: cameraShakeAmplitude=%.6f at t=%.2f (must be strictly 0.0)\n",
                     invOut.cameraShakeAmplitude, t);
        return 1;
      }
      maxCameraShake = std::max(maxCameraShake, std::abs(invOut.cameraShakeAmplitude));

      if (!std::isfinite(invOut.cameraPosOut.x) || !std::isfinite(invOut.cameraPosOut.y) || !std::isfinite(invOut.cameraPosOut.z) ||
          !std::isfinite(invOut.cameraLookOut.x) || !std::isfinite(invOut.cameraLookOut.y) || !std::isfinite(invOut.cameraLookOut.z)) {
        std::fprintf(stderr, "[QA FAIL] Ep2 non-finite camera coordinates at t=%.2f\n", t);
        return 1;
      }

      const uint32_t st = invOut.activeStageIndex;
      const uint32_t bt = invOut.activeBattleIndex;
      if (st < ie10::ep2::EP2_STAGE_COUNT) {
        stageVisited[st] = true;
        maxFracturedPerStage[st] = std::max(maxFracturedPerStage[st], invOut.fracturedBlockCount);
        totalBlocksPerStage[st] = std::max(totalBlocksPerStage[st], invOut.totalStageBlocks);
      }
      if (bt < ie10::ep2::EP2_BATTLE_COUNT) {
        battleVisited[bt] = true;
        if (invOut.activeStrikeCount > 0u) activeStrikeFramesPerBattle[bt]++;
      }
      maxSimultaneousStrikes = std::max(maxSimultaneousStrikes, invOut.activeStrikeCount);
      totalFoleyEvents += static_cast<uint32_t>(invOut.ep2AudioEvents.size());

      // Verify smooth C1/C2 camera motion (zero shake jitter) inside continuous shots
      if (step >= 2 && invOut.cameraShotId == shot1 && shot1 == shot0 && st == stage1 && stage1 == stage0) {
        const ie10::math::Vec3 d2 = invOut.cameraPosOut - p1 * 2.0f + p0;
        const float mag = ie10::math::length(d2);
        maxCamSecondDiff = std::max(maxCamSecondDiff, mag);
      }
      p0 = p1; p1 = invOut.cameraPosOut;
      shot0 = shot1; shot1 = invOut.cameraShotId;
      stage0 = stage1; stage1 = st;
    }

    for (uint32_t s = 0; s < ie10::ep2::EP2_STAGE_COUNT; ++s) {
      if (!stageVisited[s]) {
        std::fprintf(stderr, "[QA FAIL] Ep2 stage %02u was never visited!\n", s + 1u);
        return 1;
      }
      if (maxFracturedPerStage[s] < 8u) {
        std::fprintf(stderr, "[QA FAIL] Ep2 stage %02u insufficient real physical destruction: %u/%u fractured\n",
                     s + 1u, maxFracturedPerStage[s], totalBlocksPerStage[s]);
        return 1;
      }
    }
    for (uint32_t b = 0; b < ie10::ep2::EP2_BATTLE_COUNT; ++b) {
      if (!battleVisited[b] || activeStrikeFramesPerBattle[b] < 600u) {
        std::fprintf(stderr, "[QA FAIL] Ep2 battle %u insufficient continuous non-turn-based combat frames (%u)\n",
                     b + 1u, activeStrikeFramesPerBattle[b]);
        return 1;
      }
    }
    if (maxCamSecondDiff > 0.12f) {
      std::fprintf(stderr, "[QA FAIL] Ep2 camera jitter/shake detected: maxCamSecondDiff=%.5f > 0.12\n", maxCamSecondDiff);
      return 1;
    }

    std::printf("[QA EP2 INVARIANTS PASS] 18,000 samples (360.0s) | stages=12/12 | battles=6/6 | cameraShake=%.4f | maxCamD2=%.5f | peakSimultaneousStrikes=%u | foleyEvents=%u\n",
                maxCameraShake, maxCamSecondDiff, maxSimultaneousStrikes, totalFoleyEvents);
    std::printf("[QA EP2 DESTRUCTION] Fractured blocks per stage: ");
    for (uint32_t s = 0; s < ie10::ep2::EP2_STAGE_COUNT; ++s) {
      std::printf("S%02u=%u/%u%s", s + 1u, maxFracturedPerStage[s], totalBlocksPerStage[s], (s + 1u < ie10::ep2::EP2_STAGE_COUNT) ? " " : "\n");
    }
  }

  // 3. Verify Procedural 48kHz Stereo Audio Synthesis (Episode 1 & Episode 2 + Foley + PCM capture)
  {
    ie10::audio::NativeSynthAudio audio;
    audio.setPlaying(true);
    audio.setRecordingCapture(true);
    std::vector<int16_t> pcm(48000 * 2, 0);

    // Episode 1 check
    audio.setEpisode(1u);
    const float ep1Times[5] = {20.0f, 95.0f, 175.0f, 250.0f, 350.0f};
    for (float tt : ep1Times) {
      audio.onSeek(tt);
      audio.setTimeScale(tt == 250.0f ? 0.25f : 1.0f);
      for (int s = 0; s < 8; ++s) audio.syncTimeline(tt + static_cast<float>(s) * 0.125f);
      audio.renderFrames(pcm.data(), 4800);
      double energy = 0.0;
      for (size_t i = 0; i < 4800 * 2; ++i) energy += std::abs(static_cast<double>(pcm[i]));
      if (energy < 1000.0) {
        std::fprintf(stderr, "[QA FAIL] Silent Ep1 audio at t=%.1f (energy=%.1f)\n", tt, energy);
        return 1;
      }
    }

    // Episode 2 check (all 6 battles + dawn + Foley triggers)
    audio.setEpisode(2u);
    const float ep2Times[7] = {15.0f, 75.0f, 135.0f, 195.0f, 255.0f, 315.0f, 354.0f};
    const std::vector<ie10::story::Ep2AudioEvent> sampleFoley = {
      {1u, ie10::story::Ep2FoleyKind::MetalParry, 1.0f, -0.3f},
      {2u, ie10::story::Ep2FoleyKind::GlassShatter, 0.9f, 0.4f},
      {3u, ie10::story::Ep2FoleyKind::ConcreteCollapse, 1.0f, 0.1f},
      {4u, ie10::story::Ep2FoleyKind::ShockwaveBoom, 1.1f, 0.0f},
    };
    for (float tt : ep2Times) {
      audio.onSeek(tt);
      audio.setTimeScale(tt == 315.0f ? 0.5f : 1.0f);
      audio.triggerEp2Events(sampleFoley);
      for (int s = 0; s < 8; ++s) audio.syncTimeline(tt + static_cast<float>(s) * 0.10f);
      audio.renderFrames(pcm.data(), 4800);
      double energy = 0.0;
      for (size_t i = 0; i < 4800 * 2; ++i) energy += std::abs(static_cast<double>(pcm[i]));
      if (energy < 1000.0) {
        std::fprintf(stderr, "[QA FAIL] Silent Ep2 audio at t=%.1f (energy=%.1f)\n", tt, energy);
        return 1;
      }
    }

    std::vector<int16_t> captured(8192);
    const size_t got = audio.popRecordedPcm(captured.data(), captured.size());
    std::printf("[QA] NativeSynthAudio verified for Ep1 (5 acts) + Ep2 (6 battles + dawn + Foley) + PCM capture (%zu samples)\n", got);
    if (got == 0) {
      std::fprintf(stderr, "[QA FAIL] Audio recording ring buffer returned 0 samples\n");
      return 1;
    }
  }

  // 4. Initialize Native Vulkan 1.3 Headless Renderer with Khronos Validation Layers ENABLED!
  constexpr uint32_t W = 1386; // Exact POCO F7 2.165:1 aspect ratio
  constexpr uint32_t H = 640;
  ie10::vk::VulkanRenderer renderer;
  if (!renderer.initHeadless(W, H, true, assets, ep2Assets)) {
    std::fprintf(stderr, "[QA FAIL] VulkanRenderer::initHeadless failed!\n");
    return 1;
  }

  ie10::ep2::Ep2Engine ep2Engine;
  ie10::story::StoryEngine ep1Engine;
  ie10::story::FrameSceneOutput frameOut;

  std::vector<uint8_t> rgba;
  uint32_t rw = 0, rh = 0;

  // 5. Render 13 Episode 2 Vulkan 1.3 Lavapipe PBR Shots (All 12 Stages + Fighter Close-Up Clash)
  struct Ep2ShotSpec {
    const char* name;
    float t;
    ie10::story::CameraMode mode;
    int32_t fighterIdx;
  };
  const Ep2ShotSpec ep2Shots[] = {
    {"ep2_st01_neon_downtown",      18.5f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st02_subway_station",     47.0f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st03_glass_skyscraper",   77.5f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st04_suspension_bridge", 107.0f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st05_steel_foundry",     137.0f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st06_dam_spillway",      167.5f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st07_misty_shrine",      197.0f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st08_crystal_cavern",    227.5f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st09_container_port",    257.0f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st10_rooftop_helipad",   287.0f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st11_orbital_elevator",  317.0f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_st12_core_dawn",         353.5f, ie10::story::CameraMode::Cinematic, -1},
    {"ep2_closeup_clash_st03",      75.5f, ie10::story::CameraMode::StandCam,   0},
  };

  for (const auto& sh : ep2Shots) {
    ep2Engine.resetSimulationState();
    ep2Engine.setCameraMode(sh.mode, sh.fighterIdx);
    // Warm up 4 frames so GPU compute rain/debris bursts & cloth/trails settle cleanly
    for (int step = 0; step < 4; ++step) {
      const float curT = std::max(0.0f, sh.t - (3 - step) * 0.025f);
      ep2Engine.evaluateFrame(ep2Assets, curT, 0.025f, static_cast<float>(W) / static_cast<float>(H), W, H, 1.0f, step == 0, frameOut);
      if (!renderer.renderFrame(frameOut)) {
        std::fprintf(stderr, "[QA FAIL] Ep2 renderFrame failed on %s\n", sh.name);
        return 1;
      }
    }
    if (!renderer.readbackRgba(rgba, rw, rh)) {
      std::fprintf(stderr, "[QA FAIL] Ep2 readbackRgba failed on %s\n", sh.name);
      return 1;
    }
    const double luma = computeMeanLuma(rgba);
    const std::string ppmPath = outDir + "/" + sh.name + ".ppm";
    writePpm(ppmPath, rgba, rw, rh);
    std::printf("[QA EP2 SHOT] %-26s t=%5.1fs | ST=%02u B=%u | brk=%2u/%2u | draws=%3zu+%2zu+%3zu | shake=%.1f | luma=%6.2f\n",
                sh.name, sh.t, frameOut.activeStageIndex + 1u, frameOut.activeBattleIndex + 1u,
                frameOut.fracturedBlockCount, frameOut.totalStageBlocks,
                frameOut.ep2OpaqueDraws.size(), frameOut.ep2TransDraws.size(), frameOut.vfxDraws.size(),
                frameOut.cameraShakeAmplitude, luma);
    if (luma < 12.0 || luma > 235.0) {
      std::fprintf(stderr, "[QA FAIL] Abnormal exposure (meanLuma=%.2f) on %s\n", luma, sh.name);
      return 1;
    }
  }

  // 6. Verify Episode 1 Backward Compatibility (4 Key Shots)
  struct Ep1ShotSpec {
    const char* name;
    float t;
    ie10::story::CameraMode mode;
    int32_t standIdx;
  };
  const Ep1ShotSpec ep1Shots[] = {
    {"vk_01_act1_dusk",             24.0f, ie10::story::CameraMode::Cinematic, -1},
    {"vk_02_act2_four_lieutenants", 104.0f, ie10::story::CameraMode::Cinematic, -1},
    {"vk_04_act4_memen_apocalypse", 242.0f, ie10::story::CameraMode::Cinematic, -1},
    {"vk_06_act5_dawn_finale",      356.0f, ie10::story::CameraMode::Cinematic, -1},
  };

  for (const auto& sh : ep1Shots) {
    ep1Engine.setCameraMode(sh.mode, sh.standIdx);
    for (int step = 0; step < 3; ++step) {
      const float curT = std::max(0.0f, sh.t - (2 - step) * 0.032f);
      ep1Engine.evaluateFrame(assets, curT, 0.016f, static_cast<float>(W) / static_cast<float>(H), W, H, 1.0f, step == 0, frameOut);
      if (!renderer.renderFrame(frameOut)) {
        std::fprintf(stderr, "[QA FAIL] Ep1 renderFrame failed on %s\n", sh.name);
        return 1;
      }
    }
    if (!renderer.readbackRgba(rgba, rw, rh)) {
      std::fprintf(stderr, "[QA FAIL] Ep1 readbackRgba failed on %s\n", sh.name);
      return 1;
    }
    const double luma = computeMeanLuma(rgba);
    writePpm(outDir + "/" + sh.name + ".ppm", rgba, rw, rh);
    std::printf("[QA EP1 SHOT] %-26s t=%5.1fs | chars=%2u stands=%2u | meanLuma=%6.2f\n",
                sh.name, sh.t, frameOut.activeCharacters, frameOut.activeStands, luma);
    if (luma < 10.0 || luma > 235.0) {
      std::fprintf(stderr, "[QA FAIL] Abnormal Ep1 exposure (meanLuma=%.2f) on %s\n", luma, sh.name);
      return 1;
    }
  }

  // 7. Verify Android Vulkan Pre-Rotation UV mapping (modes 1=90CW, 2=180, 3=270CW) on Episode 2!
  {
    ep2Engine.setCameraMode(ie10::story::CameraMode::Cinematic, -1);
    renderer.setTargetDrsScale(1.0f);
    ep2Engine.evaluateFrame(ep2Assets, 167.5f, 0.0f, static_cast<float>(W) / static_cast<float>(H), W, H, 1.0f, true, frameOut);

    renderer.setHeadlessPreRotateMode(0.0f);
    std::vector<uint8_t> refImg;
    uint32_t refW = 0, refH = 0;
    if (!renderer.renderFrame(frameOut) || !renderer.readbackRgba(refImg, refW, refH)) {
      std::fprintf(stderr, "[QA FAIL] Pre-rotation reference render failed\n");
      return 1;
    }

    auto sampleRef = [&](float u, float v, int c) -> float {
      const int x = std::clamp(static_cast<int>(u * static_cast<float>(refW)), 0, static_cast<int>(refW) - 1);
      const int y = std::clamp(static_cast<int>(v * static_cast<float>(refH)), 0, static_cast<int>(refH) - 1);
      return static_cast<float>(refImg[(static_cast<size_t>(y) * refW + x) * 4u + c]);
    };

    for (int mode = 1; mode <= 3; ++mode) {
      renderer.setHeadlessPreRotateMode(static_cast<float>(mode));
      std::vector<uint8_t> rotImg;
      uint32_t rotW = 0, rotH = 0;
      if (!renderer.renderFrame(frameOut) || !renderer.readbackRgba(rotImg, rotW, rotH)) {
        std::fprintf(stderr, "[QA FAIL] Pre-rotation mode %d render failed\n", mode);
        return 1;
      }
      double maeExpected = 0.0;
      double maeOpposite = 0.0;
      size_t samples = 0;
      for (uint32_t y = 24; y < rotH - 24; y += 16) {
        const float vy = (static_cast<float>(y) + 0.5f) / static_cast<float>(rotH);
        for (uint32_t x = 24; x < rotW - 24; x += 16) {
          const float ux = (static_cast<float>(x) + 0.5f) / static_cast<float>(rotW);
          float eu = ux, ev = vy;
          if (mode == 1) { eu = vy; ev = 1.0f - ux; }
          else if (mode == 2) { eu = 1.0f - ux; ev = 1.0f - vy; }
          else if (mode == 3) { eu = 1.0f - vy; ev = ux; }
          const float ou = 1.0f - eu;
          const float ov = 1.0f - ev;
          for (int c = 0; c < 3; ++c) {
            const float px = static_cast<float>(rotImg[(static_cast<size_t>(y) * rotW + x) * 4u + c]);
            maeExpected += std::abs(px - sampleRef(eu, ev, c));
            maeOpposite += std::abs(px - sampleRef(ou, ov, c));
            ++samples;
          }
        }
      }
      maeExpected /= static_cast<double>(samples);
      maeOpposite /= static_cast<double>(samples);
      std::printf("[QA PREROT] mode=%d | maeExpected=%5.2f | mae180Flipped=%5.2f\n", mode, maeExpected, maeOpposite);
      if (maeExpected > 6.0 || maeExpected >= maeOpposite * 0.35) {
        std::fprintf(stderr, "[QA FAIL] Pre-rotation mode %d mismatch (maeExpected=%.2f vs mae180Flipped=%.2f)\n",
                     mode, maeExpected, maeOpposite);
        return 1;
      }
    }
    renderer.setHeadlessPreRotateMode(0.0f);
  }

  // 8. Test DRS dynamic resolution resize mid-stream on Episode 2 AND Episode 1 with zero validation errors!
  renderer.setTargetDrsScale(0.75f);
  ep2Engine.setCameraMode(ie10::story::CameraMode::Cinematic, -1);
  ep2Engine.evaluateFrame(ep2Assets, 137.0f, 0.016f, static_cast<float>(W) / static_cast<float>(H), W * 3 / 4, H * 3 / 4, 0.75f, true, frameOut);
  if (!renderer.renderFrame(frameOut)) {
    std::fprintf(stderr, "[QA FAIL] Ep2 DRS resize renderFrame failed\n");
    return 1;
  }
  ep1Engine.evaluateFrame(assets, 200.0f, 0.016f, static_cast<float>(W) / static_cast<float>(H), W * 3 / 4, H * 3 / 4, 0.75f, true, frameOut);
  if (!renderer.renderFrame(frameOut)) {
    std::fprintf(stderr, "[QA FAIL] Ep1 DRS resize renderFrame failed\n");
    return 1;
  }

  const auto tel = renderer.getTelemetry();
  std::printf("[QA TELEMETRY] GPU=%s | Vulkan %u.%u | ep1Voxels=%u | ep2Tris=%u | ep2Tex=%upx | gpuDebris=%u | drs=%.2f | valErrors=%u | valWarns=%u\n",
              tel.gpuName.c_str(), tel.vulkanMajor, tel.vulkanMinor, tel.totalVoxels,
              tel.ep2TotalTris, tel.ep2TextureSize, tel.gpuDebrisCount, tel.drsScale,
              tel.validationErrors, tel.validationWarnings);

  renderer.shutdown();

  if (tel.validationErrors > 0 || tel.validationWarnings > 0) {
    std::fprintf(stderr, "[QA FAIL] Vulkan Validation Layer reported %u ERROR(s), %u WARNING(s)!\n",
                 tel.validationErrors, tel.validationWarnings);
    return 1;
  }

  std::printf("[QA PASS] Episode 2 (12 stages / 6 battles / PBR / real destruction / zero shake) + Episode 1 verified with ZERO Vulkan validation errors or warnings!\n");
  return 0;
}

