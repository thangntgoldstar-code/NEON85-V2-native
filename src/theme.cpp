#include "types.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace neon85 {

ColorRGBA hexColor(const char* hex, float alpha) {
  if (!hex || hex[0] != '#') return {1.0f, 1.0f, 1.0f, alpha};
  unsigned int val = static_cast<unsigned int>(std::strtoul(hex + 1, nullptr, 16));
  float r = float((val >> 16) & 0xFF) / 255.0f;
  float g = float((val >> 8) & 0xFF) / 255.0f;
  float b = float(val & 0xFF) / 255.0f;
  return {r, g, b, alpha};
}

ColorRGBA lerpColor(const ColorRGBA& a, const ColorRGBA& b, float t) {
  float k = std::max(0.0f, std::min(1.0f, t));
  return {
      a.r + (b.r - a.r) * k,
      a.g + (b.g - a.g) * k,
      a.b + (b.b - a.b) * k,
      a.a + (b.a - a.a) * k,
  };
}

const std::vector<ClockStyleOption>& getClockStyleOptions() {
  static const std::vector<ClockStyleOption> kOpts = {
      {ClockStyle::Digital, "digital", "Số Neon 80s", "Số Neon"},
      {ClockStyle::Segment, "segment", "Thanh Tinh Thể LCD", "Thanh LCD"},
      {ClockStyle::Flip, "flip", "Lịch Lật Cơ Khí", "Lật Lịch"},
      {ClockStyle::Analog, "analog", "Đồng Hồ Kim Retro", "Kim Retro"},
      {ClockStyle::Matrix, "matrix", "LED Ma Trận Arcade", "Ma Trận"},
      {ClockStyle::Radar, "radar", "Vòng Quỹ Đạo Cyber", "Quỹ Đạo"},
      {ClockStyle::GlassDual, "glassDual", "Kính Mờ Song Hành", "Kính Đôi"},
      {ClockStyle::GlassCrystal, "glassCrystal", "Thủy Tinh Trong Suốt", "Thủy Tinh"},
      {ClockStyle::FallingBars, "fallingBars", "Thanh Sáng Rơi", "Thanh Rơi"},
      {ClockStyle::Minimal, "minimal", "Tối Giản Khổng Lồ", "Tối Giản"},
  };
  return kOpts;
}

const std::vector<BackdropStyleOption>& getBackdropStyleOptions() {
  static const std::vector<BackdropStyleOption> kOpts = {
      {BackdropStyle::Grid, "grid", "Lưới 3D Outrun", "Mặt trời 80s, núi & lưới phản quang"},
      {BackdropStyle::Warp, "warp", "Du Hành Vũ Trụ", "Các vệt sao tốc độ ánh sáng"},
      {BackdropStyle::Wave, "wave", "Sóng Âm Synthwave", "Sóng dao động điện tử phát sáng"},
      {BackdropStyle::Rain, "rain", "Mưa Neon Đêm", "Đô thị đêm & vệt sáng phản chiếu"},
      {BackdropStyle::Aurora, "aurora", "Cực Quang Neon", "Cực quang dịu êm & mặt nước gợn sóng"},
      {BackdropStyle::Fluid, "fluid", "Sắc Màu Hòa Quyện", "Mảng màu rực rỡ di chuyển & biến chuyển liên tục"},
      {BackdropStyle::Ribbon, "ribbon", "Dải Sóng Lưới", "Đường cong lượn sóng đa sắc chuyển động mượt mà"},
      {BackdropStyle::Bubbles, "bubbles", "Bong Bóng Sắc Màu", "Bong bóng to nhỏ rực rỡ trôi nhẹ hòa quyện"},
      {BackdropStyle::Matrix, "matrix", "Dòng Chảy Ma Trận", "Mưa ký tự số cyber rơi rực rỡ"},
      {BackdropStyle::Highway, "highway", "Cao Tốc Neon 80s", "Đường cao tốc, đèn đường & cây bên lộ"},
      {BackdropStyle::Tunnel, "tunnel", "Đường Hầm Hồi Ức", "Đường hầm không gian 3D phát sáng"},
      {BackdropStyle::Fireflies, "fireflies", "Đêm Đom Đóm", "Rừng đêm tĩnh lặng & đom đóm lập lòe dịu nhẹ"},
      {BackdropStyle::Prism, "prism", "Khúc Xạ Pha Lê", "Tia sáng lăng kính & tinh thể nổi lấp lánh"},
      {BackdropStyle::Void, "void", "Xanh Thẳm Tĩnh Lặng", "Ánh sáng chuyển động cực nhẹ, tiết kiệm pin"},
  };
  return kOpts;
}

const std::vector<AlarmSoundOption>& getAlarmSoundOptions() {
  static const std::vector<AlarmSoundOption> kOpts = {
      {AlarmSoundId::Outrun, "outrun", "Outrun Arpeggio", "Hợp âm synth sóng đôi thập niên 80 ấm áp"},
      {AlarmSoundId::Laser, "laser", "Arcade Pulse", "Nhịp điện tử cổ điển rộn ràng"},
      {AlarmSoundId::Midnight, "midnight", "Midnight Pad", "Âm thanh trầm lắng ngân vang dịu nhẹ"},
      {AlarmSoundId::Crystal, "crystal", "Crystal DX Bell", "Tiếng chuông FM trong trẻo sắc nét"},
      {AlarmSoundId::Quartz, "quartz", "Quartz Retro Beep", "Tiếng bíp đồng hồ điện tử hoài cổ"},
  };
  return kOpts;
}

const std::vector<PaletteTheme>& getPaletteThemes() {
  static const std::vector<PaletteTheme> kThemes = {
      {NeonPalette::Outrun, "outrun", "Neon Tím Hồng",
       hexColor("#f472b6"), hexColor("#c084fc"), hexColor("#38bdf8"),
       {232 / 255.f, 121 / 255.f, 249 / 255.f, 0.36f},
       hexColor("#03071c"), hexColor("#070f36"), hexColor("#2a0f4a")},
      {NeonPalette::Cyberblue, "cyberblue", "Xanh Lam Điện Tử",
       hexColor("#38bdf8"), hexColor("#e879f9"), hexColor("#818cf8"),
       {56 / 255.f, 189 / 255.f, 248 / 255.f, 0.34f},
       hexColor("#020617"), hexColor("#071338"), hexColor("#161b54")},
      {NeonPalette::Sunset, "sunset", "Hoàng Hôn 1985",
       hexColor("#fb7185"), hexColor("#f0abfc"), hexColor("#fbbf24"),
       {251 / 255.f, 113 / 255.f, 133 / 255.f, 0.35f},
       hexColor("#04081d"), hexColor("#0c123d"), hexColor("#3b0e42")},
      {NeonPalette::Emerald, "emerald", "Lục Bảo Cyber",
       hexColor("#34d399"), hexColor("#22d3ee"), hexColor("#a78bfa"),
       {52 / 255.f, 211 / 255.f, 153 / 255.f, 0.32f},
       hexColor("#020817"), hexColor("#061830"), hexColor("#0a2e3d")},
      {NeonPalette::Ultraviolet, "ultraviolet", "Tím Cực Quang",
       hexColor("#a855f7"), hexColor("#f0abfc"), hexColor("#60a5fa"),
       {168 / 255.f, 85 / 255.f, 247 / 255.f, 0.36f},
       hexColor("#03061a"), hexColor("#0b0e3b"), hexColor("#2b0d59")},
      {NeonPalette::Crimson, "crimson", "Hồng Ngọc Arcade",
       hexColor("#fb7185"), hexColor("#60a5fa"), hexColor("#38bdf8"),
       {244 / 255.f, 63 / 255.f, 94 / 255.f, 0.34f},
       hexColor("#030719"), hexColor("#0a1033"), hexColor("#3b0b2d")},
      {NeonPalette::Amber, "amber", "Vàng Hổ Phách",
       hexColor("#fbbf24"), hexColor("#f97316"), hexColor("#fde047"),
       {251 / 255.f, 191 / 255.f, 36 / 255.f, 0.34f},
       hexColor("#050817"), hexColor("#121536"), hexColor("#3a1b19")},
      {NeonPalette::Ice, "ice", "Băng Giá Bắc Cực",
       hexColor("#67e8f9"), hexColor("#93c5fd"), hexColor("#e0f2fe"),
       {103 / 255.f, 232 / 255.f, 249 / 255.f, 0.32f},
       hexColor("#02091c"), hexColor("#071b3d"), hexColor("#10345c")},
      {NeonPalette::Sakura, "sakura", "Anh Đào Đêm",
       hexColor("#f9a8d4"), hexColor("#fb7185"), hexColor("#fde68a"),
       {249 / 255.f, 168 / 255.f, 212 / 255.f, 0.34f},
       hexColor("#05071b"), hexColor("#13113b"), hexColor("#3d1545")},
      {NeonPalette::Cobalt, "cobalt", "Cobalt Biển Sâu",
       hexColor("#60a5fa"), hexColor("#34d399"), hexColor("#a5b4fc"),
       {96 / 255.f, 165 / 255.f, 250 / 255.f, 0.34f},
       hexColor("#02071a"), hexColor("#06153c"), hexColor("#0e295e")},
      {NeonPalette::Gold, "gold", "Hoàng Kim Neon",
       hexColor("#facc15"), hexColor("#fb7185"), hexColor("#38bdf8"),
       {250 / 255.f, 204 / 255.f, 21 / 255.f, 0.32f},
       hexColor("#04071a"), hexColor("#0e133b"), hexColor("#351c3d")},
      {NeonPalette::Mint, "mint", "Bạc Hà Tĩnh Lặng",
       hexColor("#2dd4bf"), hexColor("#818cf8"), hexColor("#67e8f9"),
       {45 / 255.f, 212 / 255.f, 191 / 255.f, 0.34f},
       hexColor("#02081a"), hexColor("#061736"), hexColor("#0b2f45")},
      {NeonPalette::Prism, "prism", "Lăng Kính Rực Rỡ",
       hexColor("#ff7a2f"), hexColor("#ec4899"), hexColor("#3b82f6"),
       {255 / 255.f, 122 / 255.f, 47 / 255.f, 0.38f},
       hexColor("#160c3b"), hexColor("#431561"), hexColor("#b53726")},
      {NeonPalette::Spectrum, "spectrum", "Lam Ngọc Đa Sắc",
       hexColor("#38bdf8"), hexColor("#a855f7"), hexColor("#fb7185"),
       {56 / 255.f, 189 / 255.f, 248 / 255.f, 0.36f},
       hexColor("#06143b"), hexColor("#132a6e"), hexColor("#311b6e")},
      {NeonPalette::Coralwave, "coralwave", "Cam Đào Rực Sáng",
       hexColor("#fb923c"), hexColor("#f43f5e"), hexColor("#fde047"),
       {251 / 255.f, 146 / 255.f, 60 / 255.f, 0.38f},
       hexColor("#1f0b2e"), hexColor("#521438"), hexColor("#9c3621")},
      {NeonPalette::Tropical, "tropical", "Nhiệt Đới Tươi Sáng",
       hexColor("#22d3ee"), hexColor("#34d399"), hexColor("#6366f1"),
       {34 / 255.f, 211 / 255.f, 238 / 255.f, 0.36f},
       hexColor("#051f33"), hexColor("#0b3854"), hexColor("#1d4ed8")},
      {NeonPalette::AuroraBright, "auroraBright", "Cực Quang Rực Cháy",
       hexColor("#4ade80"), hexColor("#2dd4bf"), hexColor("#e879f9"),
       {74 / 255.f, 222 / 255.f, 128 / 255.f, 0.36f},
       hexColor("#071b30"), hexColor("#0c3547"), hexColor("#431a66")},
      {NeonPalette::Rubyviolet, "rubyviolet", "Ruby Lam Tím",
       hexColor("#fb7185"), hexColor("#a855f7"), hexColor("#38bdf8"),
       {251 / 255.f, 113 / 255.f, 133 / 255.f, 0.36f},
       hexColor("#15082e"), hexColor("#2d1259"), hexColor("#701a4e")},
  };
  return kThemes;
}

const PaletteTheme& getPaletteTheme(NeonPalette p) {
  const auto& all = getPaletteThemes();
  int idx = static_cast<int>(p);
  if (idx < 0 || idx >= static_cast<int>(all.size())) return all[0];
  return all[idx];
}

const std::vector<CatalogCity>& getCatalogTimezones() {
  static const std::vector<CatalogCity> kCatalog = {
      {"Asia/Ho_Chi_Minh", "TP. Hồ Chí Minh", "Việt Nam", "Asia/Ho_Chi_Minh", 10.82f, 106.63f},
      {"Asia/Bangkok", "Bangkok", "Thái Lan", "Asia/Bangkok", 13.75f, 100.5f},
      {"Asia/Singapore", "Singapore", "Singapore", "Asia/Singapore", 1.35f, 103.82f},
      {"Asia/Kuala_Lumpur", "Kuala Lumpur", "Malaysia", "Asia/Kuala_Lumpur", 3.14f, 101.69f},
      {"Asia/Jakarta", "Jakarta", "Indonesia", "Asia/Jakarta", -6.21f, 106.85f},
      {"Asia/Manila", "Manila", "Philippines", "Asia/Manila", 14.6f, 120.98f},
      {"Asia/Hong_Kong", "Hồng Kông", "Trung Quốc", "Asia/Hong_Kong", 22.32f, 114.17f},
      {"Asia/Taipei", "Đài Bắc", "Đài Loan", "Asia/Taipei", 25.03f, 121.57f},
      {"Asia/Shanghai", "Thượng Hải", "Trung Quốc", "Asia/Shanghai", 31.23f, 121.47f},
      {"Asia/Tokyo", "Tokyo", "Nhật Bản", "Asia/Tokyo", 35.68f, 139.69f},
      {"Asia/Seoul", "Seoul", "Hàn Quốc", "Asia/Seoul", 37.56f, 126.97f},
      {"Asia/Kolkata", "Mumbai", "Ấn Độ", "Asia/Kolkata", 19.07f, 72.88f},
      {"Asia/Kathmandu", "Kathmandu", "Nepal", "Asia/Kathmandu", 27.72f, 85.32f},
      {"Asia/Almaty", "Almaty", "Kazakhstan", "Asia/Almaty", 43.24f, 76.89f},
      {"Asia/Tashkent", "Tashkent", "Uzbekistan", "Asia/Tashkent", 41.3f, 69.24f},
      {"Asia/Dubai", "Dubai", "UAE", "Asia/Dubai", 25.2f, 55.27f},
      {"Asia/Riyadh", "Riyadh", "Ả Rập Xê Út", "Asia/Riyadh", 24.71f, 46.68f},
      {"Asia/Jerusalem", "Jerusalem", "Israel", "Asia/Jerusalem", 31.77f, 35.21f},
      {"Europe/Istanbul", "Istanbul", "Thổ Nhĩ Kỳ", "Europe/Istanbul", 41.01f, 28.98f},
      {"Europe/Athens", "Athens", "Hy Lạp", "Europe/Athens", 37.98f, 23.73f},
      {"Europe/Moscow", "Moscow", "Nga", "Europe/Moscow", 55.75f, 37.62f},
      {"Europe/Stockholm", "Stockholm", "Thụy Điển", "Europe/Stockholm", 59.33f, 18.07f},
      {"Europe/Warsaw", "Warsaw", "Ba Lan", "Europe/Warsaw", 52.23f, 21.01f},
      {"Europe/Vienna", "Vienna", "Áo", "Europe/Vienna", 48.21f, 16.37f},
      {"Europe/Rome", "Rome", "Ý", "Europe/Rome", 41.9f, 12.5f},
      {"Europe/Berlin", "Berlin", "Đức", "Europe/Berlin", 52.52f, 13.4f},
      {"Europe/Zurich", "Zurich", "Thụy Sĩ", "Europe/Zurich", 47.37f, 8.54f},
      {"Europe/Amsterdam", "Amsterdam", "Hà Lan", "Europe/Amsterdam", 52.37f, 4.9f},
      {"Europe/Paris", "Paris", "Pháp", "Europe/Paris", 48.85f, 2.35f},
      {"Europe/Madrid", "Madrid", "Tây Ban Nha", "Europe/Madrid", 40.42f, -3.7f},
      {"Europe/Lisbon", "Lisbon", "Bồ Đào Nha", "Europe/Lisbon", 38.72f, -9.14f},
      {"Europe/London", "London", "Anh", "Europe/London", 51.5f, -0.12f},
      {"Europe/Dublin", "Dublin", "Ireland", "Europe/Dublin", 53.35f, -6.26f},
      {"Atlantic/Reykjavik", "Reykjavik", "Iceland", "Atlantic/Reykjavik", 64.15f, -21.94f},
      {"Africa/Cairo", "Cairo", "Ai Cập", "Africa/Cairo", 30.04f, 31.24f},
      {"Africa/Addis_Ababa", "Addis Ababa", "Ethiopia", "Africa/Addis_Ababa", 9.03f, 38.74f},
      {"Africa/Nairobi", "Nairobi", "Kenya", "Africa/Nairobi", -1.29f, 36.82f},
      {"Africa/Johannesburg", "Johannesburg", "Nam Phi", "Africa/Johannesburg", -26.2f, 28.04f},
      {"Africa/Lagos", "Lagos", "Nigeria", "Africa/Lagos", 6.52f, 3.38f},
      {"Africa/Casablanca", "Casablanca", "Ma-rốc", "Africa/Casablanca", 33.57f, -7.59f},
      {"Africa/Dakar", "Dakar", "Senegal", "Africa/Dakar", 14.72f, -17.47f},
      {"America/New_York", "New York", "Hoa Kỳ", "America/New_York", 40.71f, -74.0f},
      {"America/Toronto", "Toronto", "Canada", "America/Toronto", 43.65f, -79.38f},
      {"America/Chicago", "Chicago", "Hoa Kỳ", "America/Chicago", 41.88f, -87.63f},
      {"America/Mexico_City", "Mexico City", "Mexico", "America/Mexico_City", 19.43f, -99.13f},
      {"America/Denver", "Denver", "Hoa Kỳ", "America/Denver", 39.74f, -104.99f},
      {"America/Phoenix", "Phoenix", "Hoa Kỳ", "America/Phoenix", 33.45f, -112.07f},
      {"America/Los_Angeles", "Los Angeles", "Hoa Kỳ", "America/Los_Angeles", 34.05f, -118.24f},
      {"America/Vancouver", "Vancouver", "Canada", "America/Vancouver", 49.28f, -123.12f},
      {"America/Anchorage", "Anchorage", "Hoa Kỳ", "America/Anchorage", 61.22f, -149.9f},
      {"Pacific/Honolulu", "Honolulu", "Hawaii", "Pacific/Honolulu", 21.3f, -157.86f},
      {"America/Bogota", "Bogotá", "Colombia", "America/Bogota", 4.71f, -74.07f},
      {"America/Lima", "Lima", "Peru", "America/Lima", -12.05f, -77.04f},
      {"America/Santiago", "Santiago", "Chile", "America/Santiago", -33.45f, -70.67f},
      {"America/Argentina/Buenos_Aires", "Buenos Aires", "Argentina", "America/Argentina/Buenos_Aires", -34.6f, -58.38f},
      {"America/Sao_Paulo", "São Paulo", "Brazil", "America/Sao_Paulo", -23.55f, -46.63f},
      {"Australia/Perth", "Perth", "Úc", "Australia/Perth", -31.95f, 115.86f},
      {"Australia/Sydney", "Sydney", "Úc", "Australia/Sydney", -33.87f, 151.21f},
      {"Australia/Melbourne", "Melbourne", "Úc", "Australia/Melbourne", -37.81f, 144.96f},
      {"Pacific/Auckland", "Auckland", "New Zealand", "Pacific/Auckland", -36.85f, 174.76f},
      {"Pacific/Fiji", "Suva", "Fiji", "Pacific/Fiji", -18.14f, 178.44f},
  };
  return kCatalog;
}

const std::vector<WeatherLocation>& getPresetWeatherCities() {
  static const std::vector<WeatherLocation> kPresets = {
      {"TP. Hồ Chí Minh", "Việt Nam", 10.8231, 106.6297},
      {"Hà Nội", "Việt Nam", 21.0285, 105.8542},
      {"Đà Nẵng", "Việt Nam", 16.0544, 108.2022},
      {"Tokyo", "Nhật Bản", 35.6762, 139.6503},
      {"Seoul", "Hàn Quốc", 37.5665, 126.9780},
      {"New York", "Hoa Kỳ", 40.7128, -74.0060},
  };
  return kPresets;
}

std::string toKey(AppMode m) {
  static const char* k[] = {"clock", "calendar", "stopwatch", "timer", "alarms", "world"};
  int i = static_cast<int>(m);
  return (i >= 0 && i < 6) ? k[i] : "clock";
}

std::string toKey(ClockStyle s) {
  const auto& opts = getClockStyleOptions();
  int i = static_cast<int>(s);
  return (i >= 0 && i < static_cast<int>(opts.size())) ? opts[i].key : "digital";
}

std::string toKey(BackdropStyle b) {
  const auto& opts = getBackdropStyleOptions();
  int i = static_cast<int>(b);
  return (i >= 0 && i < static_cast<int>(opts.size())) ? opts[i].key : "grid";
}

std::string toKey(NeonPalette p) {
  const auto& all = getPaletteThemes();
  int i = static_cast<int>(p);
  return (i >= 0 && i < static_cast<int>(all.size())) ? all[i].key : "outrun";
}

std::string toKey(AlarmSoundId s) {
  const auto& opts = getAlarmSoundOptions();
  int i = static_cast<int>(s);
  return (i >= 0 && i < static_cast<int>(opts.size())) ? opts[i].key : "outrun";
}

std::string toKey(HudVisibilityMode h) {
  if (h == HudVisibilityMode::Always) return "always";
  if (h == HudVisibilityMode::Hidden) return "hidden";
  return "auto";
}

ClockStyle clockStyleFromKey(const std::string& k) {
  for (const auto& o : getClockStyleOptions()) {
    if (o.key == k) return o.id;
  }
  return ClockStyle::Digital;
}

BackdropStyle backdropStyleFromKey(const std::string& k) {
  for (const auto& o : getBackdropStyleOptions()) {
    if (o.key == k) return o.id;
  }
  return BackdropStyle::Grid;
}

NeonPalette paletteFromKey(const std::string& k) {
  for (const auto& p : getPaletteThemes()) {
    if (p.key == k) return p.id;
  }
  return NeonPalette::Outrun;
}

AlarmSoundId alarmSoundFromKey(const std::string& k) {
  for (const auto& s : getAlarmSoundOptions()) {
    if (s.key == k) return s.id;
  }
  return AlarmSoundId::Outrun;
}

HudVisibilityMode hudModeFromKey(const std::string& k) {
  if (k == "always") return HudVisibilityMode::Always;
  if (k == "hidden") return HudVisibilityMode::Hidden;
  return HudVisibilityMode::Auto;
}

void SmoothTheme::reset(NeonPalette target) {
  target_ = target;
  start_ = getPaletteTheme(target);
  current_ = start_;
  elapsed_ = 1.0f;
  duration_ = 1.0f;
  initialized_ = true;
}

void SmoothTheme::update(NeonPalette target, float durationSec, float dtSec) {
  if (!initialized_) {
    reset(target);
    return;
  }
  if (target != target_) {
    start_ = current_;
    target_ = target;
    duration_ = std::max(0.05f, durationSec);
    elapsed_ = 0.0f;
  }

  const PaletteTheme& endTheme = getPaletteTheme(target_);
  if (elapsed_ >= duration_) {
    current_ = endTheme;
    return;
  }

  elapsed_ = std::min(duration_, elapsed_ + std::max(0.0f, dtSec));
  float raw = elapsed_ / duration_;
  // Smooth ease-in-out cosine matching smoothTheme.tsx
  float eased = -(std::cos(3.14159265358979f * raw) - 1.0f) * 0.5f;

  current_.id = endTheme.id;
  current_.key = endTheme.key;
  current_.name = endTheme.name;
  current_.primary = lerpColor(start_.primary, endTheme.primary, eased);
  current_.secondary = lerpColor(start_.secondary, endTheme.secondary, eased);
  current_.accent = lerpColor(start_.accent, endTheme.accent, eased);
  current_.gridColor = lerpColor(start_.gridColor, endTheme.gridColor, eased);
  current_.skyTop = lerpColor(start_.skyTop, endTheme.skyTop, eased);
  current_.skyMid = lerpColor(start_.skyMid, endTheme.skyMid, eased);
  current_.skyHorizon = lerpColor(start_.skyHorizon, endTheme.skyHorizon, eased);
}

} // namespace neon85
