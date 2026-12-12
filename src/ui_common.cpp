#include "ui_common.hpp"
#include "icons.hpp"
#include "storage.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>

namespace neon85 {

namespace {

const BackdropStyle kAutoBackdrops[13] = {
    BackdropStyle::Grid,      BackdropStyle::Warp,    BackdropStyle::Wave,
    BackdropStyle::Rain,      BackdropStyle::Aurora,  BackdropStyle::Fluid,
    BackdropStyle::Ribbon,    BackdropStyle::Bubbles, BackdropStyle::Matrix,
    BackdropStyle::Highway,   BackdropStyle::Tunnel,  BackdropStyle::Fireflies,
    BackdropStyle::Prism,
};

struct LngLatPt { float lng; float lat; };

const std::vector<std::vector<LngLatPt>>& getContinentPolygons() {
  static const std::vector<std::vector<LngLatPt>> kPolys = {
      // North America
      {{-168, 65}, {-162, 70}, {-138, 69}, {-122, 72}, {-95, 70}, {-82, 64}, {-66, 60}, {-54, 48}, {-67, 44}, {-76, 35}, {-81, 25}, {-88, 21}, {-97, 26}, {-96, 19}, {-84, 10}, {-78, 8}, {-84, 12}, {-92, 15}, {-105, 20}, {-112, 28}, {-117, 32}, {-124, 41}, {-125, 49}, {-135, 57}, {-152, 60}, {-166, 61}},
      // Greenland
      {{-52, 60}, {-42, 60}, {-20, 70}, {-18, 80}, {-45, 83}, {-68, 77}, {-56, 68}},
      // South America
      {{-78, 9}, {-72, 12}, {-61, 10}, {-50, 2}, {-35, -6}, {-39, -15}, {-41, -22}, {-52, -33}, {-63, -41}, {-68, -54}, {-74, -53}, {-73, -40}, {-71, -28}, {-70, -18}, {-78, -12}, {-81, -5}},
      // Europe
      {{-9, 37}, {-9, 43}, {-2, 43}, {2, 49}, {8, 54}, {6, 60}, {12, 68}, {28, 71}, {42, 67}, {56, 66}, {52, 52}, {40, 46}, {30, 45}, {24, 38}, {18, 40}, {14, 45}, {8, 44}, {3, 42}, {-5, 36}},
      // UK & Ireland
      {{-10, 51}, {-6, 58}, {1, 57}, {2, 51}, {-5, 50}},
      // Africa
      {{-17, 15}, {-13, 28}, {-6, 35}, {10, 37}, {12, 33}, {25, 31}, {33, 31}, {43, 12}, {51, 12}, {49, 3}, {40, -6}, {40, -16}, {34, -26}, {26, -34}, {18, -34}, {14, -22}, {12, -12}, {9, 4}, {2, 6}, {-8, 5}, {-14, 10}},
      // Madagascar
      {{44, -25}, {47, -25}, {50, -14}, {47, -13}},
      // Asia
      {{28, 41}, {42, 43}, {52, 40}, {56, 52}, {60, 68}, {85, 73}, {110, 75}, {140, 72}, {172, 66}, {164, 58}, {145, 54}, {140, 44}, {129, 35}, {122, 38}, {121, 30}, {114, 22}, {108, 16}, {109, 10}, {103, 2}, {99, 12}, {96, 17}, {90, 22}, {80, 8}, {72, 20}, {66, 25}, {57, 26}, {48, 30}, {38, 20}, {43, 13}, {34, 29}},
      // Japan
      {{130, 31}, {136, 34}, {141, 38}, {145, 44}, {140, 43}, {136, 37}, {131, 34}},
      // SE Asia Maritime (Sumatra/Java, Borneo, Sulawesi, Philippines split into Luzon + Visayas/Mindanao, Papua)
      {{95, 5}, {104, -1}, {106, -6}, {114, -8}, {114, -7}, {105, -5}, {98, 2}},
      {{109, 2}, {114, 4}, {118, 6}, {119, 1}, {116, -3}, {111, -3}},
      {{119, 1}, {125, 1}, {123, -5}, {120, -5}},
      {{120, 18}, {122, 18}, {123, 14}, {120, 14}},
      {{123, 12}, {126, 10}, {126, 6}, {122, 6}, {122, 10}},
      {{132, -2}, {141, -3}, {148, -9}, {144, -8}, {138, -6}, {134, -4}},
      // Australia (Cape York, Gulf of Carpentaria, Great Australian Bight, SW/NW coast) + Tasmania
      {{114, -22}, {122, -17}, {130, -12}, {136, -12}, {136, -15}, {140, -17}, {142, -11}, {146, -18}, {153, -26}, {152, -32}, {150, -37}, {144, -38}, {138, -35}, {135, -34}, {129, -32}, {122, -34}, {115, -34}, {114, -27}},
      {{145, -41}, {148, -41}, {148, -43}, {146, -43}},
      // New Zealand
      {{167, -46}, {173, -43}, {178, -37}, {174, -35}, {172, -41}, {166, -45}},
  };
  return kPolys;
}

bool pointInPoly(float lng, float lat, const std::vector<LngLatPt>& poly) {
  bool inside = false;
  size_t n = poly.size();
  for (size_t i = 0, j = n - 1; i < n; j = i++) {
    float xi = poly[i].lng, yi = poly[i].lat;
    float xj = poly[j].lng, yj = poly[j].lat;
    bool intersect = ((yi > lat) != (yj > lat)) &&
                     (lng < ((xj - xi) * (lat - yi)) / (yj - yi + 1e-6f) + xi);
    if (intersect) inside = !inside;
  }
  return inside;
}

void popLastUtf8Char(std::string& s) {
  while (!s.empty()) {
    unsigned char c = static_cast<unsigned char>(s.back());
    s.pop_back();
    if ((c & 0xC0) != 0x80) break;
  }
}

std::mutex& tzMutex() {
  static std::mutex m;
  return m;
}

const char* kWeekdayShort[7] = {"CN", "Th 2", "Th 3", "Th 4", "Th 5", "Th 6", "Th 7"};

} // namespace

std::pair<float, float> projectWorldToMap(float lng, float lat) {
  float x = ((lng + 180.0f) / 360.0f) * 1000.0f;
  float y = ((84.0f - lat) / 142.0f) * 430.0f + 10.0f;
  return {x, y};
}

CityTimeDisplay computeCityTime(const ClockTimeInfo& baseTime, const std::string& tzName, bool is24Hour) {
  CityTimeDisplay out;
  std::lock_guard<std::mutex> lock(tzMutex());

  const char* prevTzEnv = std::getenv("TZ");
  std::string savedTz = prevTzEnv ? prevTzEnv : "";
  bool hadTz = (prevTzEnv != nullptr);

  time_t nowSec = std::time(nullptr);
  struct tm targetTm {};
  setenv("TZ", tzName.c_str(), 1);
  tzset();
  localtime_r(&nowSec, &targetTm);

  if (hadTz) setenv("TZ", savedTz.c_str(), 1);
  else unsetenv("TZ");
  tzset();

  int h24 = targetTm.tm_hour;
  int dispH = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%02d:%02d", dispH, targetTm.tm_min);
  out.timeStr = buf;
  out.period = is24Hour ? "" : (h24 >= 12 ? "PM" : "AM");
  out.isDay = (h24 >= 6 && h24 < 18);

  int wday = std::max(0, std::min(6, targetTm.tm_wday));
  std::snprintf(buf, sizeof(buf), "%s, %02d/%02d", kWeekdayShort[wday], targetTm.tm_mday, targetTm.tm_mon + 1);
  out.dateLabel = buf;

#if defined(__GLIBC__) || defined(__linux__)
  long targetOffset = targetTm.tm_gmtoff;
#else
  long targetOffset = long(baseTime.gmtoffMinutes) * 60L;
#endif
  long localOffset = long(baseTime.gmtoffMinutes) * 60L;
  int diffHours = int(std::lround(double(targetOffset - localOffset) / 3600.0));
  if (diffHours == 0) {
    out.offsetText = "Cùng giờ địa phương";
  } else {
    std::snprintf(buf, sizeof(buf), "%s%d giờ", diffHours > 0 ? "+" : "", diffHours);
    out.offsetText = buf;
  }

  return out;
}

void pushClick(AppRuntime& app, float x, float y, float w, float h, std::function<void()> fn) {
  app.clickRects.push_back({x, y, w, h, std::move(fn)});
}

void drawTruncatedText(NVGcontext* vg, float x, float y, float maxW, const char* text) {
  if (!text || !text[0]) return;
  float w = nvgTextBounds(vg, 0.0f, 0.0f, text, nullptr, nullptr);
  if (w <= maxW || maxW <= 20.0f) {
    nvgText(vg, x, y, text, nullptr);
    return;
  }
  std::string s(text);
  while (s.size() > 3) {
    popLastUtf8Char(s);
    std::string candidate = s + "...";
    if (nvgTextBounds(vg, 0.0f, 0.0f, candidate.c_str(), nullptr, nullptr) <= maxW) {
      nvgText(vg, x, y, candidate.c_str(), nullptr);
      return;
    }
  }
  nvgText(vg, x, y, text, nullptr);
}

void drawGlassButton(NVGcontext* vg, GlEffects& gfx, float x, float y, float w, float h, float r,
                     const PaletteTheme& theme, bool primaryGradient, bool dangerGradient,
                     bool activeState, bool disabledState, bool ecoMode) {
  if (dangerGradient) {
    ColorRGBA bg = {225.0f / 255.0f, 29.0f / 255.0f, 72.0f / 255.0f, 0.54f};
    ColorRGBA border = {251.0f / 255.0f, 113.0f / 255.0f, 133.0f / 255.0f, 0.72f};
    gfx.drawFrostedPanel(vg, x, y, w, h, r, bg, border, 1.0f, 0.16f,
                         ecoMode ? ColorRGBA{0, 0, 0, 0} : ColorRGBA{0.96f, 0.25f, 0.37f, 0.35f},
                         ecoMode ? 0.0f : 16.0f);
  } else if (primaryGradient) {
    gfx.drawGradientButton(vg, x, y, w, h, r,
                           theme.primary.withAlpha(0.36f), theme.secondary.withAlpha(0.30f),
                           theme.primary.withAlpha(0.72f), 1.0f,
                           ecoMode ? ColorRGBA{0, 0, 0, 0} : theme.primary.withAlpha(0.28f),
                           ecoMode ? 0.0f : 18.0f);
  } else if (activeState) {
    gfx.drawFrostedPanel(vg, x, y, w, h, r,
                         theme.primary.withAlpha(0.20f), theme.primary.withAlpha(0.68f),
                         1.0f, 0.12f,
                         ecoMode ? ColorRGBA{0, 0, 0, 0} : theme.primary.withAlpha(0.20f),
                         ecoMode ? 0.0f : 14.0f);
  } else {
    float alphaMul = disabledState ? 0.65f : 1.0f;
    gfx.drawFrostedPanel(vg, x, y, w, h, r,
                         {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f * alphaMul},
                         {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, disabledState ? 0.12f : 0.22f},
                         1.0f, disabledState ? 0.03f : 0.08f);
  }
}

void persistSettings(AppRuntime& app) {
  saveSettings(app.appDir, app.settings);
}

void pokeAutoControls(AppRuntime& app) {
  app.lastActivityMs = app.steadyMs;
  if (app.settings.hudMode != HudVisibilityMode::Auto) {
    app.autoControlsVisible = true;
    return;
  }
  app.autoControlsVisible = true;
}

void showHudToast(AppRuntime& app, const std::string& label) {
  app.hudToastText = label;
  app.hudToastAtMs = app.steadyMs;
}

void toggleHiddenHud(AppRuntime& app) {
  if (app.settings.hudMode == HudVisibilityMode::Hidden) {
    app.settings.hudMode = app.lastNonHiddenHudMode;
  } else {
    app.lastNonHiddenHudMode = app.settings.hudMode;
    app.settings.hudMode = HudVisibilityMode::Hidden;
  }
  persistSettings(app);
}

void cycleHudMode(AppRuntime& app) {
  if (app.settings.hudMode == HudVisibilityMode::Always) {
    app.settings.hudMode = HudVisibilityMode::Auto;
    app.lastNonHiddenHudMode = HudVisibilityMode::Auto;
    showHudToast(app, "Thanh điều khiển: Tự động ẩn");
  } else if (app.settings.hudMode == HudVisibilityMode::Auto) {
    app.lastNonHiddenHudMode = HudVisibilityMode::Auto;
    app.settings.hudMode = HudVisibilityMode::Hidden;
    showHudToast(app, "Thanh điều khiển: Luôn ẩn · Nhấn B để hiện");
  } else {
    app.settings.hudMode = HudVisibilityMode::Always;
    app.lastNonHiddenHudMode = HudVisibilityMode::Always;
    showHudToast(app, "Thanh điều khiển: Luôn hiện");
  }
  pokeAutoControls(app);
  persistSettings(app);
}

void switchMode(AppRuntime& app, AppMode nextMode) {
  if (nextMode == app.mode && !app.weatherOpen) return;
  if (app.settings.buttonSound) app.audio.playUiTick();
  if (app.weatherOpen && nextMode == app.mode) {
    app.weatherAnimDir = false;
    app.weatherChangedMs = app.steadyMs;
    app.weatherOpen = false;
    return;
  }
  app.modeSlideDir = (int(nextMode) >= int(app.mode)) ? 1 : -1;
  app.prevMode = app.mode;
  app.mode = nextMode;
  app.modeChangedMs = app.steadyMs;
  if (app.weatherOpen) {
    app.weatherAnimDir = false;
    app.weatherChangedMs = app.steadyMs;
    app.weatherOpen = false;
  }
}

void cycleMode(AppRuntime& app, int delta) {
  int count = int(AppMode::Count);
  int nextIdx = (int(app.mode) + delta + count) % count;
  app.modeSlideDir = (delta >= 0) ? 1 : -1;
  if (app.settings.buttonSound) app.audio.playUiTick();
  if (app.weatherOpen) {
    app.weatherAnimDir = false;
    app.weatherChangedMs = app.steadyMs;
    app.weatherOpen = false;
  }
  app.prevMode = app.mode;
  app.mode = static_cast<AppMode>(nextIdx);
  app.modeChangedMs = app.steadyMs;
}

void cycleClockStyleDelta(AppRuntime& app, int delta) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  pokeAutoControls(app);
  int count = int(ClockStyle::Count);
  int next = (int(app.settings.clockStyle) + delta + count) % count;
  app.settings.clockStyle = static_cast<ClockStyle>(next);
  persistSettings(app);
}

void cycleBackdrop(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  pokeAutoControls(app);
  int count = int(BackdropStyle::Count);
  int next = (int(app.settings.backdropStyle) + 1) % count;
  app.settings.autoBackdrop = false;
  app.settings.backdropStyle = static_cast<BackdropStyle>(next);
  app.backdropTransitionSec = 0.26f;
  app.audio.syncAmbientMusic(app.settings.buttonSound, app.settings.backdropStyle);
  persistSettings(app);
}

void cyclePalette(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  pokeAutoControls(app);
  int count = int(NeonPalette::Count);
  int next = (int(app.settings.palette) + 1) % count;
  app.settings.autoPalette = false;
  app.settings.palette = static_cast<NeonPalette>(next);
  app.paletteTransitionSec = 0.24f;
  persistSettings(app);
}

int64_t getStopwatchElapsedMs(const AppRuntime& app) {
  if (app.swRunning) {
    return app.swAccumMs + std::max<int64_t>(0, app.steadyMs - app.swStartedMs);
  }
  return app.swAccumMs;
}

void stopwatchToggle(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  if (app.swRunning) {
    app.swAccumMs += std::max<int64_t>(0, app.steadyMs - app.swStartedMs);
    app.swRunning = false;
  } else {
    app.swStartedMs = app.steadyMs;
    app.swRunning = true;
  }
}

void stopwatchLap(AppRuntime& app) {
  int64_t cur = getStopwatchElapsedMs(app);
  if (!app.swRunning && cur == 0) return;
  if (app.settings.buttonSound) app.audio.playUiTick();
  int64_t prevTotal = app.swLaps.empty() ? 0 : app.swLaps.front().totalMs;
  int64_t split = std::max<int64_t>(0, cur - prevTotal);
  StopwatchLapRecord rec;
  rec.id = int(app.swLaps.size()) + 1;
  rec.lapMs = split;
  rec.totalMs = cur;
  app.swLaps.insert(app.swLaps.begin(), rec);
}

void stopwatchReset(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  app.swRunning = false;
  app.swAccumMs = 0;
  app.swStartedMs = 0;
  app.swLaps.clear();
  app.swLapsScrollY = 0.0f;
}

void stopTimerRinging(AppRuntime& app) {
  app.audio.stopAlarm();
  app.timerFinished = false;
}

void timerApplyPreset(AppRuntime& app, int secs) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  stopTimerRinging(app);
  app.timerRunning = false;
  app.timerTotalSec = secs;
  app.timerRemSec = secs;
}

void timerAdjust(AppRuntime& app, int deltaSecs) {
  if (app.timerRunning) return;
  if (app.settings.buttonSound) app.audio.playUiTick();
  stopTimerRinging(app);
  int next = std::max(10, std::min(35999, app.timerTotalSec + deltaSecs));
  app.timerTotalSec = next;
  app.timerRemSec = next;
}

void timerToggle(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  if (app.timerFinished) {
    stopTimerRinging(app);
    app.timerRemSec = app.timerTotalSec;
    return;
  }
  if (app.timerRemSec == 0) app.timerRemSec = app.timerTotalSec;
  app.timerRunning = !app.timerRunning;
  if (app.timerRunning) app.timerLastTickMs = app.steadyMs;
}

void timerReset(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  stopTimerRinging(app);
  app.timerRunning = false;
  app.timerRemSec = app.timerTotalSec;
}

void dismissAlarm(AppRuntime& app) {
  app.audio.stopAlarm();
  app.alarmRinging = false;
}

void snoozeAlarm(AppRuntime& app) {
  if (!app.alarmRinging) return;
  app.audio.stopAlarm();
  time_t targetSec = std::time(nullptr) + 5 * 60;
  struct tm tTm {};
  localtime_r(&targetSec, &tTm);
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%02d:%02d", tTm.tm_hour, tTm.tm_min);
  AlarmItem sn;
  sn.id = "snooze-" + std::to_string(app.steadyMs);
  sn.time = buf;
  sn.label = app.ringingAlarm.label + " (Báo lại)";
  sn.enabled = true;
  sn.sound = app.ringingAlarm.sound;
  app.alarms.push_back(std::move(sn));
  saveAlarms(app.appDir, app.alarms);
  app.alarmRinging = false;
}

void commitNewAlarm(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  char tbuf[8];
  std::snprintf(tbuf, sizeof(tbuf), "%02d:%02d", app.alarmHourInput, app.alarmMinInput);
  AlarmItem item;
  item.id = "alarm-" + std::to_string(std::time(nullptr)) + "-" + std::to_string(app.alarms.size());
  item.time = tbuf;
  item.label = app.alarmLabelInput.empty() ? "Báo thức" : app.alarmLabelInput;
  item.enabled = true;
  for (int d = 0; d < 7; ++d) {
    if (app.alarmDaysInput[d]) item.days.push_back(d);
  }
  item.sound = app.alarmSoundInput;
  app.alarms.push_back(std::move(item));
  saveAlarms(app.appDir, app.alarms);
  app.alarmModalOpen = false;
}

void initAppRuntime(AppRuntime& app, const std::string& appDir) {
  app.appDir = appDir;
  ensureAppDirectories(appDir);

  app.settings = loadSettings(appDir);
  app.alarms = loadAlarms(appDir);
  app.worldCities = loadWorldCities(appDir);
  app.weatherLoc = loadWeatherLocation(appDir);
  app.battery = readBatteryStatus();

  if (app.settings.hudMode != HudVisibilityMode::Hidden) {
    app.lastNonHiddenHudMode = app.settings.hudMode;
  }

  app.smoothTheme.reset(app.settings.palette);
  app.backdrop.init();
  app.audio.init(appDir);
  app.audio.syncAmbientMusic(app.settings.buttonSound, app.settings.backdropStyle);

  // Sync calendar & live time
  auto nowSys = std::chrono::system_clock::now();
  time_t tt = std::chrono::system_clock::to_time_t(nowSys);
  struct tm ltm {};
  localtime_r(&tt, &ltm);
  app.calSelYear = ltm.tm_year + 1900;
  app.calSelMonth = ltm.tm_mon + 1;
  app.calSelDay = ltm.tm_mday;
  app.calViewYear = app.calSelYear;
  app.calViewMonth = app.calSelMonth;

  // Build world continent dot matrix
  const auto& polys = getContinentPolygons();
  app.worldMapDots.reserve(2600);
  for (float lat = 80.0f; lat >= -56.0f; lat -= 2.4f) {
    for (float lng = -176.0f; lng <= 178.0f; lng += 2.5f) {
      for (const auto& poly : polys) {
        if (pointInPoly(lng, lat, poly)) {
          auto p = projectWorldToMap(lng, lat);
          app.worldMapDots.push_back({p.first, p.second});
          break;
        }
      }
    }
  }

  app.weather.requestWeather(app.weatherLoc);
}

void updateAppRuntime(AppRuntime& app, float dtSec, int64_t steadyMs) {
  app.steadyMs = steadyMs;

  // Update system wall clock
  auto nowSys = std::chrono::system_clock::now();
  auto epochMs = std::chrono::duration_cast<std::chrono::milliseconds>(nowSys.time_since_epoch()).count();
  time_t tt = epochMs / 1000;
  localtime_r(&tt, &app.clockTime.localTm);
  app.clockTime.millis = int(epochMs % 1000);
#if defined(__GLIBC__) || defined(__linux__)
  app.clockTime.gmtoffMinutes = int(app.clockTime.localTm.tm_gmtoff / 60);
#endif
  app.clockTime.steadyMs = steadyMs;

  // Auto-cycle Backdrop every 30s
  if (app.settings.autoBackdrop) {
    if (steadyMs - app.lastAutoBackdropMs >= 30000) {
      app.lastAutoBackdropMs = steadyMs;
      int curIdx = 0;
      for (int i = 0; i < 13; ++i) {
        if (kAutoBackdrops[i] == app.settings.backdropStyle) {
          curIdx = i;
          break;
        }
      }
      app.settings.backdropStyle = kAutoBackdrops[(curIdx + 1) % 13];
      app.backdropTransitionSec = 0.95f;
      app.audio.syncAmbientMusic(app.settings.buttonSound, app.settings.backdropStyle);
    }
  } else {
    app.lastAutoBackdropMs = steadyMs;
  }

  // Auto-cycle Palette every 10s
  if (app.settings.autoPalette) {
    if (steadyMs - app.lastAutoPaletteMs >= 10000) {
      app.lastAutoPaletteMs = steadyMs;
      app.paletteTransitionSec = 1.0f;
      int next = (int(app.settings.palette) + 1) % int(NeonPalette::Count);
      app.settings.palette = static_cast<NeonPalette>(next);
    }
  } else {
    app.lastAutoPaletteMs = steadyMs;
  }

  app.lastDtSec = dtSec;
  app.smoothTheme.update(app.settings.palette, app.paletteTransitionSec, dtSec);
  app.audio.update(dtSec);

  // Live FPS smoothing + 1Hz system stats sampling (CPU / RAM / Temp)
  float instFps = 1.0f / std::max(0.001f, dtSec);
  app.sysStats.fps += (instFps - app.sysStats.fps) * std::min(1.0f, dtSec * 6.0f);
  if (app.settings.showSysStats && (steadyMs - app.lastSysStatsPollMs >= 1000)) {
    app.lastSysStatsPollMs = steadyMs;
    float curFps = app.sysStats.fps;
    app.sysStats = sampleSystemStats();
    app.sysStats.fps = curFps;
  }

  // Smooth Stopwatch laps shrink/reveal transition (350ms)
  float swTarget = app.swLaps.empty() ? 0.0f : 1.0f;
  if (app.swLapsAnim < swTarget) app.swLapsAnim = std::min(swTarget, app.swLapsAnim + dtSec / 0.35f);
  else if (app.swLapsAnim > swTarget) app.swLapsAnim = std::max(swTarget, app.swLapsAnim - dtSec / 0.35f);

  // Smooth World Map slide transition (280ms)
  float mapTarget = app.worldMapOpen ? 1.0f : 0.0f;
  if (app.worldMapAnim < mapTarget) app.worldMapAnim = std::min(mapTarget, app.worldMapAnim + dtSec / 0.28f);
  else if (app.worldMapAnim > mapTarget) app.worldMapAnim = std::max(mapTarget, app.worldMapAnim - dtSec / 0.28f);

  // Smooth exponential scroll interpolation for Guide & Alarms
  float scrollLerp = 1.0f - std::exp(-dtSec * 16.0f);
  app.guideTargetScrollY = std::max(0.0f, std::min(app.guideMaxScrollY, app.guideTargetScrollY));
  app.guideScrollY += (app.guideTargetScrollY - app.guideScrollY) * scrollLerp;
  app.alarmsTargetScrollY = std::max(0.0f, std::min(app.alarmsMaxScrollY, app.alarmsTargetScrollY));
  app.alarmsScrollY += (app.alarmsTargetScrollY - app.alarmsScrollY) * scrollLerp;

  // Settings drawer slide interpolation
  float targetSlide = app.settingsOpen ? 1.0f : 0.0f;
  app.settingsSlide += (targetSlide - app.settingsSlide) * std::min(1.0f, dtSec * 14.0f);

  // HUD visibility timers & fade
  if (app.settings.hudMode == HudVisibilityMode::Auto && !app.settingsOpen && !app.guideOpen) {
    if (app.autoControlsVisible && (steadyMs - app.lastActivityMs >= 3500)) {
      app.autoControlsVisible = false;
    }
  } else if (app.settings.hudMode != HudVisibilityMode::Auto) {
    app.autoControlsVisible = true;
  }

  bool hideAllHud = (app.settings.hudMode == HudVisibilityMode::Hidden);
  bool showSec = !hideAllHud && (app.settings.hudMode == HudVisibilityMode::Always || app.autoControlsVisible);
  app.hudAllAlpha += ((hideAllHud ? 0.0f : 1.0f) - app.hudAllAlpha) * std::min(1.0f, dtSec * 12.0f);
  app.hudSecondaryAlpha += ((showSec ? 1.0f : 0.0f) - app.hudSecondaryAlpha) * std::min(1.0f, dtSec * 12.0f);

  // Countdown timer tick
  if (app.timerRunning) {
    while (steadyMs - app.timerLastTickMs >= 1000 && app.timerRunning) {
      app.timerLastTickMs += 1000;
      if (app.timerRemSec <= 1) {
        app.timerRemSec = 0;
        app.timerRunning = false;
        app.timerFinished = true;
        app.audio.startLoopingAlarm(app.timerSoundId);
      } else {
        app.timerRemSec -= 1;
      }
    }
  }

  // Alarm trigger check
  char minKey[64], hhmm[16];
  std::snprintf(hhmm, sizeof(hhmm), "%02d:%02d", app.clockTime.localTm.tm_hour, app.clockTime.localTm.tm_min);
  std::snprintf(minKey, sizeof(minKey), "%04d-%02d-%02d-%s",
                app.clockTime.localTm.tm_year + 1900, app.clockTime.localTm.tm_mon + 1,
                app.clockTime.localTm.tm_mday, hhmm);
  if (app.lastTriggeredAlarmMinute != minKey) {
    int wday = app.clockTime.localTm.tm_wday;
    for (auto& a : app.alarms) {
      if (!a.enabled || a.time != hhmm) continue;
      bool dayMatch = a.days.empty() || std::find(a.days.begin(), a.days.end(), wday) != a.days.end();
      if (dayMatch) {
        app.lastTriggeredAlarmMinute = minKey;
        app.alarmRinging = true;
        app.ringingAlarm = a;
        app.audio.startLoopingAlarm(a.sound);
        if (a.days.empty()) {
          a.enabled = false;
          saveAlarms(app.appDir, app.alarms);
        }
        break;
      }
    }
  }

  // Poll battery every 15s and weather every 15 minutes
  if (steadyMs - app.lastBatteryPollMs >= 15000) {
    app.lastBatteryPollMs = steadyMs;
    app.battery = readBatteryStatus();
  }
  if (steadyMs - app.lastWeatherPollMs >= 15 * 60 * 1000) {
    app.lastWeatherPollMs = steadyMs;
    app.weather.requestWeather(app.weatherLoc);
  }
}

void handlePointerClick(AppRuntime& app, float x, float y) {
  pokeAutoControls(app);
  // Check topmost hit-boxes first
  for (int i = int(app.clickRects.size()) - 1; i >= 0; --i) {
    const auto& r = app.clickRects[i];
    if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) {
      if (r.onClick) r.onClick();
      return;
    }
  }
}

void handlePointerMove(AppRuntime& app, float x, float y) {
  if (app.settings.hudMode == HudVisibilityMode::Auto) {
    if (y < 76.0f || y > float(SCREEN_H) - 124.0f) {
      pokeAutoControls(app);
    }
  }
}

void handleMouseWheel(AppRuntime& app, float deltaY) {
  float step = -deltaY * 36.0f;
  if (app.guideOpen) {
    app.guideTargetScrollY = std::max(0.0f, std::min(app.guideMaxScrollY, app.guideTargetScrollY + step));
    return;
  }
  if (app.settingsOpen) {
    app.settingsScrollY = std::max(0.0f, std::min(app.settingsMaxScrollY, app.settingsScrollY + step));
    return;
  }
  if (app.weatherOpen && app.weatherLocOpen) {
    app.weatherLocScrollY = std::max(0.0f, std::min(300.0f, app.weatherLocScrollY + step));
    return;
  }
  if (app.mode == AppMode::Stopwatch) {
    app.swLapsScrollY = std::max(0.0f, app.swLapsScrollY + step);
  } else if (app.mode == AppMode::Alarms) {
    if (app.alarmModalOpen) {
      app.alarmSoundScrollY = std::max(0.0f, std::min(160.0f, app.alarmSoundScrollY + step));
    } else {
      app.alarmsTargetScrollY = std::max(0.0f, std::min(app.alarmsMaxScrollY, app.alarmsTargetScrollY + step));
    }
  } else if (app.mode == AppMode::World) {
    if (app.worldSearchOpen) {
      app.worldSearchScrollY = std::max(0.0f, app.worldSearchScrollY + step);
    } else if (!app.worldMapOpen) {
      app.worldListScrollY = std::max(0.0f, app.worldListScrollY + step);
    }
  }
}

bool isTextInputActive(const AppRuntime& app) {
  if (app.weatherOpen && app.weatherLocOpen) return true;
  if (app.mode == AppMode::World && app.worldSearchOpen) return true;
  if (app.mode == AppMode::Alarms && app.alarmModalOpen && app.alarmModalRow == 2) return true;
  return false;
}

void handleTextInputChar(AppRuntime& app, const char* utf8) {
  if (!utf8 || !utf8[0]) return;
  if (app.weatherOpen && app.weatherLocOpen) {
    if (app.weatherSearchQuery.size() < 48) app.weatherSearchQuery += utf8;
  } else if (app.mode == AppMode::World && app.worldSearchOpen) {
    if (app.worldSearchQuery.size() < 48) {
      app.worldSearchQuery += utf8;
      app.worldSearchFocusIdx = 0;
    }
  } else if (app.mode == AppMode::Alarms && app.alarmModalOpen && app.alarmModalRow == 2) {
    if (app.alarmLabelInput.size() < 36) app.alarmLabelInput += utf8;
  }
}

void handleTextBackspace(AppRuntime& app) {
  if (app.weatherOpen && app.weatherLocOpen) {
    popLastUtf8Char(app.weatherSearchQuery);
  } else if (app.mode == AppMode::World && app.worldSearchOpen) {
    popLastUtf8Char(app.worldSearchQuery);
    app.worldSearchFocusIdx = 0;
  } else if (app.mode == AppMode::Alarms && app.alarmModalOpen && app.alarmModalRow == 2) {
    popLastUtf8Char(app.alarmLabelInput);
  }
}

void handleTextSubmit(AppRuntime& app) {
  if (app.weatherOpen && app.weatherLocOpen && !app.weatherSearchQuery.empty()) {
    app.weather.requestCitySearch(app.weatherSearchQuery);
    app.weatherLocFocusIdx = 0;
  }
}

} // namespace neon85
