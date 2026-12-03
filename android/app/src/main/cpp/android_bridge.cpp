#include "audio/NativeSynthAudio.hpp"
#include "ep2/Ep2Engine.hpp"
#include "ep2/PbrMeshBuilder.hpp"
#include "story/StoryEngine.hpp"
#include "voxel/VoxelSceneBuilder.hpp"
#include "vulkan/VulkanRenderer.hpp"
#include <algorithm>
#include <android/log.h>
#include <android/native_window_jni.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <jni.h>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "IE10Bridge", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "IE10Bridge", __VA_ARGS__)

namespace {
using namespace ie10;

struct EngineApp {
  std::mutex apiMutex;
  voxel::VoxelAssetLibrary assets;
  ep2::Ep2AssetLibrary ep2Assets;
  bool assetsBuilt = false;
  story::StoryEngine storyEngine;
  ep2::Ep2Engine ep2Engine;
  audio::NativeSynthAudio synthAudio;
  vk::VulkanRenderer renderer;

  ANativeWindow* displayWindow = nullptr;
  ANativeWindow* recordingWindow = nullptr;

  std::thread renderThread;
  std::atomic<bool> threadRunning{false};
  std::atomic<bool> surfaceDirty{false};

  std::atomic<uint32_t> activeEpisode{2u}; // Default launch: Episode 2 (12 stages / 6 continuous battles)
  std::atomic<bool> playing{false};
  std::atomic<float> timelineSec{0.0f};
  std::atomic<float> userSpeed{1.0f};
  std::atomic<bool> seekRequested{false};
  std::atomic<float> seekTargetSec{0.0f};
  std::atomic<bool> snapCamera{true};

  // Rolling telemetry for Kotlin HUD
  std::atomic<float> currentFps{60.0f};
  std::atomic<float> currentDrs{1.0f};
  std::atomic<float> activeDebrisRatio{1.0f};
  std::atomic<uint32_t> activeVxgiEmitters{0u};
  std::atomic<uint32_t> activeEp2Stage{0u};
  std::atomic<uint32_t> activeEp2Battle{0u};
  std::atomic<uint32_t> activeEp2Fractured{0u};
  std::atomic<uint32_t> activeEp2TotalBlocks{0u};

  void ensureAssets() {
    if (!assetsBuilt) {
      assets = voxel::buildAllVoxelAssets();
      ep2Assets = ep2::buildAllEp2Assets(512u);
      assetsBuilt = true;
      LOGI("Built native assets: Ep1=%u voxels | Ep2=%zu opaque tris, %u stages, %upx PBR arrays",
           assets.totalVoxels, ep2Assets.allOpaqueIndices.size() / 3u,
           ep2::EP2_STAGE_COUNT, ep2Assets.textureBank.baseSize);
    }
  }

  void startRenderLoop() {
    if (threadRunning.load()) return;
    threadRunning.store(true);
    renderThread = std::thread([this]() { loop(); });
  }

  void stopRenderLoop() {
    threadRunning.store(false);
    if (renderThread.joinable()) renderThread.join();
  }

  void loop() {
    story::FrameSceneOutput sceneOut;
    auto prevTp = std::chrono::steady_clock::now();
    float fpsSmooth = 60.0f;
    float drsTimer = 0.0f;
    float avgFrameMs = 8.3f;

    while (threadRunning.load()) {
      const auto nowTp = std::chrono::steady_clock::now();
      const float realDt = std::clamp(
        std::chrono::duration<float>(nowTp - prevTp).count(), 0.001f, 0.08f);
      prevTp = nowTp;

      std::unique_lock<std::mutex> lk(apiMutex);
      if (!displayWindow) {
        lk.unlock();
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        continue;
      }

      if (surfaceDirty.exchange(false)) {
        if (!renderer.getTelemetry().renderWidth) {
          ensureAssets();
          if (!renderer.initAndroid(displayWindow, assets, ep2Assets)) {
            LOGE("VulkanRenderer::initAndroid failed!");
            lk.unlock();
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
          }
          synthAudio.setEpisode(activeEpisode.load());
          synthAudio.start();
        } else {
          renderer.recreateSwapchain(displayWindow);
        }
      }

      const uint32_t ep = activeEpisode.load();
      const float epDuration = (ep == 2u) ? ep2::EP2_DURATION : story::STORY_DURATION;

      if (seekRequested.exchange(false)) {
        const float target = std::clamp(seekTargetSec.load(), 0.0f, epDuration);
        timelineSec.store(target);
        if (ep == 2u) {
          ep2Engine.resetSimulationState();
        } else {
          storyEngine.resetSimulationState();
        }
        synthAudio.onSeek(target);
        snapCamera.store(true);
      }

      float t = timelineSec.load();
      const float userSpd = userSpeed.load();
      const auto tel = renderer.getTelemetry();
      const float aspect = (tel.displayHeight > 0)
        ? (static_cast<float>(tel.displayWidth) / static_cast<float>(tel.displayHeight))
        : (2772.0f / 1280.0f);
      const uint32_t rw = tel.renderWidth > 0 ? tel.renderWidth : 1386u;
      const uint32_t rh = tel.renderHeight > 0 ? tel.renderHeight : 640u;

      const bool snap = snapCamera.exchange(false);
      if (ep == 2u) {
        ep2Engine.evaluateFrame(
          ep2Assets, t, realDt * userSpd, aspect, rw, rh,
          activeDebrisRatio.load(), snap, sceneOut
        );
        activeEp2Stage.store(sceneOut.activeStageIndex);
        activeEp2Battle.store(sceneOut.activeBattleIndex);
        activeEp2Fractured.store(sceneOut.fracturedBlockCount);
        activeEp2TotalBlocks.store(sceneOut.totalStageBlocks);
        if (playing.load() && !sceneOut.ep2AudioEvents.empty()) {
          synthAudio.triggerEp2Events(sceneOut.ep2AudioEvents);
        }
      } else {
        storyEngine.evaluateFrame(
          assets, t, realDt * userSpd, aspect, rw, rh,
          activeDebrisRatio.load(), snap, sceneOut
        );
      }
      activeVxgiEmitters.store(sceneOut.vxgiEmitterCount);

      const bool ok = renderer.renderFrame(sceneOut);
      if (!ok) {
        surfaceDirty.store(true);
      }

      if (playing.load()) {
        const float effectiveSpd = userSpd * sceneOut.effectiveTimeScale;
        t += realDt * effectiveSpd;
        if (t >= epDuration) {
          t = epDuration;
          playing.store(false);
          synthAudio.setPlaying(false);
        }
        timelineSec.store(t);
        synthAudio.setTimeScale(effectiveSpd);
        synthAudio.syncTimeline(t);
      }

      // Dynamic Resolution Scaling (DRS) + Thermal Debris Throttling
      const float frameMs = std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - nowTp).count();
      avgFrameMs = avgFrameMs * 0.92f + frameMs * 0.08f;
      const float instFps = 1.0f / std::max(0.002f, realDt);
      fpsSmooth = fpsSmooth * 0.90f + instFps * 0.10f;
      currentFps.store(fpsSmooth);

      drsTimer += realDt;
      if (drsTimer >= 2.0f) {
        drsTimer = 0.0f;
        float drs = currentDrs.load();
        float deb = activeDebrisRatio.load();
        if (avgFrameMs > 16.5f && drs > 0.70f) {
          drs = std::max(0.70f, drs - 0.10f);
          deb = std::max(0.50f, deb - 0.25f);
          renderer.setTargetDrsScale(drs);
        } else if (avgFrameMs < 9.5f && drs < 1.0f) {
          drs = std::min(1.0f, drs + 0.10f);
          deb = std::min(1.0f, deb + 0.25f);
          renderer.setTargetDrsScale(drs);
        }
        currentDrs.store(drs);
        activeDebrisRatio.store(deb);
      }
      lk.unlock();
    }
  }
};

std::unique_ptr<EngineApp> gApp;

EngineApp& app() {
  if (!gApp) gApp = std::make_unique<EngineApp>();
  return *gApp;
}

} // namespace

extern "C" {

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_onSurfaceCreated(JNIEnv* env, jclass /*cls*/, jobject surface) {
  auto& a = app();
  std::lock_guard<std::mutex> lk(a.apiMutex);
  if (a.displayWindow) {
    ANativeWindow_release(a.displayWindow);
    a.displayWindow = nullptr;
  }
  a.displayWindow = ANativeWindow_fromSurface(env, surface);
  a.surfaceDirty.store(true);
  a.startRenderLoop();
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_onSurfaceChanged(JNIEnv* env, jclass /*cls*/, jobject surface, jint /*w*/, jint /*h*/) {
  auto& a = app();
  std::lock_guard<std::mutex> lk(a.apiMutex);
  if (a.displayWindow) ANativeWindow_release(a.displayWindow);
  a.displayWindow = ANativeWindow_fromSurface(env, surface);
  a.surfaceDirty.store(true);
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_onSurfaceDestroyed(JNIEnv* /*env*/, jclass /*cls*/) {
  auto& a = app();
  a.stopRenderLoop();
  std::lock_guard<std::mutex> lk(a.apiMutex);
  a.synthAudio.stop();
  a.renderer.shutdown();
  if (a.recordingWindow) { ANativeWindow_release(a.recordingWindow); a.recordingWindow = nullptr; }
  if (a.displayWindow) { ANativeWindow_release(a.displayWindow); a.displayWindow = nullptr; }
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_setEpisode(JNIEnv* /*env*/, jclass /*cls*/, jint episode) {
  auto& a = app();
  const uint32_t ep = (episode == 1) ? 1u : 2u;
  std::lock_guard<std::mutex> lk(a.apiMutex);
  a.activeEpisode.store(ep);
  a.timelineSec.store(0.0f);
  a.storyEngine.resetSimulationState();
  a.ep2Engine.resetSimulationState();
  a.storyEngine.setCameraMode(story::CameraMode::Cinematic, -1);
  a.ep2Engine.setCameraMode(story::CameraMode::Cinematic, -1);
  a.synthAudio.setEpisode(ep);
  a.synthAudio.onSeek(0.0f);
  a.snapCamera.store(true);
}

JNIEXPORT jint JNICALL
Java_com_ie10_voxel_NativeEngine_getEpisode(JNIEnv* /*env*/, jclass /*cls*/) {
  return static_cast<jint>(app().activeEpisode.load());
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_setPlaying(JNIEnv* /*env*/, jclass /*cls*/, jboolean playing) {
  auto& a = app();
  a.playing.store(playing == JNI_TRUE);
  a.synthAudio.setPlaying(playing == JNI_TRUE);
}

JNIEXPORT jboolean JNICALL
Java_com_ie10_voxel_NativeEngine_isPlaying(JNIEnv* /*env*/, jclass /*cls*/) {
  return app().playing.load() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_seekTo(JNIEnv* /*env*/, jclass /*cls*/, jfloat sec) {
  auto& a = app();
  a.seekTargetSec.store(sec);
  a.seekRequested.store(true);
}

JNIEXPORT jfloat JNICALL
Java_com_ie10_voxel_NativeEngine_getTimelineSec(JNIEnv* /*env*/, jclass /*cls*/) {
  return app().timelineSec.load();
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_setPlaybackSpeed(JNIEnv* /*env*/, jclass /*cls*/, jfloat speed) {
  auto& a = app();
  const float clamped = std::clamp(speed, 0.25f, 2.0f);
  a.userSpeed.store(clamped);
  a.synthAudio.setTimeScale(clamped);
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_setMuted(JNIEnv* /*env*/, jclass /*cls*/, jboolean muted) {
  app().synthAudio.setMuted(muted == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_setCameraMode(JNIEnv* /*env*/, jclass /*cls*/, jint mode, jint charIndex) {
  auto& a = app();
  const int clampedMode = std::clamp(static_cast<int>(mode), 0, 2);
  const auto camMode = static_cast<story::CameraMode>(clampedMode);
  std::lock_guard<std::mutex> lk(a.apiMutex);
  a.storyEngine.setCameraMode(camMode, std::clamp(static_cast<int>(charIndex), -1, 9));
  a.ep2Engine.setCameraMode(camMode, std::clamp(static_cast<int>(charIndex), -1, static_cast<int>(ep2::EP2_FIGHTER_COUNT) - 1));
  a.snapCamera.store(true);
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_onTouchDrag(JNIEnv* /*env*/, jclass /*cls*/, jfloat dxNorm, jfloat dyNorm) {
  auto& a = app();
  const float dx = std::clamp(dxNorm, -1.0f, 1.0f);
  const float dy = std::clamp(dyNorm, -1.0f, 1.0f);
  std::lock_guard<std::mutex> lk(a.apiMutex);
  if (a.activeEpisode.load() == 2u) {
    a.ep2Engine.onTouchDrag(dx, dy);
  } else {
    a.storyEngine.onTouchDrag(dx, dy);
  }
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_onTouchPinch(JNIEnv* /*env*/, jclass /*cls*/, jfloat scaleFactor) {
  auto& a = app();
  const float sc = std::clamp(scaleFactor, 0.5f, 2.0f);
  std::lock_guard<std::mutex> lk(a.apiMutex);
  if (a.activeEpisode.load() == 2u) {
    a.ep2Engine.onTouchPinch(sc);
  } else {
    a.storyEngine.onTouchPinch(sc);
  }
}

JNIEXPORT jboolean JNICALL
Java_com_ie10_voxel_NativeEngine_attachRecordingSurface(JNIEnv* env, jclass /*cls*/, jobject surface, jint w, jint h) {
  if (!surface || w <= 0 || h <= 0 || w > 4096 || h > 4096) return JNI_FALSE;
  auto& a = app();
  std::lock_guard<std::mutex> lk(a.apiMutex);
  if (a.recordingWindow) { ANativeWindow_release(a.recordingWindow); a.recordingWindow = nullptr; }
  a.recordingWindow = ANativeWindow_fromSurface(env, surface);
  if (!a.recordingWindow) return JNI_FALSE;
  const bool ok = a.renderer.attachRecordingSurface(a.recordingWindow, static_cast<uint32_t>(w), static_cast<uint32_t>(h));
  a.synthAudio.setRecordingCapture(ok);
  return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_detachRecordingSurface(JNIEnv* /*env*/, jclass /*cls*/) {
  auto& a = app();
  std::lock_guard<std::mutex> lk(a.apiMutex);
  a.synthAudio.setRecordingCapture(false);
  a.renderer.detachRecordingSurface();
  if (a.recordingWindow) { ANativeWindow_release(a.recordingWindow); a.recordingWindow = nullptr; }
}

JNIEXPORT jint JNICALL
Java_com_ie10_voxel_NativeEngine_popAudioPcm(JNIEnv* env, jclass /*cls*/, jshortArray dst) {
  if (!dst) return 0;
  const jsize rawCap = env->GetArrayLength(dst);
  if (rawCap <= 0) return 0;
  const size_t cap = std::min<size_t>(static_cast<size_t>(rawCap), 48000u * 4u);
  std::vector<int16_t> tmp(cap);
  const size_t n = app().synthAudio.popRecordedPcm(tmp.data(), tmp.size());
  if (n > 0) {
    env->SetShortArrayRegion(dst, 0, static_cast<jsize>(n), tmp.data());
  }
  return static_cast<jint>(n);
}

JNIEXPORT jstring JNICALL
Java_com_ie10_voxel_NativeEngine_getTelemetrySummary(JNIEnv* env, jclass /*cls*/) {
  auto& a = app();
  std::lock_guard<std::mutex> lk(a.apiMutex);
  const auto t = a.renderer.getTelemetry();
  const uint32_t ep = a.activeEpisode.load();
  char buf[256];
  if (ep == 2u) {
    std::snprintf(
      buf, sizeof(buf),
      "EP2 · ST %02u/12 · B%u/6 · BRK %u/%u · SHAKE 0.0 · %ux%u (DRS %d%%) · %.0f FPS · PBR %u",
      a.activeEp2Stage.load() + 1u,
      a.activeEp2Battle.load() + 1u,
      a.activeEp2Fractured.load(),
      a.activeEp2TotalBlocks.load(),
      t.renderWidth, t.renderHeight,
      static_cast<int>(a.currentDrs.load() * 100.0f),
      a.currentFps.load(),
      t.ep2TextureSize
    );
  } else {
    std::snprintf(
      buf, sizeof(buf),
      "EP1 · %s · VK %u.%u · %ux%u (DRS %d%%) · %.0f FPS · %uk VX · 65k DEBRIS · VXGI %u",
      t.gpuName.empty() ? "Vulkan 1.3" : t.gpuName.c_str(),
      t.vulkanMajor, t.vulkanMinor,
      t.renderWidth, t.renderHeight,
      static_cast<int>(a.currentDrs.load() * 100.0f),
      a.currentFps.load(),
      t.totalVoxels / 1000u,
      a.activeVxgiEmitters.load()
    );
  }
  return env->NewStringUTF(buf);
}

} // extern "C"

