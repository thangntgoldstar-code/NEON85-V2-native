#include "audio_engine.hpp"
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <algorithm>
#include <cmath>
#include <unistd.h>

namespace neon85 {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kSampleRate = 44100.0f;

float detuneRatio(float cents) {
  return std::pow(2.0f, cents / 1200.0f);
}

float polyBlep(float t, float dt) {
  if (t < dt) {
    t /= dt;
    return t + t - t * t - 1.0f;
  }
  if (t > 1.0f - dt) {
    t = (t - 1.0f) / dt;
    return t * t + t + t + 1.0f;
  }
  return 0.0f;
}

float oscSample(int waveInt, float phase, float dtPhase) {
  float p = phase - std::floor(phase);
  switch (waveInt) {
    case 0: // Sine
      return std::sin(p * 2.0f * kPi);
    case 1: // Triangle
      return 1.0f - 4.0f * std::fabs(p - 0.5f);
    case 2: { // Bandlimited Sawtooth (PolyBLEP eliminates mosquito-like aliasing buzz)
      float s = 2.0f * p - 1.0f;
      s -= polyBlep(p, dtPhase);
      return s;
    }
    case 3: // Bandlimited Square
    default: {
      float s = (p < 0.5f) ? 0.9f : -0.9f;
      s += polyBlep(p, dtPhase) * 0.9f;
      float pHalf = p + 0.5f;
      if (pHalf >= 1.0f) pHalf -= 1.0f;
      s -= polyBlep(pHalf, dtPhase) * 0.9f;
      return s;
    }
  }
}

} // namespace

void AudioEngine::postMixCallback(void* udata, uint8_t* stream, int len) {
  auto* self = static_cast<AudioEngine*>(udata);
  if (!self) return;
  int numFrames = len / 4; // 16-bit stereo = 4 bytes per frame
  self->mixIntoStream(reinterpret_cast<int16_t*>(stream), numFrames);
}

bool AudioEngine::init(const std::string& appDir) {
  appDir_ = appDir;
  int flags = MIX_INIT_MP3 | MIX_INIT_OGG;
  Mix_Init(flags);
  if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 1024) != 0) {
    std::fprintf(stderr, "[NEON85] SDL_mixer disabled: %s\n", Mix_GetError());
    audioReady_ = false;
    return false;
  }
  Mix_AllocateChannels(4);
  Mix_SetPostMix(&AudioEngine::postMixCallback, this);
  audioReady_ = true;
  return true;
}

void AudioEngine::shutdown() {
  if (!audioReady_) return;
  Mix_SetPostMix(nullptr, nullptr);
  stopAlarm();
  stopCustomAmbient(0);
  Mix_CloseAudio();
  Mix_Quit();
  audioReady_ = false;
}

std::string AudioEngine::probeCustomAudio(const std::string& folder, const std::string& id) {
  std::string cacheKey = folder + ":" + id;
  auto it = probeCache_.find(cacheKey);
  if (it != probeCache_.end()) return it->second;

  static const char* kExts[] = {"mp3", "ogg", "wav", "m4a"};
  for (const char* ext : kExts) {
    std::string candidate = appDir_ + "/audio/" + folder + "/" + id + "." + ext;
    if (access(candidate.c_str(), R_OK) == 0) {
      probeCache_[cacheKey] = candidate;
      return candidate;
    }
  }
  probeCache_[cacheKey] = "";
  return "";
}

void AudioEngine::stopCustomAmbient(int fadeMs) {
  if (currentMusic_) {
    if (fadeMs > 0) {
      Mix_FadeOutMusic(fadeMs);
    } else {
      Mix_HaltMusic();
    }
    Mix_FreeMusic(currentMusic_);
    currentMusic_ = nullptr;
  }
  customAmbientPlaying_ = false;
}

void AudioEngine::startCustomAmbient(const std::string& path, BackdropStyle /*style*/) {
  if (!audioReady_) return;
  if (currentMusic_) {
    Mix_HaltMusic();
    Mix_FreeMusic(currentMusic_);
    currentMusic_ = nullptr;
  }
  currentMusic_ = Mix_LoadMUS(path.c_str());
  if (currentMusic_) {
    Mix_VolumeMusic(int(MIX_MAX_VOLUME * 0.45f));
    Mix_FadeInMusic(currentMusic_, -1, 1400);
    customAmbientPlaying_ = true;
    std::lock_guard<std::mutex> lk(mtx_);
    synthAmbientActive_ = false;
    ambientTargetGain_ = 0.0f;
  } else {
    customAmbientPlaying_ = false;
  }
}

void AudioEngine::syncAmbientMusic(bool enabled, BackdropStyle style) {
  if (!audioReady_) return;
  bool styleChanged = (style != currentBackdrop_);
  bool enableChanged = (enabled != ambientEnabled_);
  ambientEnabled_ = enabled;
  currentBackdrop_ = style;

  if (!enabled) {
    stopCustomAmbient(600);
    std::lock_guard<std::mutex> lk(mtx_);
    synthAmbientActive_ = false;
    ambientTargetGain_ = 0.0f;
    return;
  }

  if (!enableChanged && !styleChanged && (customAmbientPlaying_ || synthAmbientActive_)) {
    return;
  }

  std::string customPath = probeCustomAudio("music", toKey(style));
  if (!customPath.empty()) {
    startCustomAmbient(customPath, style);
    if (customAmbientPlaying_) return;
  }

  stopCustomAmbient(400);
  std::lock_guard<std::mutex> lk(mtx_);
  // Clear old ambient voices cleanly on backdrop switch
  for (auto& v : voices_) {
    if (!v.isAlarm) v.active = false;
  }
  synthAmbientActive_ = true;
  ambientTargetGain_ = 0.64f;
  ambientStep_ = 0;

  static const float kPeriods[14] = {
      4.0f, 4.5f, 4.0f, 4.5f, 5.0f, 4.5f, 4.5f,
      4.5f, 3.5f, 4.0f, 4.0f, 4.5f, 4.5f, 5.0f};
  barPeriod_ = kPeriods[static_cast<int>(style)];
  barTimer_ = barPeriod_; // triggers first chord immediately
}

void AudioEngine::update(float dtSec) {
  if (!audioReady_) return;
  std::lock_guard<std::mutex> lk(mtx_);

  // Smooth fade for ambient master gain
  float rate = (ambientTargetGain_ > ambientMasterGain_) ? 0.25f : 0.6f;
  if (ambientMasterGain_ < ambientTargetGain_) {
    ambientMasterGain_ = std::min(ambientTargetGain_, ambientMasterGain_ + rate * dtSec);
  } else if (ambientMasterGain_ > ambientTargetGain_) {
    ambientMasterGain_ = std::max(ambientTargetGain_, ambientMasterGain_ - rate * dtSec);
  }

  if (synthAmbientActive_) {
    barTimer_ += dtSec;
    if (barTimer_ >= barPeriod_) {
      barTimer_ -= barPeriod_;
      scheduleSynthChordBar(currentBackdrop_, ambientStep_++);
    }
  }

  if (alarmLooping_) {
    alarmLoopTimer_ += dtSec;
    if (alarmLoopTimer_ >= alarmLoopPeriod_) {
      alarmLoopTimer_ -= alarmLoopPeriod_;
      scheduleAlarmSynthLocked(activeAlarmSound_);
    }
  }
}

void AudioEngine::spawnVoiceLocked(const SynthVoice& v) {
  int slot = -1;
  for (int i = 0; i < kMaxVoices; ++i) {
    if (!voices_[i].active) { slot = i; break; }
  }
  if (slot < 0) {
    // Steal oldest non-alarm voice
    float bestAge = -1.0f;
    for (int i = 0; i < kMaxVoices; ++i) {
      if (!voices_[i].isAlarm && voices_[i].elapsed > bestAge) {
        bestAge = voices_[i].elapsed;
        slot = i;
      }
    }
    if (slot < 0) slot = 0;
  }
  voices_[slot] = v;
  voices_[slot].active = true;
}

void AudioEngine::scheduleSynthChordBar(BackdropStyle style, int step) {
  auto addNote = [&](float freq, float delay, float dur, float vol, WaveType wave,
                     float cutoff = 1600.0f, float detuneCents = 0.0f) {
    SynthVoice v;
    v.wave = wave;
    v.freq = freq * (detuneCents != 0.0f ? detuneRatio(detuneCents) : 1.0f);
    v.targetFreq = v.freq;
    v.lpfCutoff = std::max(cutoff, 900.0f);
    v.lpfEndCutoff = std::max(520.0f, cutoff * 0.58f);
    v.gainPeak = vol;
    v.pan = (detuneCents < 0.0f) ? -0.18f : (detuneCents > 0.0f ? 0.18f : 0.0f);
    v.delay = delay;
    v.attack = std::max(0.025f, std::min(0.6f, dur * 0.25f));
    v.decay = std::min(1.1f, dur * 0.4f);
    v.totalDur = dur;
    v.isAlarm = false;
    spawnVoiceLocked(v);
  };

  auto addChord = [&](const std::vector<float>& freqs, float dur, float vol, WaveType wave, float cutoff) {
    for (size_t i = 0; i < freqs.size(); ++i) {
      addNote(freqs[i], 0.0f, dur, vol, wave, cutoff, (i % 2 == 0) ? -5.0f : 5.0f);
    }
  };

  if (style == BackdropStyle::Grid) {
    static const std::vector<std::vector<float>> kChords = {
        {220.0f, 261.63f, 329.63f, 392.0f},
        {174.61f, 220.0f, 261.63f, 329.63f},
        {130.81f, 196.0f, 261.63f, 329.63f},
        {196.0f, 246.94f, 293.66f, 392.0f},
        {146.83f, 220.0f, 261.63f, 349.23f},
        {174.61f, 220.0f, 261.63f, 329.63f},
        {164.81f, 246.94f, 329.63f, 392.0f},
        {164.81f, 207.65f, 246.94f, 329.63f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 4.3f, 0.105f, WaveType::Sawtooth, 1450.0f);
    for (int b = 0; b < 8; ++b) {
      addNote(c[0] * 0.5f, b * 0.5f, 0.42f, 0.125f, WaveType::Triangle, 950.0f);
    }
    const float offsets[4] = {0.0f, 1.0f, 2.25f, 3.0f};
    for (int idx = 0; idx < 4; ++idx) {
      if ((step + idx) % 2 == 0) {
        float nf = c[(idx + step) % c.size()] * (step % 3 == 0 ? 2.0f : 1.0f);
        addNote(nf, offsets[idx], 0.85f, 0.055f, WaveType::Sine, 1800.0f);
      }
    }
  } else if (style == BackdropStyle::Warp) {
    static const std::vector<std::vector<float>> kChords = {
        {146.83f, 220.0f, 329.63f}, {164.81f, 246.94f, 369.99f},
        {130.81f, 196.0f, 293.66f}, {110.0f, 164.81f, 246.94f},
        {146.83f, 220.0f, 293.66f}, {196.0f, 293.66f, 440.0f},
        {164.81f, 246.94f, 329.63f}, {110.0f, 164.81f, 220.0f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 4.8f, 0.11f, WaveType::Triangle, 1100.0f);
    addNote(c[0] * 0.5f, 0.0f, 4.6f, 0.11f, WaveType::Sine, 420.0f);
    addNote(c[(step * 5 + 1) % c.size()] * 2.0f, 1.2f + (step % 3) * 0.7f, 1.9f, 0.04f, WaveType::Sine, 2400.0f);
  } else if (style == BackdropStyle::Wave) {
    static const std::vector<std::vector<float>> kChords = {
        {174.61f, 220.0f, 261.63f, 329.63f}, {164.81f, 196.0f, 246.94f, 293.66f},
        {146.83f, 174.61f, 220.0f, 329.63f}, {130.81f, 164.81f, 196.0f, 246.94f},
        {233.08f, 293.66f, 349.23f, 440.0f}, {220.0f, 261.63f, 329.63f, 392.0f},
        {196.0f, 233.08f, 293.66f, 349.23f}, {130.81f, 196.0f, 233.08f, 293.66f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 4.3f, 0.10f, WaveType::Sine, 1400.0f);
    addNote(c[0] * 0.5f, 0.0f, 3.8f, 0.12f, WaveType::Sine, 480.0f);
    for (size_t idx = 0; idx < c.size(); ++idx) {
      if ((step + int(idx)) % 2 == 1) {
        addNote(c[idx] * 2.0f, 0.4f + idx * 0.8f, 1.1f, 0.035f, WaveType::Triangle, 1500.0f);
      }
    }
  } else if (style == BackdropStyle::Rain) {
    static const std::vector<std::vector<float>> kChords = {
        {130.81f, 155.56f, 196.0f, 293.66f}, {207.65f, 261.63f, 311.13f, 392.0f},
        {174.61f, 207.65f, 261.63f, 392.0f}, {196.0f, 261.63f, 293.66f, 349.23f},
        {155.56f, 196.0f, 233.08f, 293.66f}, {174.61f, 207.65f, 261.63f, 311.13f},
        {207.65f, 261.63f, 311.13f, 392.0f}, {196.0f, 246.94f, 293.66f, 349.23f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 4.8f, 0.09f, WaveType::Triangle, 840.0f);
    const float drops[3] = {0.6f, 1.9f, 3.1f};
    for (int idx = 0; idx < 3; ++idx) {
      addNote(c[(step + idx * 2) % c.size()] * 2.0f, drops[idx], 1.6f, 0.042f, WaveType::Sine, 1650.0f);
    }
  } else if (style == BackdropStyle::Aurora) {
    static const std::vector<std::vector<float>> kChords = {
        {164.81f, 246.94f, 311.13f, 369.99f}, {185.0f, 246.94f, 329.63f, 415.3f},
        {138.59f, 207.65f, 246.94f, 329.63f}, {246.94f, 311.13f, 369.99f, 466.16f},
        {220.0f, 277.18f, 329.63f, 415.3f},   {185.0f, 220.0f, 277.18f, 329.63f},
        {246.94f, 329.63f, 369.99f, 440.0f},  {164.81f, 207.65f, 246.94f, 369.99f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 5.4f, 0.095f, WaveType::Sine, 1700.0f);
    addNote(c[0] * 0.5f, 0.0f, 5.0f, 0.1f, WaveType::Sine, 380.0f);
    addNote(c[(step * 3 + 2) % c.size()] * 2.0f, 1.4f, 2.4f, 0.032f, WaveType::Sine, 2600.0f);
    if (step % 2 == 0) addNote(c[3] * 2.0f, 3.2f, 2.1f, 0.028f, WaveType::Sine, 2800.0f);
  } else if (style == BackdropStyle::Fluid) {
    static const std::vector<std::vector<float>> kChords = {
        {174.61f, 220.0f, 261.63f, 329.63f, 392.0f}, {196.0f, 246.94f, 293.66f, 369.99f, 440.0f},
        {164.81f, 207.65f, 246.94f, 329.63f, 392.0f}, {146.83f, 174.61f, 220.0f, 261.63f, 329.63f},
        {130.81f, 164.81f, 196.0f, 246.94f, 293.66f}, {220.0f, 261.63f, 329.63f, 392.0f, 493.88f},
        {174.61f, 220.0f, 261.63f, 349.23f, 392.0f}, {196.0f, 246.94f, 293.66f, 349.23f, 440.0f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord({c[0], c[1], c[2], c[3]}, 4.9f, 0.088f, WaveType::Sine, 1500.0f);
    addNote(c[0] * 0.5f, 0.0f, 4.4f, 0.1f, WaveType::Sine, 420.0f);
    const float offs[4] = {0.4f, 1.45f, 2.5f, 3.55f};
    for (int i = 0; i < 4; ++i) {
      addNote(c[(step + i * 2) % c.size()] * 2.0f, offs[i], 1.4f, 0.032f, WaveType::Triangle, 1900.0f);
    }
  } else if (style == BackdropStyle::Matrix) {
    static const std::vector<std::vector<float>> kChords = {
        {164.81f, 196.0f, 246.94f}, {196.0f, 246.94f, 293.66f},
        {146.83f, 220.0f, 293.66f}, {123.47f, 185.0f, 246.94f},
        {130.81f, 196.0f, 261.63f}, {110.0f, 164.81f, 220.0f},
        {123.47f, 196.0f, 246.94f}, {164.81f, 246.94f, 329.63f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 3.7f, 0.08f, WaveType::Triangle, 980.0f);
    for (int i = 0; i < 6; ++i) {
      float n = c[(i + step) % c.size()] * (i % 3 == 2 ? 2.0f : 1.0f);
      addNote(n, i * 0.58f, 0.45f, 0.045f, WaveType::Sine, 1350.0f);
    }
  } else if (style == BackdropStyle::Highway) {
    static const std::vector<std::vector<float>> kChords = {
        {185.0f, 220.0f, 277.18f, 329.63f}, {146.83f, 220.0f, 277.18f, 369.99f},
        {220.0f, 277.18f, 329.63f, 440.0f}, {164.81f, 207.65f, 246.94f, 329.63f},
        {123.47f, 185.0f, 220.0f, 293.66f}, {185.0f, 220.0f, 277.18f, 329.63f},
        {146.83f, 220.0f, 277.18f, 329.63f}, {138.59f, 207.65f, 246.94f, 329.63f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 4.3f, 0.105f, WaveType::Sawtooth, 1400.0f);
    for (int b = 0; b < 8; ++b) {
      addNote(c[0] * 0.5f, b * 0.5f, 0.38f, 0.125f, WaveType::Triangle, 920.0f);
    }
    addNote(c[2] * 2.0f, 0.5f, 1.3f, 0.055f, WaveType::Triangle, 1950.0f);
    addNote(c[(step + 1) % c.size()] * 2.0f, 2.25f, 1.4f, 0.05f, WaveType::Sine, 1950.0f);
  } else if (style == BackdropStyle::Tunnel) {
    static const std::vector<std::vector<float>> kChords = {
        {196.0f, 233.08f, 293.66f, 349.23f}, {155.56f, 196.0f, 233.08f, 293.66f},
        {233.08f, 293.66f, 349.23f, 466.16f}, {174.61f, 220.0f, 261.63f, 349.23f},
        {130.81f, 196.0f, 233.08f, 293.66f}, {196.0f, 233.08f, 293.66f, 392.0f},
        {155.56f, 233.08f, 293.66f, 392.0f}, {146.83f, 196.0f, 220.0f, 293.66f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 4.3f, 0.105f, WaveType::Sawtooth, 1320.0f);
    addNote(c[0] * 0.5f, 0.0f, 3.9f, 0.125f, WaveType::Sine, 860.0f);
    const float offs[4] = {0.4f, 1.4f, 2.4f, 3.2f};
    for (int i = 0; i < 4; ++i) {
      addNote(c[(i + step) % c.size()] * 2.0f, offs[i], 0.8f, 0.048f, WaveType::Sine, 1900.0f);
    }
  } else if (style == BackdropStyle::Fireflies) {
    static const std::vector<std::vector<float>> kChords = {
        {174.61f, 261.63f, 329.63f, 392.0f}, {164.81f, 246.94f, 293.66f, 392.0f},
        {146.83f, 220.0f, 261.63f, 329.63f}, {130.81f, 196.0f, 246.94f, 329.63f},
        {220.0f, 261.63f, 329.63f, 440.0f},  {174.61f, 220.0f, 293.66f, 349.23f},
        {196.0f, 246.94f, 293.66f, 349.23f}, {130.81f, 196.0f, 261.63f, 329.63f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 4.9f, 0.088f, WaveType::Sine, 1200.0f);
    addNote(c[0] * 0.5f, 0.0f, 4.4f, 0.095f, WaveType::Sine, 400.0f);
    const float offs[4] = {0.45f, 1.55f, 2.75f, 3.65f};
    for (int i = 0; i < 4; ++i) {
      if ((step + i) % 2 == 0 || i == 1) {
        addNote(c[(step * 2 + i) % c.size()] * 2.0f, offs[i], 1.45f, 0.036f, WaveType::Sine, 2200.0f);
      }
    }
  } else if (style == BackdropStyle::Ribbon) {
    static const std::vector<std::vector<float>> kChords = {
        {164.81f, 246.94f, 329.63f, 392.0f}, {196.0f, 293.66f, 369.99f, 440.0f},
        {146.83f, 220.0f, 293.66f, 369.99f}, {130.81f, 196.0f, 246.94f, 329.63f},
        {220.0f, 261.63f, 329.63f, 392.0f},  {196.0f, 246.94f, 329.63f, 369.99f},
        {174.61f, 261.63f, 329.63f, 392.0f}, {146.83f, 220.0f, 261.63f, 329.63f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 4.9f, 0.088f, WaveType::Sine, 1480.0f);
    addNote(c[0] * 0.5f, 0.0f, 4.5f, 0.095f, WaveType::Sine, 420.0f);
    const float offs[5] = {0.3f, 1.0f, 1.75f, 2.55f, 3.35f};
    for (int i = 0; i < 5; ++i) {
      addNote(c[(step + i) % c.size()] * 2.0f, offs[i], 1.35f, 0.032f, WaveType::Triangle, 1750.0f);
    }
  } else if (style == BackdropStyle::Bubbles) {
    static const std::vector<std::vector<float>> kChords = {
        {174.61f, 220.0f, 293.66f, 392.0f}, {196.0f, 246.94f, 329.63f, 440.0f},
        {130.81f, 196.0f, 246.94f, 329.63f}, {220.0f, 261.63f, 329.63f, 440.0f},
        {146.83f, 220.0f, 261.63f, 329.63f}, {164.81f, 246.94f, 293.66f, 392.0f},
        {174.61f, 261.63f, 329.63f, 392.0f}, {196.0f, 261.63f, 293.66f, 392.0f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord(c, 5.0f, 0.086f, WaveType::Sine, 1360.0f);
    addNote(c[0] * 0.5f, 0.0f, 4.5f, 0.09f, WaveType::Sine, 390.0f);
    const float offs[5] = {0.45f, 1.25f, 2.2f, 3.1f, 3.85f};
    for (int i = 0; i < 5; ++i) {
      if ((step + i) % 2 == 0 || i == 2) {
        addNote(c[(step * 2 + i) % c.size()] * 2.0f, offs[i], 1.2f, 0.034f, WaveType::Sine, 2400.0f);
      }
    }
  } else if (style == BackdropStyle::Prism) {
    static const std::vector<std::vector<float>> kChords = {
        {196.0f, 293.66f, 369.99f, 440.0f}, {220.0f, 329.63f, 415.3f, 493.88f},
        {164.81f, 246.94f, 329.63f, 392.0f}, {146.83f, 220.0f, 293.66f, 369.99f},
        {130.81f, 196.0f, 293.66f, 329.63f}, {246.94f, 369.99f, 440.0f, 587.33f},
        {174.61f, 261.63f, 329.63f, 392.0f}, {196.0f, 246.94f, 329.63f, 440.0f},
    };
    const auto& c = kChords[step % kChords.size()];
    addChord({c[0], c[1], c[2]}, 4.9f, 0.085f, WaveType::Sine, 1650.0f);
    addNote(c[0] * 0.5f, 0.0f, 4.4f, 0.095f, WaveType::Sine, 400.0f);
    const float offs[4] = {0.35f, 1.4f, 2.6f, 3.6f};
    for (int i = 0; i < 4; ++i) {
      float chime = c[(step + i) % c.size()] * (i % 2 == 0 ? 2.0f : 3.0f);
      addNote(chime, offs[i], 1.7f, 0.028f, WaveType::Sine, 3000.0f);
    }
  } else {
    static const std::vector<std::vector<float>> kChords = {
        {130.81f, 196.0f, 293.66f}, {110.0f, 164.81f, 246.94f},
        {146.83f, 220.0f, 329.63f}, {130.81f, 196.0f, 261.63f},
    };
    addChord(kChords[step % kChords.size()], 5.4f, 0.075f, WaveType::Sine, 620.0f);
  }
}

void AudioEngine::playUiTick() {
  if (!audioReady_) return;
  std::lock_guard<std::mutex> lk(mtx_);
  SynthVoice v;
  v.wave = WaveType::Triangle;
  v.freq = 640.0f;
  v.targetFreq = 980.0f;
  v.lpfCutoff = 3200.0f;
  v.lpfEndCutoff = 2600.0f;
  v.gainPeak = 0.14f;
  v.attack = 0.004f;
  v.decay = 0.045f;
  v.totalDur = 0.055f;
  v.isAlarm = true; // bypass ambient fadeout
  spawnVoiceLocked(v);
}

void AudioEngine::scheduleAlarmSynthLocked(AlarmSoundId soundId) {
  if (soundId == AlarmSoundId::Outrun) {
    const float freqs[5] = {440.0f, 523.25f, 659.25f, 783.99f, 880.0f};
    for (int i = 0; i < 5; ++i) {
      SynthVoice v;
      v.wave = WaveType::Sawtooth;
      v.freq = freqs[i];
      v.targetFreq = freqs[i];
      v.lpfCutoff = 2600.0f;
      v.lpfEndCutoff = 900.0f;
      v.gainPeak = 0.24f;
      v.delay = i * 0.11f;
      v.attack = 0.02f;
      v.decay = 0.35f;
      v.totalDur = 0.43f;
      v.isAlarm = true;
      spawnVoiceLocked(v);
    }
  } else if (soundId == AlarmSoundId::Laser) {
    const float offs[3] = {0.0f, 0.22f, 0.44f};
    for (float off : offs) {
      SynthVoice v;
      v.wave = WaveType::Square;
      v.freq = 1180.0f;
      v.targetFreq = 340.0f;
      v.lpfCutoff = 4000.0f;
      v.lpfEndCutoff = 1200.0f;
      v.gainPeak = 0.20f;
      v.delay = off;
      v.attack = 0.005f;
      v.decay = 0.16f;
      v.totalDur = 0.18f;
      v.isAlarm = true;
      spawnVoiceLocked(v);
    }
  } else if (soundId == AlarmSoundId::Midnight) {
    const float chord[4] = {261.63f, 329.63f, 392.0f, 493.88f};
    for (float f : chord) {
      SynthVoice v;
      v.wave = WaveType::Sine;
      v.freq = f;
      v.targetFreq = f;
      v.lpfCutoff = 2400.0f;
      v.lpfEndCutoff = 1600.0f;
      v.gainPeak = 0.11f;
      v.attack = 0.32f;
      v.decay = 0.9f;
      v.totalDur = 1.38f;
      v.isAlarm = true;
      spawnVoiceLocked(v);
    }
  } else if (soundId == AlarmSoundId::Crystal) {
    const float notes[3] = {880.0f, 1318.5f, 1760.0f};
    for (int i = 0; i < 3; ++i) {
      SynthVoice v;
      v.wave = WaveType::Sine;
      v.freq = notes[i];
      v.targetFreq = notes[i];
      v.fmModFreq = notes[i] * 2.5f;
      v.fmDepthHz = 240.0f;
      v.fmEndDepthHz = 10.0f;
      v.lpfCutoff = 6000.0f;
      v.lpfEndCutoff = 4000.0f;
      v.gainPeak = 0.18f;
      v.delay = i * 0.18f;
      v.attack = 0.006f;
      v.decay = 0.65f;
      v.totalDur = 0.76f;
      v.isAlarm = true;
      spawnVoiceLocked(v);
    }
  } else {
    const float offs[4] = {0.0f, 0.13f, 0.26f, 0.39f};
    for (float off : offs) {
      SynthVoice v;
      v.wave = WaveType::Square;
      v.freq = 2048.0f;
      v.targetFreq = 2048.0f;
      v.lpfCutoff = 7000.0f;
      v.lpfEndCutoff = 6000.0f;
      v.gainPeak = 0.13f;
      v.delay = off;
      v.attack = 0.003f;
      v.decay = 0.02f;
      v.totalDur = 0.075f;
      v.isAlarm = true;
      spawnVoiceLocked(v);
    }
  }
}

void AudioEngine::stopAlarm() {
  if (!audioReady_) return;
  if (alarmChannel_ >= 0) {
    Mix_HaltChannel(alarmChannel_);
    alarmChannel_ = -1;
  }
  if (currentAlarmChunk_) {
    Mix_FreeChunk(currentAlarmChunk_);
    currentAlarmChunk_ = nullptr;
  }
  std::lock_guard<std::mutex> lk(mtx_);
  alarmLooping_ = false;
  for (auto& v : voices_) {
    if (v.isAlarm && v.totalDur > 0.1f) v.active = false;
  }
}

void AudioEngine::playSinglePhrase(AlarmSoundId soundId) {
  if (!audioReady_) return;
  stopAlarm();
  std::string path = probeCustomAudio("alarms", toKey(soundId));
  if (!path.empty()) {
    currentAlarmChunk_ = Mix_LoadWAV(path.c_str());
    if (currentAlarmChunk_) {
      Mix_VolumeChunk(currentAlarmChunk_, int(MIX_MAX_VOLUME * 0.80f));
      alarmChannel_ = Mix_PlayChannel(-1, currentAlarmChunk_, 0);
      if (alarmChannel_ >= 0) return;
    }
  }
  std::lock_guard<std::mutex> lk(mtx_);
  scheduleAlarmSynthLocked(soundId);
}

void AudioEngine::startLoopingAlarm(AlarmSoundId soundId) {
  if (!audioReady_) return;
  stopAlarm();
  std::string path = probeCustomAudio("alarms", toKey(soundId));
  if (!path.empty()) {
    currentAlarmChunk_ = Mix_LoadWAV(path.c_str());
    if (currentAlarmChunk_) {
      Mix_VolumeChunk(currentAlarmChunk_, int(MIX_MAX_VOLUME * 0.85f));
      alarmChannel_ = Mix_PlayChannel(-1, currentAlarmChunk_, -1);
      if (alarmChannel_ >= 0) return;
    }
  }
  std::lock_guard<std::mutex> lk(mtx_);
  alarmLooping_ = true;
  activeAlarmSound_ = soundId;
  alarmLoopPeriod_ = (soundId == AlarmSoundId::Midnight) ? 1.6f : 1.2f;
  alarmLoopTimer_ = 0.0f;
  scheduleAlarmSynthLocked(soundId);
}

void AudioEngine::mixIntoStream(int16_t* samples, int numFrames) {
  std::unique_lock<std::mutex> lk(mtx_, std::try_to_lock);
  if (!lk.owns_lock()) return;

  const float dt = 1.0f / kSampleRate;
  const bool emitRainNoise = synthAmbientActive_ && (currentBackdrop_ == BackdropStyle::Rain) &&
                             (ambientMasterGain_ > 0.002f);

  for (int f = 0; f < numFrames; ++f) {
    float left = 0.0f;
    float right = 0.0f;

    if (emitRainNoise) {
      rngState_ = rngState_ * 1664525u + 1013904223u;
      float white = (float((rngState_ >> 8) & 0xFFFF) / 32768.0f) - 1.0f;
      rainB0_ = 0.99765f * rainB0_ + white * 0.099046f;
      rainB1_ = 0.96300f * rainB1_ + white * 0.2965164f;
      rainB2_ = 0.57000f * rainB2_ + white * 1.0526913f;
      float pink = (rainB0_ + rainB1_ + rainB2_ + white * 0.1848f) * 0.05f;
      // Gentle bandpass around 1150 Hz
      float lp = rainBpL_ + 0.14f * (pink - rainBpL_);
      rainBpL_ = lp;
      float hp = lp - rainBpB_;
      rainBpB_ += 0.07f * hp;
      float rainSample = hp * 0.45f * ambientMasterGain_;
      left += rainSample;
      right += rainSample;
    }

    for (int vi = 0; vi < kMaxVoices; ++vi) {
      SynthVoice& v = voices_[vi];
      if (!v.active) continue;

      if (v.delay > 0.0f) {
        v.delay -= dt;
        continue;
      }

      float t = v.elapsed / std::max(0.001f, v.totalDur);
      if (t >= 1.0f) {
        v.active = false;
        continue;
      }

      float instFreq = v.freq + (v.targetFreq - v.freq) * t;
      if (v.fmModFreq > 0.0f) {
        v.fmPhase += v.fmModFreq * dt;
        if (v.fmPhase >= 1.0f) v.fmPhase -= std::floor(v.fmPhase);
        float depth = v.fmDepthHz + (v.fmEndDepthHz - v.fmDepthHz) * t;
        instFreq += std::sin(v.fmPhase * 2.0f * kPi) * depth;
      }

      float dtPhase = std::max(20.0f, instFreq) * dt;
      v.phase += dtPhase;
      if (v.phase >= 1.0f) v.phase -= std::floor(v.phase);

      float raw = oscSample(static_cast<int>(v.wave), v.phase, dtPhase);
      float cutoff = v.lpfCutoff + (v.lpfEndCutoff - v.lpfCutoff) * t;
      float alpha = std::min(0.95f, (2.0f * kPi * cutoff) / (2.0f * kPi * cutoff + kSampleRate));
      v.lpfState += alpha * (raw - v.lpfState);

      float env = 1.0f;
      if (v.elapsed < v.attack && v.attack > 0.0001f) {
        env = v.elapsed / v.attack;
      } else {
        float rem = v.totalDur - v.elapsed;
        if (rem < v.decay && v.decay > 0.0001f) {
          env = std::max(0.0f, rem / v.decay);
        }
      }

      float master = v.isAlarm ? 1.0f : ambientMasterGain_;
      float amp = v.lpfState * v.gainPeak * env * master;
      left += amp * (1.0f - std::max(0.0f, v.pan));
      right += amp * (1.0f - std::max(0.0f, -v.pan));
      v.elapsed += dt;
    }

    // Smooth soft-saturate and mix cleanly with any active SDL_mixer custom file stream
    float lIn = std::tanh((float(samples[f * 2]) / 32768.0f + left) * 0.96f);
    float rIn = std::tanh((float(samples[f * 2 + 1]) / 32768.0f + right) * 0.96f);
    samples[f * 2] = int16_t(lIn * 32767.0f);
    samples[f * 2 + 1] = int16_t(rIn * 32767.0f);
  }
}

} // namespace neon85
