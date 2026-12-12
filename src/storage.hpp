#pragma once

#include "types.hpp"
#include <string>
#include <vector>

namespace neon85 {

std::string resolveAppDir(const char* argv0);
void ensureAppDirectories(const std::string& appDir);

ClockSettings loadSettings(const std::string& appDir);
void saveSettings(const std::string& appDir, const ClockSettings& s);

std::vector<AlarmItem> loadAlarms(const std::string& appDir);
void saveAlarms(const std::string& appDir, const std::vector<AlarmItem>& alarms);

std::vector<WorldCity> loadWorldCities(const std::string& appDir);
void saveWorldCities(const std::string& appDir, const std::vector<WorldCity>& cities);

WeatherLocation loadWeatherLocation(const std::string& appDir);
void saveWeatherLocation(const std::string& appDir, const WeatherLocation& loc);

BatteryStatusInfo readBatteryStatus();
SysStatsInfo sampleSystemStats();

} // namespace neon85
