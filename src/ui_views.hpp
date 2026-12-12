#pragma once

#include "audio_engine.hpp"
#include "backdrop_renderer.hpp"
#include "clock_faces.hpp"
#include "gl_effects.hpp"
#include "lunar_calendar.hpp"
#include "types.hpp"
#include "weather_client.hpp"

#include <functional>
#include <string>
#include <vector>

namespace neon85 {

enum class CalViewMode { Month = 0, Year, Decade };

struct ClickRect {
  float x = 0.0f;
  float y = 0.0f;
  float w = 0.0f;
  float h = 0.0f;
  std::function<void()> onClick;
};

struct AppRuntime {
  std::string appDir;

  // Persistent state
  ClockSettings settings{};
  std::vector<AlarmItem> alarms;
  std::vector<WorldCity> worldCities;
  WeatherLocation weatherLoc{};

  // Subsystems
  SmoothTheme smoothTheme;
  BackdropRenderer backdrop;
  ClockFacesRenderer clockFaces;
  AudioEngine audio;
  WeatherClient weather;
  BatteryStatusInfo battery{};
  SysStatsInfo sysStats{};
  int64_t lastSysStatsPollMs = -1000000;

  // Current live time
  ClockTimeInfo clockTime{};
  int64_t steadyMs = 0;

  // Navigation & overlays
  AppMode mode = AppMode::Clock;
  AppMode prevMode = AppMode::Clock;
  int64_t modeChangedMs = -10000;
  int modeSlideDir = 1;

  bool weatherOpen = false;
  int64_t weatherChangedMs = -10000;
  bool weatherAnimDir = true;

  bool settingsOpen = false;
  float settingsSlide = 0.0f; // 0..1

  bool guideOpen = false;
  int guideTab = 0; // 0=guide, 1=about
  float guideScrollY = 0.0f;
  float guideTargetScrollY = 0.0f;
  float guideMaxScrollY = 0.0f;
  int64_t guideTabChangedMs = -10000;
  int guideTabDir = 1;

  bool exitConfirmOpen = false;
  bool quitRequested = false;

  // Auto timers
  int64_t lastAutoBackdropMs = 0;
  int64_t lastAutoPaletteMs = 0;
  float paletteTransitionSec = 0.25f;
  float backdropTransitionSec = 0.95f;
  float lastDtSec = 0.016f;
  int64_t lastWeatherPollMs = -1000000;
  int64_t lastBatteryPollMs = -1000000;

  // HUD visibility
  HudVisibilityMode lastNonHiddenHudMode = HudVisibilityMode::Auto;
  bool autoControlsVisible = true;
  int64_t lastActivityMs = 0;
  float hudSecondaryAlpha = 1.0f;
  float hudAllAlpha = 1.0f;
  std::string hudToastText;
  int64_t hudToastAtMs = -10000;

  // Stopwatch state
  bool swRunning = false;
  int64_t swAccumMs = 0;
  int64_t swStartedMs = 0;
  std::vector<StopwatchLapRecord> swLaps;
  float swLapsScrollY = 0.0f;
  float swLapsAnim = 0.0f; // 0..1 smooth shrink/reveal transition

  // Timer state
  int timerTotalSec = 300;
  int timerRemSec = 300;
  bool timerRunning = false;
  bool timerFinished = false;
  int64_t timerLastTickMs = 0;
  AlarmSoundId timerSoundId = AlarmSoundId::Outrun;
  bool timerSoundPickerOpen = false;

  // Alarms view state
  std::string lastTriggeredAlarmMinute;
  bool alarmRinging = false;
  AlarmItem ringingAlarm{};
  int focusedAlarmIdx = 0;
  int focusedAlarmAction = 1; // 0=preview, 1=toggle, 2=delete
  float alarmsScrollY = 0.0f;
  float alarmsTargetScrollY = 0.0f;
  float alarmsMaxScrollY = 0.0f;

  // Create Alarm modal
  bool alarmModalOpen = false;
  int alarmModalRow = 0; // 0=hr, 1=min, 2=label, 3=days, 4=sound, 5=save/cancel
  int alarmHourInput = 7;
  int alarmMinInput = 0;
  std::string alarmLabelInput = "Thức dậy";
  bool alarmDaysInput[7] = {false, true, true, true, true, true, false};
  AlarmSoundId alarmSoundInput = AlarmSoundId::Outrun;
  int alarmFocusedDay = 1;
  int alarmModalBtn = 0; // 0=save, 1=cancel
  float alarmSoundScrollY = 0.0f;

  // Calendar state
  int calSelYear = 2026;
  int calSelMonth = 1; // 1..12
  int calSelDay = 1;
  int calViewYear = 2026;
  int calViewMonth = 1; // 1..12
  CalViewMode calViewMode = CalViewMode::Month;
  bool calArrowFocus = false;

  // WorldClock state
  bool worldMapOpen = false;
  float worldMapAnim = 0.0f; // 0=list, 1=map smooth slide transition
  int focusedWorldCityIdx = 0;
  float worldListScrollY = 0.0f;
  int selectedMapCityIdx = 0;
  bool worldSearchOpen = false;
  std::string worldSearchQuery;
  int worldSearchFocusIdx = 0;
  float worldSearchScrollY = 0.0f;

  // Weather sub-modal
  bool weatherLocOpen = false;
  std::string weatherSearchQuery;
  int weatherLocFocusIdx = 0;
  float weatherLocScrollY = 0.0f;

  // Settings Drawer state
  int settingsFocusIdx = 0;
  bool settingsDpadActive = false;
  float settingsScrollY = 0.0f;
  float settingsMaxScrollY = 0.0f;

  // Precomputed world dot-matrix coordinates in SVG map viewBox (0..1000, 10..440)
  struct MapPt { float x; float y; };
  std::vector<MapPt> worldMapDots;

  // Interactive mouse hit-boxes collected per frame (topmost checked last->first)
  std::vector<ClickRect> clickRects;
};

void initAppRuntime(AppRuntime& app, const std::string& appDir);
void updateAppRuntime(AppRuntime& app, float dtSec, int64_t steadyMs);
void renderAppUi(NVGcontext* vg, GlEffects& gfx, AppRuntime& app);

void handleX55Button(AppRuntime& app, X55Button btn);
void handlePointerClick(AppRuntime& app, float x, float y);
void handlePointerMove(AppRuntime& app, float x, float y);
void handleMouseWheel(AppRuntime& app, float deltaY);
bool isTextInputActive(const AppRuntime& app);
void handleTextInputChar(AppRuntime& app, const char* utf8);
void handleTextBackspace(AppRuntime& app);
void handleTextSubmit(AppRuntime& app);

} // namespace neon85
