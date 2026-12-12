#pragma once

#include "ui_views.hpp"

namespace neon85 {

struct CityTimeDisplay {
  std::string timeStr;
  std::string period;
  std::string dateLabel;
  std::string offsetText;
  bool isDay = true;
};

void pushClick(AppRuntime& app, float x, float y, float w, float h, std::function<void()> fn);
void pokeAutoControls(AppRuntime& app);
void showHudToast(AppRuntime& app, const std::string& label);
void toggleHiddenHud(AppRuntime& app);
void cycleHudMode(AppRuntime& app);
void switchMode(AppRuntime& app, AppMode nextMode);
void cycleMode(AppRuntime& app, int delta);
void cycleClockStyleDelta(AppRuntime& app, int delta);
void cycleBackdrop(AppRuntime& app);
void cyclePalette(AppRuntime& app);
void persistSettings(AppRuntime& app);

int64_t getStopwatchElapsedMs(const AppRuntime& app);
void stopwatchToggle(AppRuntime& app);
void stopwatchLap(AppRuntime& app);
void stopwatchReset(AppRuntime& app);

void timerApplyPreset(AppRuntime& app, int secs);
void timerAdjust(AppRuntime& app, int deltaSecs);
void timerToggle(AppRuntime& app);
void timerReset(AppRuntime& app);
void stopTimerRinging(AppRuntime& app);

void dismissAlarm(AppRuntime& app);
void snoozeAlarm(AppRuntime& app);
void commitNewAlarm(AppRuntime& app);

CityTimeDisplay computeCityTime(const ClockTimeInfo& baseTime, const std::string& tzName, bool is24Hour);
std::pair<float, float> projectWorldToMap(float lng, float lat);

// Shared frosted pill / gradient action button helpers
void drawGlassButton(NVGcontext* vg, GlEffects& gfx, float x, float y, float w, float h, float r,
                     const PaletteTheme& theme, bool primaryGradient, bool dangerGradient,
                     bool activeState, bool disabledState, bool ecoMode);

void drawTruncatedText(NVGcontext* vg, float x, float y, float maxW, const char* text);

// Sub-view renderers implemented across ui_modes_*.cpp and ui_settings_guide.cpp
void renderCalendarView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot);
void renderStopwatchView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot,
                         float containerAlpha = 1.0f);
void renderTimerView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot);
void renderAlarmsView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot);
void renderWorldClockView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot);
void renderWeatherView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot);
void renderSettingsDrawer(NVGcontext* vg, GlEffects& gfx, AppRuntime& app);
void renderGuideModal(NVGcontext* vg, GlEffects& gfx, AppRuntime& app);

bool handleCalendarX55(AppRuntime& app, X55Button btn);
bool handleStopwatchX55(AppRuntime& app, X55Button btn);
bool handleTimerX55(AppRuntime& app, X55Button btn);
bool handleAlarmsX55(AppRuntime& app, X55Button btn);
bool handleWorldX55(AppRuntime& app, X55Button btn);
bool handleWeatherX55(AppRuntime& app, X55Button btn);
bool handleSettingsX55(AppRuntime& app, X55Button btn);
bool handleGuideX55(AppRuntime& app, X55Button btn);

} // namespace neon85
