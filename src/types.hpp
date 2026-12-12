#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "nanovg.h"

namespace neon85 {

constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 720;

enum class AppMode : int {
  Clock = 0,
  Calendar,
  Stopwatch,
  Timer,
  Alarms,
  World,
  Count
};

enum class ClockStyle : int {
  Digital = 0,
  Segment,
  Flip,
  Analog,
  Matrix,
  Radar,
  GlassDual,
  GlassCrystal,
  FallingBars,
  Minimal,
  Count
};

enum class BackdropStyle : int {
  Grid = 0,
  Warp,
  Wave,
  Rain,
  Aurora,
  Fluid,
  Ribbon,
  Bubbles,
  Matrix,
  Highway,
  Tunnel,
  Fireflies,
  Prism,
  Void,
  Count
};

enum class NeonPalette : int {
  Outrun = 0,
  Cyberblue,
  Sunset,
  Emerald,
  Ultraviolet,
  Crimson,
  Amber,
  Ice,
  Sakura,
  Cobalt,
  Gold,
  Mint,
  Prism,
  Spectrum,
  Coralwave,
  Tropical,
  AuroraBright,
  Rubyviolet,
  Count
};

enum class AlarmSoundId : int {
  Outrun = 0,
  Laser,
  Midnight,
  Crystal,
  Quartz,
  Count
};

enum class HudVisibilityMode : int {
  Always = 0,
  Auto,
  Hidden
};

enum class X55Button : int {
  UP = 0,
  DOWN,
  LEFT,
  RIGHT,
  A,
  B,
  X,
  Y,
  L1,
  L2,
  R1,
  R2,
  SELECT,
  START,
  Count
};

struct ColorRGBA {
  float r = 0.0f;
  float g = 0.0f;
  float b = 0.0f;
  float a = 1.0f;

  NVGcolor toNvg(float alphaMul = 1.0f) const {
    return nvgRGBAf(r, g, b, a * alphaMul);
  }
  ColorRGBA withAlpha(float newA) const {
    return {r, g, b, newA};
  }
};

struct PaletteTheme {
  NeonPalette id;
  std::string key;
  std::string name;
  ColorRGBA primary;
  ColorRGBA secondary;
  ColorRGBA accent;
  ColorRGBA gridColor;
  ColorRGBA skyTop;
  ColorRGBA skyMid;
  ColorRGBA skyHorizon;
};

struct ClockStyleOption {
  ClockStyle id;
  std::string key;
  std::string label;
  std::string shortLabel;
};

struct BackdropStyleOption {
  BackdropStyle id;
  std::string key;
  std::string label;
  std::string desc;
};

struct AlarmSoundOption {
  AlarmSoundId id;
  std::string key;
  std::string name;
  std::string description;
};

struct AlarmItem {
  std::string id;
  std::string time; // HH:MM
  std::string label;
  bool enabled = false;
  std::vector<int> days; // 0 = CN, 1..6 = T2..T7
  AlarmSoundId sound = AlarmSoundId::Outrun;
};

struct WorldCity {
  std::string id;
  std::string name;
  std::string country;
  std::string timezone;
};

struct CatalogCity {
  std::string id;
  std::string name;
  std::string country;
  std::string timezone;
  float lat = 0.0f;
  float lng = 0.0f;
};

struct WeatherLocation {
  std::string name;
  std::string country;
  double latitude = 10.8231;
  double longitude = 106.6297;
};

struct WeatherForecastDay {
  std::string date; // YYYY-MM-DD
  int weatherCode = 0;
  int tempMax = 0;
  int tempMin = 0;
};

struct WeatherData {
  std::string locationName;
  int temperature = 0;
  int apparentTemperature = 0;
  int humidity = 0;
  int windSpeed = 0;
  int weatherCode = 0;
  bool isDay = true;
  int64_t updatedAtMs = 0;
  std::vector<WeatherForecastDay> daily;
};

struct BatteryStatusInfo {
  int level = 86;
  bool charging = false;
  bool supported = false;
};

struct SysStatsInfo {
  float cpuPct = 0.0f;
  float ramPct = 0.0f;
  int ramUsedMb = 0;
  int ramTotalMb = 0;
  float tempC = 0.0f;
  bool hasTemp = false;
  float fps = 60.0f;
};

struct StopwatchLapRecord {
  int id = 0;
  int64_t lapMs = 0;
  int64_t totalMs = 0;
};

struct ClockSettings {
  ClockStyle clockStyle = ClockStyle::Digital;
  BackdropStyle backdropStyle = BackdropStyle::Grid;
  bool autoBackdrop = false;
  bool is24Hour = true;
  bool showSeconds = true;
  bool ecoMode = false;
  NeonPalette palette = NeonPalette::Outrun;
  bool autoPalette = false;
  bool scanlines = true;
  HudVisibilityMode hudMode = HudVisibilityMode::Auto;
  bool buttonSound = true;
  bool xboxLayout = false;
  bool showSysStats = false;
};

// Catalog & conversion helpers (implemented in theme.cpp)
const std::vector<ClockStyleOption>& getClockStyleOptions();
const std::vector<BackdropStyleOption>& getBackdropStyleOptions();
const std::vector<AlarmSoundOption>& getAlarmSoundOptions();
const std::vector<PaletteTheme>& getPaletteThemes();
const PaletteTheme& getPaletteTheme(NeonPalette p);
const std::vector<CatalogCity>& getCatalogTimezones();
const std::vector<WeatherLocation>& getPresetWeatherCities();

std::string toKey(AppMode m);
std::string toKey(ClockStyle s);
std::string toKey(BackdropStyle b);
std::string toKey(NeonPalette p);
std::string toKey(AlarmSoundId s);
std::string toKey(HudVisibilityMode h);

ClockStyle clockStyleFromKey(const std::string& k);
BackdropStyle backdropStyleFromKey(const std::string& k);
NeonPalette paletteFromKey(const std::string& k);
AlarmSoundId alarmSoundFromKey(const std::string& k);
HudVisibilityMode hudModeFromKey(const std::string& k);

// Smooth theme interpolation (matching smoothTheme.tsx)
class SmoothTheme {
 public:
  void update(NeonPalette target, float durationSec, float dtSec);
  const PaletteTheme& current() const { return current_; }
  void reset(NeonPalette target);

 private:
  NeonPalette target_ = NeonPalette::Outrun;
  PaletteTheme start_{};
  PaletteTheme current_{};
  float elapsed_ = 10.0f;
  float duration_ = 1.0f;
  bool initialized_ = false;
};

ColorRGBA lerpColor(const ColorRGBA& a, const ColorRGBA& b, float t);
ColorRGBA hexColor(const char* hex, float alpha = 1.0f);

} // namespace neon85
