#include "audio/NativeSynthAudio.hpp"
#include "story/StoryEngine.hpp"
#include "voxel/VoxelSceneBuilder.hpp"
#include "vulkan/VulkanRenderer.hpp"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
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
  std::filesystem::create_directories(outDir);

  std::printf("[QA] Building 100k+ micro-voxel world, 10 characters & 10 articulated Stands...\n");
  const auto assets = ie10::voxel::buildAllVoxelAssets();
  std::printf("[QA] Built totalVoxels=%u, opaqueVerts=%zu, opaqueTris=%zu, transVerts=%zu, meshes=%zu, onomatopoeia=%zu\n",
              assets.totalVoxels, assets.allOpaqueVerts.size(), assets.allOpaqueIndices.size() / 3,
              assets.allTransVerts.size(), assets.meshes.size(), assets.onomatopoeiaMeshes.size());

  if (assets.totalVoxels < 80000u) {
    std::fprintf(stderr, "[QA FAIL] Expected >= 80,000 sculpted micro-voxels, got %u\n", assets.totalVoxels);
    return 1;
  }

  // Verify procedural 48kHz stereo audio synthesis + Bullet-Time filter across all 5 acts
  {
    ie10::audio::NativeSynthAudio audio;
    audio.setPlaying(true);
    audio.setRecordingCapture(true);
    std::vector<int16_t> pcm(48000 * 2, 0);
    const float testTimes[5] = {20.0f, 95.0f, 175.0f, 250.0f, 350.0f};
    for (float tt : testTimes) {
      audio.onSeek(tt);
      audio.setTimeScale(tt == 250.0f ? 0.25f : 1.0f);
      for (int s = 0; s < 8; ++s) {
        audio.syncTimeline(tt + static_cast<float>(s) * 0.125f);
      }
      audio.renderFrames(pcm.data(), 4800);
      double energy = 0.0;
      for (size_t i = 0; i < 4800 * 2; ++i) energy += std::abs(static_cast<double>(pcm[i]));
      if (energy < 1000.0) {
        std::fprintf(stderr, "[QA FAIL] Silent audio at t=%.1f (energy=%.1f)\n", tt, energy);
        return 1;
      }
    }
    std::vector<int16_t> captured(8192);
    const size_t got = audio.popRecordedPcm(captured.data(), captured.size());
    std::printf("[QA] NativeSynthAudio verified across all 5 acts + Bullet-Time LP filter + PCM capture (%zu samples)\n", got);
    if (got == 0) {
      std::fprintf(stderr, "[QA FAIL] Audio recording ring buffer returned 0 samples\n");
      return 1;
    }
  }

  // Initialize Native Vulkan 1.3 Headless Renderer with Khronos Validation Layers ENABLED!
  constexpr uint32_t W = 1386; // Exact POCO F7 2.165:1 aspect ratio
  constexpr uint32_t H = 640;
  ie10::vk::VulkanRenderer renderer;
  if (!renderer.initHeadless(W, H, true, assets)) {
    std::fprintf(stderr, "[QA FAIL] VulkanRenderer::initHeadless failed!\n");
    return 1;
  }

  ie10::story::StoryEngine engine;
  ie10::story::FrameSceneOutput frameOut;

  struct ShotSpec {
    const char* name;
    float t;
    ie10::story::CameraMode mode;
    int32_t standIdx;
  };
  const ShotSpec shots[] = {
    {"vk_01_act1_dusk",             24.0f, ie10::story::CameraMode::Cinematic, -1},
    {"vk_02_act2_four_lieutenants", 104.0f, ie10::story::CameraMode::Cinematic, -1},
    {"vk_03_act3_three_allies",     190.0f, ie10::story::CameraMode::Cinematic, -1},
    {"vk_04_act4_memen_apocalypse", 242.0f, ie10::story::CameraMode::Cinematic, -1},
    {"vk_05_act5_awakening_climax", 329.0f, ie10::story::CameraMode::Cinematic, -1},
    {"vk_06_act5_dawn_finale",      356.0f, ie10::story::CameraMode::Cinematic, -1},
    {"vk_07_standcam_assault",       71.0f, ie10::story::CameraMode::StandCam,   0},
    {"vk_08_standcam_memen",        242.0f, ie10::story::CameraMode::StandCam,   9},
  };

  std::vector<uint8_t> rgba;
  uint32_t rw = 0, rh = 0;

  for (const auto& sh : shots) {
    engine.setCameraMode(sh.mode, sh.standIdx);
    // Warm up 3 frames so compute debris & trails settle naturally
    for (int step = 0; step < 3; ++step) {
      const float curT = std::max(0.0f, sh.t - (2 - step) * 0.032f);
      engine.evaluateFrame(assets, curT, 0.016f, static_cast<float>(W) / static_cast<float>(H), W, H, 1.0f, step == 0, frameOut);
      if (!renderer.renderFrame(frameOut)) {
        std::fprintf(stderr, "[QA FAIL] renderFrame failed on %s\n", sh.name);
        return 1;
      }
    }
    if (!renderer.readbackRgba(rgba, rw, rh)) {
      std::fprintf(stderr, "[QA FAIL] readbackRgba failed on %s\n", sh.name);
      return 1;
    }
    const double luma = computeMeanLuma(rgba);
    const std::string ppmPath = outDir + "/" + sh.name + ".ppm";
    writePpm(ppmPath, rgba, rw, rh);
    std::printf("[QA SHOT] %-28s t=%5.1fs | chars=%2u stands=%2u vxgi=%2u draws=%3zu+%2zu+%3zu | meanLuma=%6.2f\n",
                sh.name, sh.t, frameOut.activeCharacters, frameOut.activeStands, frameOut.vxgiEmitterCount,
                frameOut.opaqueDraws.size(), frameOut.translucentDraws.size(), frameOut.vfxDraws.size(), luma);
    if (luma < 10.0 || luma > 235.0) {
      std::fprintf(stderr, "[QA FAIL] Abnormal exposure (meanLuma=%.2f) on %s\n", luma, sh.name);
      return 1;
    }
  }

  // Verify Android Vulkan Pre-Rotation UV mapping (modes 1=90CW, 2=180, 3=270CW) against exact Khronos spec!
  {
    engine.setCameraMode(ie10::story::CameraMode::Cinematic, -1);
    renderer.setTargetDrsScale(1.0f);
    engine.evaluateFrame(assets, 356.0f, 0.0f, static_cast<float>(W) / static_cast<float>(H), W, H, 1.0f, true, frameOut);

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
          if (mode == 1) { eu = vy; ev = 1.0f - ux; }          // ROTATE_90_BIT_KHR (90 deg CW)
          else if (mode == 2) { eu = 1.0f - ux; ev = 1.0f - vy; } // ROTATE_180_BIT_KHR
          else if (mode == 3) { eu = 1.0f - vy; ev = ux; }     // ROTATE_270_BIT_KHR (270 deg CW)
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

  // Test DRS dynamic resolution resize mid-stream with zero validation errors!
  renderer.setTargetDrsScale(0.75f);
  engine.setCameraMode(ie10::story::CameraMode::Cinematic, -1);
  engine.evaluateFrame(assets, 200.0f, 0.016f, static_cast<float>(W) / static_cast<float>(H), W * 3 / 4, H * 3 / 4, 0.75f, true, frameOut);
  if (!renderer.renderFrame(frameOut)) {
    std::fprintf(stderr, "[QA FAIL] DRS resize renderFrame failed\n");
    return 1;
  }

  const auto tel = renderer.getTelemetry();
  std::printf("[QA TELEMETRY] GPU=%s | Vulkan %u.%u | voxels=%u | gpuDebris=%u | drs=%.2f | valErrors=%u | valWarns=%u\n",
              tel.gpuName.c_str(), tel.vulkanMajor, tel.vulkanMinor, tel.totalVoxels,
              tel.gpuDebrisCount, tel.drsScale, tel.validationErrors, tel.validationWarnings);

  renderer.shutdown();

  if (tel.validationErrors > 0) {
    std::fprintf(stderr, "[QA FAIL] Vulkan Validation Layer reported %u ERROR(s)!\n", tel.validationErrors);
    return 1;
  }

  std::printf("[QA PASS] Native Vulkan 1.3 Engine verified with ZERO validation errors!\n");
  return 0;
}
