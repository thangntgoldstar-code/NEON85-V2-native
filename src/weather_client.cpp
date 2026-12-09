#include "weather_client.hpp"

#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <sstream>
#include <thread>

namespace neon85 {

namespace {

std::string urlEncode(const std::string& val) {
  std::ostringstream escaped;
  for (unsigned char c : val) {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      escaped << char(c);
    } else if (c == ' ') {
      escaped << "%20";
    } else {
      char buf[8];
      std::snprintf(buf, sizeof(buf), "%%%02X", c);
      escaped << buf;
    }
  }
  return escaped.str();
}

size_t curlWriteCallback(void* ptr, size_t size, size_t nmemb, void* userdata) {
  auto* out = static_cast<std::string*>(userdata);
  size_t total = size * nmemb;
  out->append(static_cast<const char*>(ptr), total);
  return total;
}

bool httpGetViaLibcurl(const std::string& url, std::string& responseOut) {
  static void* handle = dlopen("libcurl.so.4", RTLD_LAZY);
  if (!handle) handle = dlopen("libcurl.so", RTLD_LAZY);
  if (!handle) return false;

  using InitFn = void* (*)();
  using SetoptFn = int (*)(void*, int, ...);
  using PerformFn = int (*)(void*);
  using GetinfoFn = int (*)(void*, int, ...);
  using CleanupFn = void (*)(void*);

  auto pInit = reinterpret_cast<InitFn>(dlsym(handle, "curl_easy_init"));
  auto pSetopt = reinterpret_cast<SetoptFn>(dlsym(handle, "curl_easy_setopt"));
  auto pPerform = reinterpret_cast<PerformFn>(dlsym(handle, "curl_easy_perform"));
  auto pGetinfo = reinterpret_cast<GetinfoFn>(dlsym(handle, "curl_easy_getinfo"));
  auto pCleanup = reinterpret_cast<CleanupFn>(dlsym(handle, "curl_easy_cleanup"));
  if (!pInit || !pSetopt || !pPerform || !pGetinfo || !pCleanup) return false;

  void* curl = pInit();
  if (!curl) return false;

  responseOut.clear();
  // Standard libcurl option codes:
  // URL=10002, WRITEDATA=10001, WRITEFUNCTION=20011, TIMEOUT=13, FOLLOWLOCATION=52, USERAGENT=10018
  pSetopt(curl, 10002, url.c_str());
  pSetopt(curl, 20011, curlWriteCallback);
  pSetopt(curl, 10001, &responseOut);
  pSetopt(curl, 13, 8L);
  pSetopt(curl, 52, 1L);
  pSetopt(curl, 10018, "NEON85-X55/1.0");

  int res = pPerform(curl);
  long httpCode = 0;
  // CURLINFO_RESPONSE_CODE = 0x200002
  pGetinfo(curl, 0x200002, &httpCode);
  pCleanup(curl);
  return (res == 0 && httpCode >= 200 && httpCode < 300 && !responseOut.empty());
}

bool httpGetViaCli(const std::string& url, std::string& responseOut) {
  std::string cmd = "curl -sSL --max-time 8 '" + url + "' 2>/dev/null";
  FILE* fp = popen(cmd.c_str(), "r");
  if (!fp) return false;
  responseOut.clear();
  char buf[4096];
  while (size_t n = std::fread(buf, 1, sizeof(buf), fp)) {
    responseOut.append(buf, n);
  }
  int status = pclose(fp);
  return (status == 0 && !responseOut.empty());
}

bool httpGet(const std::string& url, std::string& responseOut) {
  if (httpGetViaLibcurl(url, responseOut)) return true;
  return httpGetViaCli(url, responseOut);
}

// Lightweight JSON reader tailored for Open-Meteo payloads
struct JVal {
  enum Type { Null, Bool, Num, Str, Arr, Obj };
  Type type = Null;
  bool b = false;
  double n = 0.0;
  std::string s;
  std::vector<JVal> arr;
  std::vector<std::pair<std::string, JVal>> obj;

  const JVal* get(const char* key) const {
    if (type != Obj) return nullptr;
    for (const auto& kv : obj) {
      if (kv.first == key) return &kv.second;
    }
    return nullptr;
  }
};

struct JParser {
  const std::string& src;
  size_t pos = 0;

  void skipWs() {
    while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) ++pos;
  }
  bool parseStr(std::string& out) {
    skipWs();
    if (pos >= src.size() || src[pos] != '"') return false;
    ++pos;
    out.clear();
    while (pos < src.size()) {
      char c = src[pos++];
      if (c == '"') return true;
      if (c == '\\' && pos < src.size()) {
        char e = src[pos++];
        if (e == '"' || e == '\\' || e == '/') out += e;
        else if (e == 'n') out += '\n';
        else if (e == 't') out += '\t';
        else if (e == 'u' && pos + 4 <= src.size()) {
          unsigned int cp = std::strtoul(src.substr(pos, 4).c_str(), nullptr, 16);
          pos += 4;
          if (cp < 0x80) out += char(cp);
          else if (cp < 0x800) {
            out += char(0xC0 | (cp >> 6));
            out += char(0x80 | (cp & 0x3F));
          } else {
            out += char(0xE0 | (cp >> 12));
            out += char(0x80 | ((cp >> 6) & 0x3F));
            out += char(0x80 | (cp & 0x3F));
          }
        } else out += e;
      } else out += c;
    }
    return false;
  }
  bool parseVal(JVal& out) {
    skipWs();
    if (pos >= src.size()) return false;
    char c = src[pos];
    if (c == '"') { out.type = JVal::Str; return parseStr(out.s); }
    if (c == '{') {
      out.type = JVal::Obj; ++pos; skipWs();
      if (pos < src.size() && src[pos] == '}') { ++pos; return true; }
      while (pos < src.size()) {
        std::string k;
        if (!parseStr(k)) return false;
        skipWs();
        if (pos >= src.size() || src[pos] != ':') return false;
        ++pos;
        JVal v;
        if (!parseVal(v)) return false;
        out.obj.push_back({k, v});
        skipWs();
        if (pos < src.size() && src[pos] == ',') { ++pos; continue; }
        if (pos < src.size() && src[pos] == '}') { ++pos; return true; }
        return false;
      }
      return false;
    }
    if (c == '[') {
      out.type = JVal::Arr; ++pos; skipWs();
      if (pos < src.size() && src[pos] == ']') { ++pos; return true; }
      while (pos < src.size()) {
        JVal v;
        if (!parseVal(v)) return false;
        out.arr.push_back(v);
        skipWs();
        if (pos < src.size() && src[pos] == ',') { ++pos; continue; }
        if (pos < src.size() && src[pos] == ']') { ++pos; return true; }
        return false;
      }
      return false;
    }
    if (src.compare(pos, 4, "true") == 0) { out.type = JVal::Bool; out.b = true; pos += 4; return true; }
    if (src.compare(pos, 5, "false") == 0) { out.type = JVal::Bool; out.b = false; pos += 5; return true; }
    if (src.compare(pos, 4, "null") == 0) { out.type = JVal::Null; pos += 4; return true; }
    char* endPtr = nullptr;
    double d = std::strtod(src.c_str() + pos, &endPtr);
    if (endPtr == src.c_str() + pos) return false;
    out.type = JVal::Num;
    out.n = d;
    pos = static_cast<size_t>(endPtr - src.c_str());
    return true;
  }
};

} // namespace

WeatherDescription mapWmoCode(int code) {
  if (code == 0) return {"Trời quang đãng", WeatherKind::Clear};
  if (code == 1 || code == 2) return {"Ít mây", WeatherKind::Partly};
  if (code == 3) return {"Nhiều mây", WeatherKind::Cloudy};
  if (code == 45 || code == 48) return {"Sương mù", WeatherKind::Fog};
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return {"Có mưa", WeatherKind::Rain};
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return {"Tuyết rơi", WeatherKind::Snow};
  if (code >= 95) return {"Mưa dông", WeatherKind::Storm};
  return {"Ổn định", WeatherKind::Partly};
}

WeatherClient::~WeatherClient() {
  shuttingDown_.store(true);
}

void WeatherClient::requestWeather(const WeatherLocation& loc) {
  uint64_t seq = 0;
  {
    std::lock_guard<std::mutex> lk(mtx_);
    loading_ = true;
    error_.clear();
    seq = ++weatherReqSeq_;
  }

  std::thread([this, loc, seq]() {
    std::ostringstream url;
    url << "https://api.open-meteo.com/v1/forecast?latitude=" << loc.latitude
        << "&longitude=" << loc.longitude
        << "&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,weather_code,wind_speed_10m"
        << "&daily=weather_code,temperature_2m_max,temperature_2m_min&forecast_days=5&timezone=auto";

    std::string body;
    bool ok = httpGet(url.str(), body);
    if (shuttingDown_.load()) return;

    WeatherData parsed;
    bool validJson = false;
    if (ok) {
      JVal root;
      JParser p{body, 0};
      if (p.parseVal(root) && root.type == JVal::Obj) {
        const JVal* cur = root.get("current");
        if (cur && cur->type == JVal::Obj) {
          parsed.locationName = loc.name;
          if (const auto* v = cur->get("temperature_2m")) parsed.temperature = int(std::lround(v->n));
          if (const auto* v = cur->get("apparent_temperature")) parsed.apparentTemperature = int(std::lround(v->n));
          if (const auto* v = cur->get("relative_humidity_2m")) parsed.humidity = int(std::lround(v->n));
          if (const auto* v = cur->get("wind_speed_10m")) parsed.windSpeed = int(std::lround(v->n));
          if (const auto* v = cur->get("weather_code")) parsed.weatherCode = int(v->n);
          if (const auto* v = cur->get("is_day")) parsed.isDay = (v->type == JVal::Bool ? v->b : (v->n > 0.5));

          const JVal* daily = root.get("daily");
          if (daily && daily->type == JVal::Obj) {
            const JVal* times = daily->get("time");
            const JVal* codes = daily->get("weather_code");
            const JVal* tmax = daily->get("temperature_2m_max");
            const JVal* tmin = daily->get("temperature_2m_min");
            if (times && times->type == JVal::Arr) {
              size_t cnt = std::min<size_t>(5, times->arr.size());
              for (size_t i = 0; i < cnt; ++i) {
                WeatherForecastDay fd;
                fd.date = times->arr[i].s;
                if (codes && i < codes->arr.size()) fd.weatherCode = int(codes->arr[i].n);
                if (tmax && i < tmax->arr.size()) fd.tempMax = int(std::lround(tmax->arr[i].n));
                if (tmin && i < tmin->arr.size()) fd.tempMin = int(std::lround(tmin->arr[i].n));
                parsed.daily.push_back(fd);
              }
            }
          }
          parsed.updatedAtMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count();
          validJson = true;
        }
      }
    }

    std::lock_guard<std::mutex> lk(mtx_);
    if (seq != weatherReqSeq_) return;
    loading_ = false;
    if (validJson) {
      data_ = parsed;
      hasData_ = true;
      error_.clear();
    } else {
      error_ = "Không thể tải dữ liệu thời tiết (kiểm tra Wi-Fi)";
    }
  }).detach();
}

void WeatherClient::requestCitySearch(const std::string& query) {
  std::string trimmed = query;
  while (!trimmed.empty() && trimmed.front() == ' ') trimmed.erase(trimmed.begin());
  while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
  if (trimmed.empty()) {
    clearSearchResults();
    return;
  }

  uint64_t seq = 0;
  {
    std::lock_guard<std::mutex> lk(mtx_);
    searchLoading_ = true;
    searchError_.clear();
    seq = ++searchReqSeq_;
  }

  std::thread([this, trimmed, seq]() {
    std::string url = "https://geocoding-api.open-meteo.com/v1/search?name=" +
                      urlEncode(trimmed) + "&count=6&language=vi&format=json";
    std::string body;
    bool ok = httpGet(url, body);
    if (shuttingDown_.load()) return;

    std::vector<WeatherLocation> found;
    if (ok) {
      JVal root;
      JParser p{body, 0};
      if (p.parseVal(root) && root.type == JVal::Obj) {
        const JVal* res = root.get("results");
        if (res && res->type == JVal::Arr) {
          for (const auto& item : res->arr) {
            if (item.type != JVal::Obj) continue;
            WeatherLocation loc;
            if (const auto* v = item.get("name")) loc.name = v->s;
            if (const auto* v = item.get("country")) loc.country = v->s;
            if (const auto* v = item.get("latitude")) loc.latitude = v->n;
            if (const auto* v = item.get("longitude")) loc.longitude = v->n;
            if (!loc.name.empty()) found.push_back(loc);
          }
        }
      }
    }

    std::lock_guard<std::mutex> lk(mtx_);
    if (seq != searchReqSeq_) return;
    searchLoading_ = false;
    if (!ok) {
      searchError_ = "Lỗi tìm kiếm thành phố";
      searchResults_.clear();
    } else {
      searchResults_ = std::move(found);
      searchError_.clear();
    }
  }).detach();
}

void WeatherClient::clearSearchResults() {
  std::lock_guard<std::mutex> lk(mtx_);
  ++searchReqSeq_;
  searchLoading_ = false;
  searchError_.clear();
  searchResults_.clear();
}

bool WeatherClient::isWeatherLoading() const {
  std::lock_guard<std::mutex> lk(mtx_);
  return loading_;
}
std::string WeatherClient::weatherError() const {
  std::lock_guard<std::mutex> lk(mtx_);
  return error_;
}
bool WeatherClient::hasWeatherData() const {
  std::lock_guard<std::mutex> lk(mtx_);
  return hasData_;
}
WeatherData WeatherClient::weatherSnapshot() const {
  std::lock_guard<std::mutex> lk(mtx_);
  return data_;
}
bool WeatherClient::isSearchLoading() const {
  std::lock_guard<std::mutex> lk(mtx_);
  return searchLoading_;
}
std::string WeatherClient::searchError() const {
  std::lock_guard<std::mutex> lk(mtx_);
  return searchError_;
}
std::vector<WeatherLocation> WeatherClient::searchResultsSnapshot() const {
  std::lock_guard<std::mutex> lk(mtx_);
  return searchResults_;
}

} // namespace neon85
