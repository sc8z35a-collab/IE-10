#include "audio/NativeSynthAudio.hpp"
#include "story/StoryEngine.hpp"
#include "voxel/VoxelSceneBuilder.hpp"
#include "vulkan/VulkanRenderer.hpp"
#include <android/log.h>
#include <android/native_window_jni.h>
#include <atomic>
#include <chrono>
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
  bool assetsBuilt = false;
  story::StoryEngine storyEngine;
  audio::NativeSynthAudio synthAudio;
  vk::VulkanRenderer renderer;

  ANativeWindow* displayWindow = nullptr;
  ANativeWindow* recordingWindow = nullptr;

  std::thread renderThread;
  std::atomic<bool> threadRunning{false};
  std::atomic<bool> surfaceDirty{false};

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

  void ensureAssets() {
    if (!assetsBuilt) {
      assets = voxel::buildAllVoxelAssets();
      assetsBuilt = true;
      LOGI("Built native voxel world: %u sculpted micro-voxels", assets.totalVoxels);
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
          if (!renderer.initAndroid(displayWindow, assets)) {
            LOGE("VulkanRenderer::initAndroid failed!");
            lk.unlock();
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
          }
          synthAudio.start();
        } else {
          renderer.recreateSwapchain(displayWindow);
        }
      }

      if (seekRequested.exchange(false)) {
        const float target = std::clamp(seekTargetSec.load(), 0.0f, story::STORY_DURATION);
        timelineSec.store(target);
        storyEngine.resetSimulationState();
        synthAudio.onSeek(target);
        snapCamera.store(true);
      }

      float t = timelineSec.load();
      const float userSpd = userSpeed.load();
      const auto tel = renderer.getTelemetry();
      const float aspect = (tel.displayHeight > 0)
        ? (static_cast<float>(tel.displayWidth) / static_cast<float>(tel.displayHeight))
        : (2772.0f / 1280.0f);

      const bool snap = snapCamera.exchange(false);
      storyEngine.evaluateFrame(
        assets, t, realDt * userSpd, aspect,
        tel.renderWidth > 0 ? tel.renderWidth : 1386u,
        tel.renderHeight > 0 ? tel.renderHeight : 640u,
        activeDebrisRatio.load(), snap, sceneOut
      );
      activeVxgiEmitters.store(sceneOut.vxgiEmitterCount);

      const bool ok = renderer.renderFrame(sceneOut);
      if (!ok) {
        surfaceDirty.store(true);
      }

      if (playing.load()) {
        const float effectiveSpd = userSpd * sceneOut.effectiveTimeScale;
        t += realDt * effectiveSpd;
        if (t >= story::STORY_DURATION) {
          t = story::STORY_DURATION;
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
  std::lock_guard<std::mutex> lk(a.apiMutex);
  a.storyEngine.setCameraMode(static_cast<story::CameraMode>(mode), charIndex);
  a.snapCamera.store(true);
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_onTouchDrag(JNIEnv* /*env*/, jclass /*cls*/, jfloat dxNorm, jfloat dyNorm) {
  auto& a = app();
  std::lock_guard<std::mutex> lk(a.apiMutex);
  a.storyEngine.onTouchDrag(dxNorm, dyNorm);
}

JNIEXPORT void JNICALL
Java_com_ie10_voxel_NativeEngine_onTouchPinch(JNIEnv* /*env*/, jclass /*cls*/, jfloat scaleFactor) {
  auto& a = app();
  std::lock_guard<std::mutex> lk(a.apiMutex);
  a.storyEngine.onTouchPinch(scaleFactor);
}

JNIEXPORT jboolean JNICALL
Java_com_ie10_voxel_NativeEngine_attachRecordingSurface(JNIEnv* env, jclass /*cls*/, jobject surface, jint w, jint h) {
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
  const jsize cap = env->GetArrayLength(dst);
  if (cap <= 0) return 0;
  std::vector<int16_t> tmp(static_cast<size_t>(cap));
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
  char buf[256];
  std::snprintf(
    buf, sizeof(buf),
    "%s · VK %u.%u · %ux%u (DRS %d%%) · %.0f FPS · %uk VX · 65k DEBRIS · VXGI %u",
    t.gpuName.empty() ? "Vulkan 1.3" : t.gpuName.c_str(),
    t.vulkanMajor, t.vulkanMinor,
    t.renderWidth, t.renderHeight,
    static_cast<int>(a.currentDrs.load() * 100.0f),
    a.currentFps.load(),
    t.totalVoxels / 1000u,
    a.activeVxgiEmitters.load()
  );
  return env->NewStringUTF(buf);
}

} // extern "C"
