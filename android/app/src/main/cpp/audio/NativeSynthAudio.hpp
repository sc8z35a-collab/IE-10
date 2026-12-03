#pragma once
#include "../story/StoryDataGenerated.hpp"
#include "../story/StoryEngine.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <unordered_set>
#include <vector>

#ifdef __ANDROID__
#include <aaudio/AAudio.h>
#endif

namespace ie10::audio {

class NativeSynthAudio {
public:
  static constexpr uint32_t SAMPLE_RATE = 48000u;
  static constexpr uint32_t CHANNELS = 2u;

  NativeSynthAudio();
  ~NativeSynthAudio();

  bool start();
  void stop();

  void setEpisode(uint32_t episodeIndex);
  void setPlaying(bool playing);
  void setMuted(bool muted);
  void setTimeScale(float scale);
  void onSeek(float storyTime);
  void syncTimeline(float storyTime);
  void triggerEp2Events(const std::vector<story::Ep2AudioEvent>& events);

  // Director Video Recorder PCM capture tee (48kHz stereo S16LE)
  void setRecordingCapture(bool enabled);
  size_t popRecordedPcm(int16_t* dstSamples, size_t maxSamples);

  // Deterministic offline PCM render for QA verification & tests
  void renderFrames(int16_t* outInterleavedStereo, size_t frameCount);

private:
  enum class Wave : uint8_t { Sine, Triangle, Sawtooth, Square, Noise };

  struct Voice {
    bool active = false;
    Wave wave = Wave::Sine;
    float phase = 0.0f;
    float freqStart = 220.0f;
    float freqEnd = 220.0f;
    float gain = 0.1f;
    float elapsed = 0.0f;
    float duration = 0.25f;
    float pan = 0.0f;
    uint32_t rng = 1u;
  };

  struct BiquadLP {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1L = 0, z2L = 0, z1R = 0, z2R = 0;
    void configure(float cutoffHz, float q, float sampleRate);
    void process(float& l, float& r);
  };

  void spawnTone(float freq, float duration, Wave wave, float gainVal, float freqEnd = -1.0f, bool rawPitch = false, float pan = 0.0f);
  void spawnNoise(float duration, float gainVal, float pan = 0.0f);
  void playMusicStep(int step, float t);
  void playEp2MusicStep(int step, float t);
  void playVfxSound(const story::VfxEvent& ev);
  void playEp2Foley(const story::Ep2AudioEvent& ev);
  float getPitchScale() const;

  static constexpr size_t MAX_VOICES = 64;
  static constexpr size_t REC_RING_CAPACITY = SAMPLE_RATE * CHANNELS * 4; // 4 seconds ring buffer

  std::mutex voiceMutex_;
  std::array<Voice, MAX_VOICES> voices_{};
  BiquadLP masterFilter_{};
  float currentCutoff_ = 18000.0f;
  float currentQ_ = 0.9f;

  std::atomic<uint32_t> episodeIndex_{2u};
  std::atomic<bool> playing_{false};
  std::atomic<bool> muted_{false};
  std::atomic<float> timeScale_{1.0f};
  std::atomic<bool> recording_{false};

  int lastStepIndex_ = -1;
  float lastStoryTime_ = 0.0f;
  float heartbeatAccum_ = 0.0f;
  std::unordered_set<uint32_t> triggeredVfx_;

  // Thread-safe recording PCM ring buffer
  std::mutex recMutex_;
  std::vector<int16_t> recRing_;
  size_t recHead_ = 0;
  size_t recCount_ = 0;

#ifdef __ANDROID__
  AAudioStream* stream_ = nullptr;
  static aaudio_data_callback_result_t aaudioCallback(
    AAudioStream* stream, void* userData, void* audioData, int32_t numFrames);
#endif
};

} // namespace ie10::audio
