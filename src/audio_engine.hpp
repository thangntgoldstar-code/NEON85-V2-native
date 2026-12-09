#pragma once

#include "types.hpp"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

struct _Mix_Music;
struct Mix_Chunk;

namespace neon85 {

class AudioEngine {
 public:
  bool init(const std::string& appDir);
  void shutdown();

  void syncAmbientMusic(bool enabled, BackdropStyle style);
  void update(float dtSec);

  void playUiTick();
  void playSinglePhrase(AlarmSoundId soundId);
  void startLoopingAlarm(AlarmSoundId soundId);
  void stopAlarm();

 private:
  enum class WaveType { Sine, Triangle, Sawtooth, Square };

  struct SynthVoice {
    bool active = false;
    WaveType wave = WaveType::Sine;
    float freq = 440.0f;
    float targetFreq = 440.0f;
    float fmModFreq = 0.0f;
    float fmDepthHz = 0.0f;
    float fmEndDepthHz = 0.0f;
    float phase = 0.0f;
    float fmPhase = 0.0f;
    float lpfCutoff = 1600.0f;
    float lpfEndCutoff = 800.0f;
    float lpfState = 0.0f;
    float gainPeak = 0.1f;
    float pan = 0.0f;
    float elapsed = 0.0f;
    float delay = 0.0f;
    float attack = 0.05f;
    float decay = 0.2f;
    float totalDur = 1.0f;
    bool isAlarm = false;
  };

  static void postMixCallback(void* udata, uint8_t* stream, int len);
  void mixIntoStream(int16_t* samples, int numFrames);

  std::string probeCustomAudio(const std::string& folder, const std::string& id);
  void startCustomAmbient(const std::string& path, BackdropStyle style);
  void stopCustomAmbient(int fadeMs);
  void scheduleSynthChordBar(BackdropStyle style, int step);
  void scheduleAlarmSynthLocked(AlarmSoundId soundId);
  void spawnVoiceLocked(const SynthVoice& v);

  std::string appDir_;
  bool audioReady_ = false;
  std::mutex mtx_;

  bool ambientEnabled_ = true;
  BackdropStyle currentBackdrop_ = BackdropStyle::Grid;
  bool customAmbientPlaying_ = false;
  _Mix_Music* currentMusic_ = nullptr;
  Mix_Chunk* currentAlarmChunk_ = nullptr;
  int alarmChannel_ = -1;

  std::unordered_map<std::string, std::string> probeCache_;

  // Synth ambient scheduler
  bool synthAmbientActive_ = false;
  float ambientMasterGain_ = 0.0f;
  float ambientTargetGain_ = 0.0f;
  float barTimer_ = 0.0f;
  float barPeriod_ = 4.0f;
  int ambientStep_ = 0;

  // Filtered rain noise state
  float rainB0_ = 0.0f, rainB1_ = 0.0f, rainB2_ = 0.0f;
  float rainBpL_ = 0.0f, rainBpB_ = 0.0f;
  uint32_t rngState_ = 0x13579BDFu;

  // Alarm loop scheduler
  bool alarmLooping_ = false;
  AlarmSoundId activeAlarmSound_ = AlarmSoundId::Outrun;
  float alarmLoopTimer_ = 0.0f;
  float alarmLoopPeriod_ = 1.2f;

  static constexpr int kMaxVoices = 40;
  SynthVoice voices_[kMaxVoices]{};
};

} // namespace neon85
