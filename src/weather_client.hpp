#pragma once

#include "types.hpp"
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace neon85 {

enum class WeatherKind {
  Clear = 0,
  Partly,
  Cloudy,
  Rain,
  Storm,
  Fog,
  Snow
};

struct WeatherDescription {
  std::string label;
  WeatherKind kind = WeatherKind::Partly;
};

WeatherDescription mapWmoCode(int code);

class WeatherClient {
 public:
  WeatherClient() = default;
  ~WeatherClient();

  void requestWeather(const WeatherLocation& loc);
  void requestCitySearch(const std::string& query);
  void clearSearchResults();

  // Thread-safe snapshots for main UI thread
  bool isWeatherLoading() const;
  std::string weatherError() const;
  bool hasWeatherData() const;
  WeatherData weatherSnapshot() const;

  bool isSearchLoading() const;
  std::string searchError() const;
  std::vector<WeatherLocation> searchResultsSnapshot() const;

 private:
  mutable std::mutex mtx_;
  WeatherData data_{};
  bool hasData_ = false;
  bool loading_ = false;
  std::string error_;
  uint64_t weatherReqSeq_ = 0;

  std::vector<WeatherLocation> searchResults_;
  bool searchLoading_ = false;
  std::string searchError_;
  uint64_t searchReqSeq_ = 0;
  std::atomic<bool> shuttingDown_{false};
};

} // namespace neon85
