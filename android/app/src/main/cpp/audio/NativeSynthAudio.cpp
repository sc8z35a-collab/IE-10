#include "NativeSynthAudio.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ie10::audio {

namespace {
constexpr float TWO_PI = 6.2831853071795864769f;
}

void NativeSynthAudio::BiquadLP::configure(float cutoffHz, float q, float sampleRate) {
  const float fc = std::clamp(cutoffHz, 80.0f, sampleRate * 0.45f);
  const float w0 = TWO_PI * fc / sampleRate;
  const float c = std::cos(w0);
  const float s = std::sin(w0);
  const float alpha = s / (2.0f * std::max(0.2f, q));
  const float a0 = 1.0f + alpha;
  b0 = ((1.0f - c) * 0.5f) / a0;
  b1 = (1.0f - c) / a0;
  b2 = ((1.0f - c) * 0.5f) / a0;
  a1 = (-2.0f * c) / a0;
  a2 = (1.0f - alpha) / a0;
}

void NativeSynthAudio::BiquadLP::process(float& l, float& r) {
  const float outL = b0 * l + z1L;
  z1L = b1 * l - a1 * outL + z2L;
  z2L = b2 * l - a2 * outL;
  l = outL;

  const float outR = b0 * r + z1R;
  z1R = b1 * r - a1 * outR + z2R;
  z2R = b2 * r - a2 * outR;
  r = outR;
}

NativeSynthAudio::NativeSynthAudio() : recRing_(REC_RING_CAPACITY, 0) {
  masterFilter_.configure(18000.0f, 0.9f, static_cast<float>(SAMPLE_RATE));
}

NativeSynthAudio::~NativeSynthAudio() {
  stop();
}

#ifdef __ANDROID__
aaudio_data_callback_result_t NativeSynthAudio::aaudioCallback(
  AAudioStream* /*stream*/, void* userData, void* audioData, int32_t numFrames
) {
  auto* self = static_cast<NativeSynthAudio*>(userData);
  if (!self || numFrames <= 0) return AAUDIO_CALLBACK_RESULT_CONTINUE;
  self->renderFrames(static_cast<int16_t*>(audioData), static_cast<size_t>(numFrames));
  return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
#endif

bool NativeSynthAudio::start() {
#ifdef __ANDROID__
  if (stream_) return true;
  AAudioStreamBuilder* builder = nullptr;
  if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK || !builder) return false;
  AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
  AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
  AAudioStreamBuilder_setSampleRate(builder, static_cast<int32_t>(SAMPLE_RATE));
  AAudioStreamBuilder_setChannelCount(builder, static_cast<int32_t>(CHANNELS));
  AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
  AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
  AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_GAME);
  AAudioStreamBuilder_setDataCallback(builder, aaudioCallback, this);

  const aaudio_result_t openRes = AAudioStreamBuilder_openStream(builder, &stream_);
  AAudioStreamBuilder_delete(builder);
  if (openRes != AAUDIO_OK || !stream_) {
    stream_ = nullptr;
    return false;
  }
  const int32_t framesPerBurst = AAudioStream_getFramesPerBurst(stream_);
  if (framesPerBurst > 0) {
    AAudioStream_setBufferSizeInFrames(stream_, framesPerBurst * 2);
  }
  if (AAudioStream_requestStart(stream_) != AAUDIO_OK) {
    AAudioStream_close(stream_);
    stream_ = nullptr;
    return false;
  }
  return true;
#else
  return true;
#endif
}

void NativeSynthAudio::stop() {
#ifdef __ANDROID__
  if (stream_) {
    AAudioStream_requestStop(stream_);
    AAudioStream_close(stream_);
    stream_ = nullptr;
  }
#endif
}

void NativeSynthAudio::setEpisode(uint32_t episodeIndex) {
  episodeIndex_.store(episodeIndex == 1u ? 1u : 2u, std::memory_order_relaxed);
  std::lock_guard<std::mutex> lk(voiceMutex_);
  triggeredVfx_.clear();
  lastStepIndex_ = -1;
}

void NativeSynthAudio::setPlaying(bool playing) {
  playing_.store(playing, std::memory_order_relaxed);
}

void NativeSynthAudio::setMuted(bool muted) {
  muted_.store(muted, std::memory_order_relaxed);
}

void NativeSynthAudio::setTimeScale(float scale) {
  timeScale_.store(std::clamp(scale, 0.25f, 2.0f), std::memory_order_relaxed);
}

void NativeSynthAudio::onSeek(float storyTime) {
  std::lock_guard<std::mutex> lk(voiceMutex_);
  const float rate = (episodeIndex_.load(std::memory_order_relaxed) == 2u) ? 5.5f : 4.0f;
  lastStepIndex_ = static_cast<int>(std::floor(storyTime * rate)) - 1;
  lastStoryTime_ = storyTime;
  triggeredVfx_.clear();
}

void NativeSynthAudio::setRecordingCapture(bool enabled) {
  recording_.store(enabled, std::memory_order_relaxed);
  if (enabled) {
    std::lock_guard<std::mutex> lk(recMutex_);
    recHead_ = 0;
    recCount_ = 0;
  }
}

size_t NativeSynthAudio::popRecordedPcm(int16_t* dstSamples, size_t maxSamples) {
  std::lock_guard<std::mutex> lk(recMutex_);
  const size_t n = std::min(maxSamples, recCount_);
  for (size_t i = 0; i < n; ++i) {
    dstSamples[i] = recRing_[(recHead_ + i) % REC_RING_CAPACITY];
  }
  recHead_ = (recHead_ + n) % REC_RING_CAPACITY;
  recCount_ -= n;
  return n;
}

float NativeSynthAudio::getPitchScale() const {
  const float ts = timeScale_.load(std::memory_order_relaxed);
  if (ts <= 0.30f) return 0.58f;
  if (ts <= 0.60f) return 0.78f;
  if (ts >= 1.80f) return 1.14f;
  return 1.0f;
}

void NativeSynthAudio::spawnTone(float freq, float duration, Wave wave, float gainVal, float freqEnd, bool rawPitch, float pan) {
  const float ts = timeScale_.load(std::memory_order_relaxed);
  const float pitch = rawPitch ? 1.0f : getPitchScale();
  const float durScale = rawPitch ? 1.0f : std::min(2.4f, 1.0f / std::max(0.4f, ts));

  Voice* slot = nullptr;
  for (auto& v : voices_) {
    if (!v.active) { slot = &v; break; }
  }
  if (!slot) slot = &voices_[0];

  slot->active = true;
  slot->wave = wave;
  slot->phase = 0.0f;
  slot->freqStart = std::max(24.0f, freq * pitch);
  slot->freqEnd = (freqEnd > 0.0f) ? std::max(24.0f, freqEnd * pitch) : slot->freqStart;
  slot->gain = gainVal;
  slot->elapsed = 0.0f;
  slot->duration = std::max(0.03f, duration * durScale);
  slot->pan = std::clamp(pan, -0.7f, 0.7f);
  slot->rng = static_cast<uint32_t>(freq * 131.0f) ^ 0x9e3779b9u;
}

void NativeSynthAudio::spawnNoise(float duration, float gainVal, float pan) {
  spawnTone(900.0f, duration, Wave::Noise, gainVal, 300.0f, false, pan);
}

void NativeSynthAudio::playMusicStep(int step, float t) {
  const int barStep = step % 16;
  const int bar = step / 16;

  if (t >= 342.0f) {
    static constexpr float dawnNotes[6] = {293.66f, 369.99f, 440.0f, 554.37f, 587.33f, 659.25f};
    if (barStep == 0 || barStep == 8) {
      spawnTone(146.83f, 1.8f, Wave::Sine, 0.14f, -1.0f, false, -0.15f);
      spawnTone(220.0f, 1.7f, Wave::Triangle, 0.09f, -1.0f, false, 0.15f);
    }
    if (barStep % 4 == 0) {
      spawnTone(dawnNotes[(bar + barStep / 4) % 6], 1.0f, Wave::Sine, 0.08f, -1.0f, false, 0.25f);
    }
    return;
  }

  if (t >= 210.0f && t < 310.0f) {
    const float bassRoot = (bar % 4 == 3) ? 69.3f : (bar % 2 == 0 ? 73.42f : 77.78f);
    if (barStep % 4 == 0) {
      spawnTone(bassRoot, 0.52f, Wave::Sawtooth, 0.16f);
      spawnTone(bassRoot * 0.5f, 0.42f, Wave::Sine, 0.22f, bassRoot * 0.35f);
    }
    if (barStep == 0 || barStep == 6 || barStep == 10) {
      spawnTone(115.0f, 0.22f, Wave::Sine, 0.24f, 42.0f);
      spawnNoise(0.11f, 0.07f);
    }
    if (barStep % 2 == 0 && t > 228.0f) {
      static constexpr float arp[5] = {293.66f, 311.13f, 415.3f, 440.0f, 587.33f};
      spawnTone(arp[(step + bar) % 5], 0.18f, Wave::Square, 0.055f, -1.0f, false, (step % 2 == 0) ? -0.35f : 0.35f);
    }
    return;
  }

  if (t >= 310.0f) {
    static constexpr float prog[4] = {146.83f, 174.61f, 196.0f, 220.0f};
    const float root = prog[bar % 4];
    if (barStep % 2 == 0) spawnTone(root * 0.5f, 0.22f, Wave::Sawtooth, 0.15f);
    if (barStep % 4 == 0) spawnTone(125.0f, 0.16f, Wave::Sine, 0.24f, 48.0f);
    if (barStep % 4 == 2) spawnNoise(0.10f, 0.10f);
    static constexpr float leadScale[6] = {587.33f, 659.25f, 698.46f, 880.0f, 1046.5f, 1174.66f};
    spawnTone(leadScale[(step + bar * 2) % 6], 0.20f, Wave::Sawtooth, 0.075f, -1.0f, false, 0.2f);
    return;
  }

  const bool isAct3 = (t >= 130.0f);
  static constexpr float sHero[6] = {293.66f, 329.63f, 440.0f, 493.88f, 587.33f, 659.25f};
  static constexpr float sDark[6] = {293.66f, 311.13f, 392.0f, 440.0f, 523.25f, 587.33f};
  const float* sc = isAct3 ? sHero : sDark;

  if (barStep == 0 || barStep == 8) spawnTone(isAct3 ? 146.83f : 110.0f, 0.62f, Wave::Triangle, 0.15f);
  if (t > 14.0f && barStep % 4 == 0) spawnTone(105.0f, 0.16f, Wave::Sine, 0.18f, 46.0f);
  if (t > 60.0f && barStep % 4 == 2) spawnNoise(0.08f, 0.07f);
  if (barStep % 2 == 0) spawnTone(sc[(step * 3 + bar) % 6], 0.19f, Wave::Triangle, 0.075f, -1.0f, false, (step % 2 == 0) ? -0.25f : 0.25f);
}

void NativeSynthAudio::playEp2MusicStep(int step, float t) {
  const int barStep = step % 16;
  const int bar = step / 16;

  // Final 10s Orbital Dawn Resolution (350..360s)
  if (t >= 350.0f) {
    static constexpr float dawn[6] = {329.63f, 392.0f, 493.88f, 587.33f, 659.25f, 783.99f};
    if (barStep == 0 || barStep == 8) {
      spawnTone(164.81f, 1.8f, Wave::Sine, 0.15f, -1.0f, false, -0.2f);
      spawnTone(246.94f, 1.6f, Wave::Triangle, 0.10f, -1.0f, false, 0.2f);
    }
    if (barStep % 4 == 0) {
      spawnTone(dawn[(bar + barStep / 4) % 6], 1.1f, Wave::Sine, 0.08f, -1.0f, false, 0.2f);
    }
    return;
  }

  // 6 High-Tempo Dynamic Battle Themes keyed to the 6 continuous battles!
  const int battleIdx = std::min(5, static_cast<int>(t / 58.0f));
  static constexpr float ROOTS[6] = {73.42f, 82.41f, 65.41f, 69.30f, 87.31f, 98.00f};
  static constexpr float SCALES[6][6] = {
    {293.66f, 349.23f, 392.00f, 440.00f, 523.25f, 587.33f}, // Battle 1: Cyber-Noir Pulse
    {329.63f, 392.00f, 440.00f, 493.88f, 587.33f, 659.25f}, // Battle 2: High-Speed Skyscraper/Bridge
    {261.63f, 293.66f, 311.13f, 392.00f, 415.30f, 523.25f}, // Battle 3: Heavy Industrial Foundry/Dam
    {277.18f, 329.63f, 369.99f, 415.30f, 493.88f, 554.37f}, // Battle 4: Shrine/Cavern Pentatonic Drive
    {349.23f, 415.30f, 466.16f, 523.25f, 622.25f, 698.46f}, // Battle 5: Storm Port/Rooftop Tactical
    {392.00f, 440.00f, 493.88f, 587.33f, 659.25f, 783.99f}, // Battle 6: Orbital Singularity Climax
  };

  const float root = ROOTS[battleIdx] * ((bar % 4 == 3) ? 1.122f : ((bar % 2 == 1) ? 0.891f : 1.0f));
  // Driving 16th-note pulse bass & cinematic kick/snare percussion
  if (barStep % 2 == 0) {
    spawnTone(root, 0.20f, Wave::Sawtooth, 0.13f, root * 0.96f, false, (barStep % 4 == 0) ? -0.15f : 0.15f);
  }
  if (barStep == 0 || barStep == 6 || barStep == 8 || barStep == 14) {
    spawnTone(135.0f, 0.17f, Wave::Sine, 0.22f, 40.0f);
  }
  if (barStep == 4 || barStep == 12) {
    spawnNoise(0.10f, 0.11f, (bar % 2 == 0) ? -0.15f : 0.15f);
    spawnTone(240.0f, 0.08f, Wave::Triangle, 0.09f, 110.0f);
  }
  if (barStep % 2 == 1 || battleIdx >= 4) {
    const float lead = SCALES[battleIdx][(step * 3 + bar * 2) % 6];
    spawnTone(lead, 0.16f, (battleIdx % 2 == 0) ? Wave::Sawtooth : Wave::Square, 0.055f, -1.0f, false, (step % 2 == 0) ? -0.32f : 0.32f);
  }
}

void NativeSynthAudio::playVfxSound(const story::VfxEvent& ev) {
  switch (ev.type) {
    case story::VfxType::StandAuraBurst:
    case story::VfxType::WestBarrier:
    case story::VfxType::ChronoCone:
      spawnTone(180.0f, 0.62f, Wave::Sine, 0.30f, 38.0f);
      spawnTone(540.0f, 0.40f, Wave::Sawtooth, 0.10f, 220.0f);
      break;
    case story::VfxType::BarrageClash:
      spawnNoise(0.26f, 0.20f);
      spawnTone(160.0f, 0.18f, Wave::Square, 0.15f, 58.0f);
      break;
    case story::VfxType::MemenCataclysm:
    case story::VfxType::Shockwave:
    case story::VfxType::DrillQuake:
      spawnTone(145.0f, 0.90f, Wave::Sawtooth, 0.26f, 28.0f);
      spawnNoise(0.55f, 0.22f);
      break;
    case story::VfxType::AwakeningBeam:
    case story::VfxType::PrismLasers:
    case story::VfxType::CrimsonSpikes:
    case story::VfxType::MeltEruption:
    case story::VfxType::PhantomSlash:
      spawnTone(720.0f, 0.45f, Wave::Sawtooth, 0.13f, 240.0f);
      spawnNoise(0.20f, 0.12f);
      break;
    default: break;
  }
}

void NativeSynthAudio::playEp2Foley(const story::Ep2AudioEvent& ev) {
  const float g = std::clamp(ev.intensity, 0.2f, 1.2f);
  switch (ev.kind) {
    case story::Ep2FoleyKind::StrikeHit:
      spawnTone(165.0f, 0.12f, Wave::Sine, 0.24f * g, 48.0f, false, ev.pan);
      spawnNoise(0.08f, 0.16f * g, ev.pan);
      break;
    case story::Ep2FoleyKind::HeavySlam:
      spawnTone(140.0f, 0.32f, Wave::Sine, 0.30f * g, 32.0f, false, ev.pan);
      spawnTone(220.0f, 0.20f, Wave::Sawtooth, 0.12f * g, 55.0f, false, ev.pan);
      spawnNoise(0.22f, 0.20f * g, ev.pan);
      break;
    case story::Ep2FoleyKind::MetalParry:
      spawnTone(1480.0f, 0.22f, Wave::Triangle, 0.15f * g, 920.0f, false, ev.pan);
      spawnTone(2210.0f, 0.16f, Wave::Sine, 0.12f * g, 1650.0f, false, ev.pan);
      spawnNoise(0.09f, 0.14f * g, ev.pan);
      break;
    case story::Ep2FoleyKind::GlassShatter:
      spawnTone(3200.0f, 0.18f, Wave::Square, 0.10f * g, 1800.0f, false, ev.pan);
      spawnTone(4400.0f, 0.24f, Wave::Triangle, 0.09f * g, 2600.0f, false, -ev.pan * 0.5f);
      spawnNoise(0.30f, 0.24f * g, ev.pan);
      break;
    case story::Ep2FoleyKind::ConcreteCollapse:
      spawnTone(95.0f, 0.48f, Wave::Sawtooth, 0.22f * g, 28.0f, false, ev.pan);
      spawnNoise(0.42f, 0.22f * g, ev.pan);
      break;
    case story::Ep2FoleyKind::WoodSplinter:
      spawnTone(460.0f, 0.18f, Wave::Square, 0.14f * g, 140.0f, false, ev.pan);
      spawnNoise(0.20f, 0.18f * g, ev.pan);
      break;
    case story::Ep2FoleyKind::CrystalBreak:
      spawnTone(1880.0f, 0.36f, Wave::Sine, 0.14f * g, 2640.0f, false, ev.pan);
      spawnTone(2820.0f, 0.28f, Wave::Triangle, 0.10f * g, 1540.0f, false, -ev.pan * 0.6f);
      spawnNoise(0.18f, 0.14f * g, ev.pan);
      break;
    case story::Ep2FoleyKind::ShockwaveBoom:
      spawnTone(125.0f, 0.68f, Wave::Sine, 0.32f * g, 26.0f, true, 0.0f);
      spawnNoise(0.38f, 0.20f * g, 0.0f);
      break;
    case story::Ep2FoleyKind::StageCut:
      spawnTone(220.0f, 0.24f, Wave::Sine, 0.18f, 62.0f, true, 0.0f);
      spawnNoise(0.14f, 0.12f, 0.0f);
      break;
    default: break;
  }
}

void NativeSynthAudio::triggerEp2Events(const std::vector<story::Ep2AudioEvent>& events) {
  if (!playing_.load(std::memory_order_relaxed) || events.empty()) return;
  std::lock_guard<std::mutex> lk(voiceMutex_);
  for (const auto& ev : events) {
    if (triggeredVfx_.insert(ev.eventId).second) {
      playEp2Foley(ev);
    }
  }
}

void NativeSynthAudio::syncTimeline(float storyTime) {
  if (!playing_.load(std::memory_order_relaxed)) return;

  const uint32_t ep = episodeIndex_.load(std::memory_order_relaxed);
  const float stepRate = (ep == 2u) ? 5.5f : 4.0f;

  std::lock_guard<std::mutex> lk(voiceMutex_);
  if (std::abs(storyTime - lastStoryTime_) > 1.5f) {
    lastStepIndex_ = static_cast<int>(std::floor(storyTime * stepRate)) - 1;
    triggeredVfx_.clear();
  }
  const float deltaT = std::max(0.0f, storyTime - lastStoryTime_);
  lastStoryTime_ = storyTime;

  const float ts = timeScale_.load(std::memory_order_relaxed);
  if (ts <= 0.55f) {
    heartbeatAccum_ += deltaT / std::max(0.2f, ts);
    const float interval = (ts <= 0.30f) ? 0.85f : 0.62f;
    if (heartbeatAccum_ >= interval) {
      heartbeatAccum_ = 0.0f;
      spawnTone(54.0f, 0.32f, Wave::Sine, 0.25f, 32.0f, true);
    }
  }

  const int step = static_cast<int>(std::floor(storyTime * stepRate));
  if (step > lastStepIndex_) {
    lastStepIndex_ = step;
    if (ep == 2u) playEp2MusicStep(step, storyTime);
    else          playMusicStep(step, storyTime);
  }

  if (ep == 1u) {
    for (const auto& ev : story::getVfxEvents()) {
      if (storyTime >= ev.t && storyTime < ev.t + 0.35f && triggeredVfx_.insert(ev.idHash).second) {
        playVfxSound(ev);
      }
    }
  }
}

void NativeSynthAudio::renderFrames(int16_t* outInterleavedStereo, size_t frameCount) {
  const bool isPlaying = playing_.load(std::memory_order_relaxed);
  const bool isMuted = muted_.load(std::memory_order_relaxed);
  if (!isPlaying || isMuted) {
    std::memset(outInterleavedStereo, 0, frameCount * CHANNELS * sizeof(int16_t));
    if (recording_.load(std::memory_order_relaxed)) {
      std::lock_guard<std::mutex> rlk(recMutex_);
      for (size_t i = 0; i < frameCount * CHANNELS; ++i) {
        if (recCount_ < REC_RING_CAPACITY) {
          recRing_[(recHead_ + recCount_) % REC_RING_CAPACITY] = 0;
          ++recCount_;
        }
      }
    }
    return;
  }

  const float ts = timeScale_.load(std::memory_order_relaxed);
  const float targetCutoff = (ts <= 0.30f) ? 620.0f : (ts <= 0.60f ? 2100.0f : 18000.0f);
  const float targetQ = (ts <= 0.30f) ? 3.2f : (ts <= 0.60f ? 1.8f : 0.9f);
  if (std::abs(targetCutoff - currentCutoff_) > 5.0f) {
    currentCutoff_ += (targetCutoff - currentCutoff_) * 0.15f;
    currentQ_ += (targetQ - currentQ_) * 0.15f;
    masterFilter_.configure(currentCutoff_, currentQ_, static_cast<float>(SAMPLE_RATE));
  }

  constexpr float invSr = 1.0f / static_cast<float>(SAMPLE_RATE);

  {
    std::lock_guard<std::mutex> lk(voiceMutex_);
    for (size_t i = 0; i < frameCount; ++i) {
      float mixL = 0.0f, mixR = 0.0f;
      for (auto& v : voices_) {
        if (!v.active) continue;
        const float u = v.elapsed / v.duration;
        if (u >= 1.0f) { v.active = false; continue; }

        const float env = (v.elapsed < 0.012f) ? (v.elapsed / 0.012f) : std::exp(-3.6f * u);
        const float freq = v.freqStart * std::pow(v.freqEnd / std::max(20.0f, v.freqStart), u);
        v.phase += freq * invSr;
        if (v.phase >= 1.0f) v.phase -= std::floor(v.phase);

        float sample = 0.0f;
        switch (v.wave) {
          case Wave::Sine:     sample = std::sin(v.phase * TWO_PI); break;
          case Wave::Triangle: sample = 4.0f * std::abs(v.phase - 0.5f) - 1.0f; break;
          case Wave::Sawtooth: sample = 2.0f * v.phase - 1.0f; break;
          case Wave::Square:   sample = (v.phase < 0.5f) ? 0.8f : -0.8f; break;
          case Wave::Noise:
            v.rng = v.rng * 1664525u + 1013904223u;
            sample = (static_cast<float>((v.rng >> 8) & 0xFFFFu) / 32768.0f) - 1.0f;
            break;
        }
        const float s = sample * v.gain * env;
        mixL += s * (0.707f - v.pan * 0.35f);
        mixR += s * (0.707f + v.pan * 0.35f);
        v.elapsed += invSr;
      }

      masterFilter_.process(mixL, mixR);
      // Soft clip limiter to prevent digital clipping during climax clashes
      const float outL = std::tanh(mixL * 0.85f);
      const float outR = std::tanh(mixR * 0.85f);
      outInterleavedStereo[i * 2 + 0] = static_cast<int16_t>(std::clamp(outL, -1.0f, 1.0f) * 32767.0f);
      outInterleavedStereo[i * 2 + 1] = static_cast<int16_t>(std::clamp(outR, -1.0f, 1.0f) * 32767.0f);
    }
  }

  if (recording_.load(std::memory_order_relaxed)) {
    std::lock_guard<std::mutex> rlk(recMutex_);
    const size_t totalSamples = frameCount * CHANNELS;
    for (size_t i = 0; i < totalSamples; ++i) {
      if (recCount_ < REC_RING_CAPACITY) {
        recRing_[(recHead_ + recCount_) % REC_RING_CAPACITY] = outInterleavedStereo[i];
        ++recCount_;
      }
    }
  }
}

} // namespace ie10::audio
