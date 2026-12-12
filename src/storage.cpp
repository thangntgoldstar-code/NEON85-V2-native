#include "storage.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace neon85 {

namespace {

std::string dirName(const std::string& path) {
  auto pos = path.find_last_of('/');
  if (pos == std::string::npos) return ".";
  if (pos == 0) return "/";
  return path.substr(0, pos);
}

void mkdirIfNeeded(const std::string& path) {
  struct stat st {};
  if (stat(path.c_str(), &st) != 0) {
    mkdir(path.c_str(), 0755);
  }
}

std::string readFileText(const std::string& path) {
  std::ifstream ifs(path);
  if (!ifs.is_open()) return "";
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return oss.str();
}

void writeFileText(const std::string& path, const std::string& content) {
  std::string tmp = path + ".tmp";
  std::ofstream ofs(tmp);
  if (!ofs.is_open()) return;
  ofs << content;
  ofs.close();
  std::rename(tmp.c_str(), path.c_str());
}

std::string jsonEscape(const std::string& s) {
  std::string out = "\"";
  for (unsigned char c : s) {
    if (c == '"') out += "\\\"";
    else if (c == '\\') out += "\\\\";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else if (c == '\t') out += "\\t";
    else if (c < 0x20) {
      char buf[8];
      std::snprintf(buf, sizeof(buf), "\\u%04x", c);
      out += buf;
    } else {
      out += char(c);
    }
  }
  out += '"';
  return out;
}

// Tiny zero-dependency JSON parser for strict portable state
struct JsonVal {
  enum Type { Null, Bool, Num, Str, Arr, Obj };
  Type type = Null;
  bool b = false;
  double n = 0.0;
  std::string s;
  std::vector<JsonVal> arr;
  std::vector<std::pair<std::string, JsonVal>> obj;

  const JsonVal* get(const char* key) const {
    if (type != Obj) return nullptr;
    for (const auto& kv : obj) {
      if (kv.first == key) return &kv.second;
    }
    return nullptr;
  }
  std::string str(const char* key, const std::string& def = "") const {
    const auto* v = get(key);
    return (v && v->type == Str) ? v->s : def;
  }
  bool boolean(const char* key, bool def) const {
    const auto* v = get(key);
    return (v && v->type == Bool) ? v->b : def;
  }
  double number(const char* key, double def) const {
    const auto* v = get(key);
    return (v && v->type == Num) ? v->n : def;
  }
};

struct JsonParser {
  const std::string& src;
  size_t pos = 0;

  void skipWs() {
    while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) ++pos;
  }
  bool parseString(std::string& out) {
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
        else if (e == 'r') out += '\r';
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
        } else {
          out += e;
        }
      } else {
        out += c;
      }
    }
    return false;
  }
  bool parseValue(JsonVal& out) {
    skipWs();
    if (pos >= src.size()) return false;
    char c = src[pos];
    if (c == '"') {
      out.type = JsonVal::Str;
      return parseString(out.s);
    }
    if (c == '{') {
      out.type = JsonVal::Obj;
      ++pos;
      skipWs();
      if (pos < src.size() && src[pos] == '}') { ++pos; return true; }
      while (pos < src.size()) {
        std::string key;
        if (!parseString(key)) return false;
        skipWs();
        if (pos >= src.size() || src[pos] != ':') return false;
        ++pos;
        JsonVal val;
        if (!parseValue(val)) return false;
        out.obj.push_back({key, val});
        skipWs();
        if (pos < src.size() && src[pos] == ',') { ++pos; continue; }
        if (pos < src.size() && src[pos] == '}') { ++pos; return true; }
        return false;
      }
      return false;
    }
    if (c == '[') {
      out.type = JsonVal::Arr;
      ++pos;
      skipWs();
      if (pos < src.size() && src[pos] == ']') { ++pos; return true; }
      while (pos < src.size()) {
        JsonVal val;
        if (!parseValue(val)) return false;
        out.arr.push_back(val);
        skipWs();
        if (pos < src.size() && src[pos] == ',') { ++pos; continue; }
        if (pos < src.size() && src[pos] == ']') { ++pos; return true; }
        return false;
      }
      return false;
    }
    if (src.compare(pos, 4, "true") == 0) {
      out.type = JsonVal::Bool; out.b = true; pos += 4; return true;
    }
    if (src.compare(pos, 5, "false") == 0) {
      out.type = JsonVal::Bool; out.b = false; pos += 5; return true;
    }
    if (src.compare(pos, 4, "null") == 0) {
      out.type = JsonVal::Null; pos += 4; return true;
    }
    char* endPtr = nullptr;
    double d = std::strtod(src.c_str() + pos, &endPtr);
    if (endPtr == src.c_str() + pos) return false;
    out.type = JsonVal::Num;
    out.n = d;
    pos = static_cast<size_t>(endPtr - src.c_str());
    return true;
  }
};

} // namespace

std::string resolveAppDir(const char* argv0) {
  char exeBuf[2048];
  ssize_t len = readlink("/proc/self/exe", exeBuf, sizeof(exeBuf) - 1);
  if (len > 0) {
    exeBuf[len] = '\0';
    return dirName(exeBuf);
  }
  if (argv0 && argv0[0] != '\0') {
    char realBuf[2048];
    if (realpath(argv0, realBuf)) {
      return dirName(realBuf);
    }
  }
  return ".";
}

void ensureAppDirectories(const std::string& appDir) {
  mkdirIfNeeded(appDir + "/data");
  mkdirIfNeeded(appDir + "/fonts");
  mkdirIfNeeded(appDir + "/audio");
  mkdirIfNeeded(appDir + "/audio/music");
  mkdirIfNeeded(appDir + "/audio/alarms");
}

ClockSettings loadSettings(const std::string& appDir) {
  ClockSettings s;
  std::string raw = readFileText(appDir + "/data/settings.json");
  if (raw.empty()) return s;

  JsonVal root;
  JsonParser p{raw, 0};
  if (!p.parseValue(root) || root.type != JsonVal::Obj) return s;

  s.clockStyle = clockStyleFromKey(root.str("clockStyle", "digital"));
  s.backdropStyle = backdropStyleFromKey(root.str("backdropStyle", "grid"));
  s.autoBackdrop = root.boolean("autoBackdrop", s.autoBackdrop);
  s.is24Hour = root.boolean("is24Hour", s.is24Hour);
  s.showSeconds = root.boolean("showSeconds", s.showSeconds);
  s.ecoMode = root.boolean("ecoMode", s.ecoMode);
  s.palette = paletteFromKey(root.str("palette", "outrun"));
  s.autoPalette = root.boolean("autoPalette", s.autoPalette);
  s.scanlines = root.boolean("scanlines", s.scanlines);
  s.hudMode = hudModeFromKey(root.str("hudMode", "auto"));
  s.buttonSound = root.boolean("buttonSound", s.buttonSound);
  s.xboxLayout = root.boolean("xboxLayout", s.xboxLayout);
  s.showSysStats = root.boolean("showSysStats", s.showSysStats);
  return s;
}

void saveSettings(const std::string& appDir, const ClockSettings& s) {
  std::ostringstream oss;
  oss << "{\n"
      << "  \"clockStyle\": " << jsonEscape(toKey(s.clockStyle)) << ",\n"
      << "  \"backdropStyle\": " << jsonEscape(toKey(s.backdropStyle)) << ",\n"
      << "  \"autoBackdrop\": " << (s.autoBackdrop ? "true" : "false") << ",\n"
      << "  \"is24Hour\": " << (s.is24Hour ? "true" : "false") << ",\n"
      << "  \"showSeconds\": " << (s.showSeconds ? "true" : "false") << ",\n"
      << "  \"ecoMode\": " << (s.ecoMode ? "true" : "false") << ",\n"
      << "  \"palette\": " << jsonEscape(toKey(s.palette)) << ",\n"
      << "  \"autoPalette\": " << (s.autoPalette ? "true" : "false") << ",\n"
      << "  \"scanlines\": " << (s.scanlines ? "true" : "false") << ",\n"
      << "  \"hudMode\": " << jsonEscape(toKey(s.hudMode)) << ",\n"
      << "  \"buttonSound\": " << (s.buttonSound ? "true" : "false") << ",\n"
      << "  \"xboxLayout\": " << (s.xboxLayout ? "true" : "false") << ",\n"
      << "  \"showSysStats\": " << (s.showSysStats ? "true" : "false") << "\n"
      << "}\n";
  writeFileText(appDir + "/data/settings.json", oss.str());
}

std::vector<AlarmItem> loadAlarms(const std::string& appDir) {
  std::vector<AlarmItem> defaults = {
      {"alarm-morning", "06:30", "Chào buổi sáng", false, {1, 2, 3, 4, 5}, AlarmSoundId::Outrun},
      {"alarm-focus", "21:00", "Giờ chơi retro", false, {0, 6}, AlarmSoundId::Crystal},
  };
  std::string raw = readFileText(appDir + "/data/alarms.json");
  if (raw.empty()) return defaults;

  JsonVal root;
  JsonParser p{raw, 0};
  if (!p.parseValue(root) || root.type != JsonVal::Arr) return defaults;

  std::vector<AlarmItem> out;
  for (const auto& item : root.arr) {
    if (item.type != JsonVal::Obj) continue;
    AlarmItem a;
    a.id = item.str("id", "alarm");
    a.time = item.str("time", "07:00");
    a.label = item.str("label", "Báo thức");
    a.enabled = item.boolean("enabled", false);
    a.sound = alarmSoundFromKey(item.str("sound", "outrun"));
    const auto* daysVal = item.get("days");
    if (daysVal && daysVal->type == JsonVal::Arr) {
      for (const auto& d : daysVal->arr) {
        if (d.type == JsonVal::Num) {
          int dv = int(d.n);
          if (dv >= 0 && dv <= 6) a.days.push_back(dv);
        }
      }
    }
    out.push_back(a);
  }
  return out;
}

void saveAlarms(const std::string& appDir, const std::vector<AlarmItem>& alarms) {
  std::ostringstream oss;
  oss << "[\n";
  for (size_t i = 0; i < alarms.size(); ++i) {
    const auto& a = alarms[i];
    oss << "  {\n"
        << "    \"id\": " << jsonEscape(a.id) << ",\n"
        << "    \"time\": " << jsonEscape(a.time) << ",\n"
        << "    \"label\": " << jsonEscape(a.label) << ",\n"
        << "    \"enabled\": " << (a.enabled ? "true" : "false") << ",\n"
        << "    \"days\": [";
    for (size_t j = 0; j < a.days.size(); ++j) {
      if (j > 0) oss << ", ";
      oss << a.days[j];
    }
    oss << "],\n"
        << "    \"sound\": " << jsonEscape(toKey(a.sound)) << "\n"
        << "  }" << (i + 1 < alarms.size() ? "," : "") << "\n";
  }
  oss << "]\n";
  writeFileText(appDir + "/data/alarms.json", oss.str());
}

std::vector<WorldCity> loadWorldCities(const std::string& appDir) {
  std::vector<WorldCity> defaults = {
      {"Asia/Tokyo", "Tokyo", "Nhật Bản", "Asia/Tokyo"},
      {"Europe/London", "London", "Anh", "Europe/London"},
      {"America/New_York", "New York", "Hoa Kỳ", "America/New_York"},
  };
  std::string raw = readFileText(appDir + "/data/world_cities.json");
  if (raw.empty()) return defaults;

  JsonVal root;
  JsonParser p{raw, 0};
  if (!p.parseValue(root) || root.type != JsonVal::Arr) return defaults;

  std::vector<WorldCity> out;
  for (const auto& item : root.arr) {
    if (item.type != JsonVal::Obj) continue;
    WorldCity c;
    c.id = item.str("id");
    c.name = item.str("name");
    c.country = item.str("country");
    c.timezone = item.str("timezone");
    if (!c.timezone.empty()) out.push_back(c);
  }
  return out;
}

void saveWorldCities(const std::string& appDir, const std::vector<WorldCity>& cities) {
  std::ostringstream oss;
  oss << "[\n";
  for (size_t i = 0; i < cities.size(); ++i) {
    const auto& c = cities[i];
    oss << "  {"
        << "\"id\": " << jsonEscape(c.id) << ", "
        << "\"name\": " << jsonEscape(c.name) << ", "
        << "\"country\": " << jsonEscape(c.country) << ", "
        << "\"timezone\": " << jsonEscape(c.timezone) << "}"
        << (i + 1 < cities.size() ? "," : "") << "\n";
  }
  oss << "]\n";
  writeFileText(appDir + "/data/world_cities.json", oss.str());
}

WeatherLocation loadWeatherLocation(const std::string& appDir) {
  WeatherLocation def = getPresetWeatherCities()[0];
  std::string raw = readFileText(appDir + "/data/weather_loc.json");
  if (raw.empty()) return def;

  JsonVal root;
  JsonParser p{raw, 0};
  if (!p.parseValue(root) || root.type != JsonVal::Obj) return def;

  WeatherLocation loc;
  loc.name = root.str("name", def.name);
  loc.country = root.str("country", def.country);
  loc.latitude = root.number("latitude", def.latitude);
  loc.longitude = root.number("longitude", def.longitude);
  return loc;
}

void saveWeatherLocation(const std::string& appDir, const WeatherLocation& loc) {
  std::ostringstream oss;
  oss << "{\n"
      << "  \"name\": " << jsonEscape(loc.name) << ",\n"
      << "  \"country\": " << jsonEscape(loc.country) << ",\n"
      << "  \"latitude\": " << loc.latitude << ",\n"
      << "  \"longitude\": " << loc.longitude << "\n"
      << "}\n";
  writeFileText(appDir + "/data/weather_loc.json", oss.str());
}

BatteryStatusInfo readBatteryStatus() {
  BatteryStatusInfo info;
  DIR* dir = opendir("/sys/class/power_supply");
  if (!dir) return info;

  struct dirent* ent = nullptr;
  while ((ent = readdir(dir)) != nullptr) {
    if (ent->d_name[0] == '.') continue;
    std::string base = std::string("/sys/class/power_supply/") + ent->d_name;
    std::string typeStr = readFileText(base + "/type");
    if (typeStr.find("Battery") == std::string::npos) continue;

    std::string capStr = readFileText(base + "/capacity");
    if (capStr.empty()) continue;

    int cap = std::atoi(capStr.c_str());
    if (cap < 0) cap = 0;
    if (cap > 100) cap = 100;
    std::string statusStr = readFileText(base + "/status");
    info.level = cap;
    info.charging = (statusStr.find("Charging") != std::string::npos ||
                     statusStr.find("Full") != std::string::npos);
    info.supported = true;
    break;
  }
  closedir(dir);
  return info;
}

SysStatsInfo sampleSystemStats() {
  SysStatsInfo st;

  // CPU % from /proc/stat delta
  static uint64_t prevTotal = 0;
  static uint64_t prevIdle = 0;
  std::string statText = readFileText("/proc/stat");
  if (!statText.empty()) {
    std::istringstream iss(statText);
    std::string cpuLbl;
    uint64_t user = 0, nice = 0, sys = 0, idle = 0, iowait = 0, irq = 0, softirq = 0, steal = 0;
    if ((iss >> cpuLbl >> user >> nice >> sys >> idle >> iowait >> irq >> softirq >> steal) &&
        cpuLbl == "cpu") {
      uint64_t idleAll = idle + iowait;
      uint64_t totalAll = user + nice + sys + idle + iowait + irq + softirq + steal;
      if (prevTotal > 0 && totalAll > prevTotal) {
        uint64_t dTotal = totalAll - prevTotal;
        uint64_t dIdle = (idleAll >= prevIdle) ? (idleAll - prevIdle) : 0;
        float busy = float(dTotal > dIdle ? (dTotal - dIdle) : 0) * 100.0f / float(dTotal);
        if (busy < 0.0f) busy = 0.0f;
        if (busy > 100.0f) busy = 100.0f;
        st.cpuPct = busy;
      }
      prevTotal = totalAll;
      prevIdle = idleAll;
    }
  }

  // RAM usage from /proc/meminfo
  std::string memText = readFileText("/proc/meminfo");
  if (!memText.empty()) {
    long totalKb = 0, availKb = 0, freeKb = 0, buffersKb = 0, cachedKb = 0;
    std::istringstream iss(memText);
    std::string line;
    while (std::getline(iss, line)) {
      long val = 0;
      if (std::sscanf(line.c_str(), "MemTotal: %ld", &val) == 1) totalKb = val;
      else if (std::sscanf(line.c_str(), "MemAvailable: %ld", &val) == 1) availKb = val;
      else if (std::sscanf(line.c_str(), "MemFree: %ld", &val) == 1) freeKb = val;
      else if (std::sscanf(line.c_str(), "Buffers: %ld", &val) == 1) buffersKb = val;
      else if (std::sscanf(line.c_str(), "Cached: %ld", &val) == 1) cachedKb = val;
    }
    if (totalKb > 0) {
      long freeAll = (availKb > 0) ? availKb : (freeKb + buffersKb + cachedKb);
      long usedKb = (totalKb > freeAll) ? (totalKb - freeAll) : 0;
      st.ramTotalMb = int(totalKb / 1024);
      st.ramUsedMb = int(usedKb / 1024);
      st.ramPct = float(usedKb) * 100.0f / float(totalKb);
    }
  }

  // SoC Temperature from /sys/class/thermal/thermal_zone*/temp
  for (int z = 0; z < 6; ++z) {
    std::string path = "/sys/class/thermal/thermal_zone" + std::to_string(z) + "/temp";
    std::string tStr = readFileText(path);
    if (tStr.empty()) continue;
    long raw = std::atol(tStr.c_str());
    float c = (raw > 1000) ? (float(raw) / 1000.0f) : float(raw);
    if (c >= 5.0f && c <= 125.0f) {
      st.tempC = c;
      st.hasTemp = true;
      break;
    }
  }

  return st;
}

} // namespace neon85
