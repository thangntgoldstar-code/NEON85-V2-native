#include "ui_common.hpp"
#include "icons.hpp"
#include "storage.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace neon85 {

namespace {

const char* kForecastWeekdays[7] = {"CN", "Thứ 2", "Thứ 3", "Thứ 4", "Thứ 5", "Thứ 6", "Thứ 7"};

std::string toLowerAscii(std::string s) {
  for (char& c : s) {
    c = char(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

bool containsIgnoreCase(const std::string& hay, const std::string& needle) {
  if (needle.empty()) return true;
  return toLowerAscii(hay).find(toLowerAscii(needle)) != std::string::npos;
}

std::vector<CatalogCity> getFilteredCatalog(const AppRuntime& app) {
  std::vector<CatalogCity> out;
  const auto& cat = getCatalogTimezones();
  for (const auto& c : cat) {
    bool already = false;
    for (const auto& added : app.worldCities) {
      if (added.timezone == c.timezone) { already = true; break; }
    }
    if (already) continue;
    if (containsIgnoreCase(c.name, app.worldSearchQuery) ||
        containsIgnoreCase(c.country, app.worldSearchQuery) ||
        containsIgnoreCase(c.timezone, app.worldSearchQuery)) {
      out.push_back(c);
    }
  }
  return out;
}

void addCatalogCity(AppRuntime& app, const CatalogCity& c) {
  for (const auto& existing : app.worldCities) {
    if (existing.timezone == c.timezone) return;
  }
  if (app.settings.buttonSound) app.audio.playUiTick();
  app.worldCities.push_back({c.id, c.name, c.country, c.timezone});
  saveWorldCities(app.appDir, app.worldCities);
  app.worldSearchOpen = false;
  app.worldSearchQuery.clear();
  app.worldMapOpen = false;
}

void openWorldMap(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  const auto& cat = getCatalogTimezones();
  app.selectedMapCityIdx = 0;
  for (size_t i = 0; i < cat.size(); ++i) {
    bool added = false;
    for (const auto& c : app.worldCities) {
      if (c.timezone == cat[i].timezone) { added = true; break; }
    }
    if (!added) {
      app.selectedMapCityIdx = int(i);
      break;
    }
  }
  app.worldMapOpen = true;
}

void jumpWorldMapCity(AppRuntime& app, X55Button dir) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  const auto& cat = getCatalogTimezones();
  if (cat.empty()) return;
  int curIdx = std::max(0, std::min(int(cat.size()) - 1, app.selectedMapCityIdx));
  const auto& cur = cat[curIdx];
  auto curP = projectWorldToMap(cur.lng, cur.lat);

  float vx = (dir == X55Button::RIGHT) ? 1.0f : (dir == X55Button::LEFT ? -1.0f : 0.0f);
  float vy = (dir == X55Button::DOWN) ? 1.0f : (dir == X55Button::UP ? -1.0f : 0.0f);

  int bestIdx = -1;
  float bestScore = 1e9f;
  for (size_t i = 0; i < cat.size(); ++i) {
    if (int(i) == curIdx) continue;
    auto p = projectWorldToMap(cat[i].lng, cat[i].lat);
    float dx = p.first - curP.first;
    float dy = p.second - curP.second;
    float dot = dx * vx + dy * vy;
    if (dot > 10.0f) {
      float perp = std::fabs(dx * vy - dy * vx);
      float score = dot + perp * 2.1f;
      if (score < bestScore) {
        bestScore = score;
        bestIdx = int(i);
      }
    }
  }

  if (bestIdx < 0) {
    float extremeVal = (dir == X55Button::RIGHT || dir == X55Button::DOWN) ? 1e9f : -1e9f;
    for (size_t i = 0; i < cat.size(); ++i) {
      if (int(i) == curIdx) continue;
      auto p = projectWorldToMap(cat[i].lng, cat[i].lat);
      if (dir == X55Button::RIGHT && p.first < extremeVal) { extremeVal = p.first; bestIdx = int(i); }
      else if (dir == X55Button::LEFT && p.first > extremeVal) { extremeVal = p.first; bestIdx = int(i); }
      else if (dir == X55Button::DOWN && p.second < extremeVal) { extremeVal = p.second; bestIdx = int(i); }
      else if (dir == X55Button::UP && p.second > extremeVal) { extremeVal = p.second; bestIdx = int(i); }
    }
  }

  if (bestIdx >= 0) app.selectedMapCityIdx = bestIdx;
}

void drawWeatherKindIcon(NVGcontext* vg, WeatherKind kind, float cx, float cy, float size,
                         const PaletteTheme& theme) {
  IconId icon = IconId::CloudSun;
  ColorRGBA col = {1.0f, 0.90f, 0.55f, 1.0f};
  switch (kind) {
    case WeatherKind::Clear:
      icon = IconId::Sun;
      col = hexColor("#fcd34d");
      break;
    case WeatherKind::Partly:
      icon = IconId::CloudSun;
      col = hexColor("#fde68a");
      break;
    case WeatherKind::Rain:
      icon = IconId::CloudRain;
      col = hexColor("#67e8f9");
      break;
    case WeatherKind::Storm:
      icon = IconId::CloudLightning;
      col = hexColor("#f0abfc");
      break;
    case WeatherKind::Snow:
      icon = IconId::Snowflake;
      col = hexColor("#bae6fd");
      break;
    case WeatherKind::Fog:
      icon = IconId::CloudFog;
      col = hexColor("#c7d2fe");
      break;
    case WeatherKind::Cloudy:
    default:
      icon = IconId::Cloud;
      col = hexColor("#c7d2fe");
      break;
  }
  drawIcon(vg, icon, cx, cy, size, col);
  (void)theme;
}

std::pair<std::string, std::string> formatForecastDate(const std::string& dateStr, int idx) {
  int y = 0, m = 0, d = 0;
  if (std::sscanf(dateStr.c_str(), "%d-%d-%d", &y, &m, &d) != 3) {
    return {dateStr, ""};
  }
  static const int kT[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  int yy = y - (m < 3 ? 1 : 0);
  int dow = (yy + yy / 4 - yy / 100 + yy / 400 + kT[std::max(0, std::min(11, m - 1))] + d) % 7;
  std::string dayLbl = (idx == 0) ? "Hôm nay" : kForecastWeekdays[dow];
  char dBuf[16];
  std::snprintf(dBuf, sizeof(dBuf), "%02d/%02d", d, m);
  return {dayLbl, dBuf};
}

void useGeoFallbackLocation(AppRuntime& app) {
  // On ROCKNIX handheld without browser geolocation API, select default/saved city and refresh
  const auto& presets = getPresetWeatherCities();
  if (!presets.empty() && app.weatherLoc.name.empty()) {
    app.weatherLoc = presets[0];
  }
  saveWeatherLocation(app.appDir, app.weatherLoc);
  app.weather.requestWeather(app.weatherLoc);
}

} // namespace

// =============================================================================
// WORLD CLOCK VIEW (LIST + INTERACTIVE DOTTED MAP + SEARCH MODAL)
// =============================================================================

void renderWorldClockView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot) {
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();
  const auto& cat = getCatalogTimezones();

  if (app.worldCities.empty()) app.focusedWorldCityIdx = 0;
  else if (app.focusedWorldCityIdx >= int(app.worldCities.size())) {
    app.focusedWorldCityIdx = int(app.worldCities.size()) - 1;
  }

  float mapP = std::max(0.0f, std::min(1.0f, app.worldMapAnim));
  float mapE = mapP < 0.5f ? 4.0f * mapP * mapP * mapP : 1.0f - std::pow(-2.0f * mapP + 2.0f, 3.0f) * 0.5f;

  if (mapE < 0.995f) {
    nvgSave(vg);
    nvgTranslate(vg, -mapE * float(SCREEN_W), 0.0f);
    nvgGlobalAlpha(vg, 1.0f - mapE);
    // --- LIST VIEW ---
    const float maxW = 1152.0f;
    const float x0 = (float(SCREEN_W) - maxW) * 0.5f;
    const float hdrTop = top + 18.0f;

    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 28.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, x0, hdrTop, "Giờ quốc tế", nullptr);

    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.5f);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.78f));
    nvgText(vg, x0, hdrTop + 34.0f, "Theo dõi đồng thời nhiều múi giờ tùy chỉnh", nullptr);

    // Add timezone button (opens World Map)
    float addW = 186.0f, addH = 46.0f;
    float addX = x0 + maxW - addW;
    float addY = hdrTop + 4.0f;
    drawGlassButton(vg, gfx, addX, addY, addW, addH, 12.0f, theme,
                    true, false, false, false, app.settings.ecoMode);
    drawIcon(vg, IconId::Plus, addX + 24.0f, addY + addH * 0.5f, 16.0f, {1, 1, 1, 0.96f});
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 14.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, addX + 38.0f, addY + addH * 0.5f, "Thêm múi giờ", nullptr);
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 10.5f);
    nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.78f));
    nvgText(vg, addX + addW - 30.0f, addY + addH * 0.5f, "[X]", nullptr);
    pushClick(app, addX, addY, addW, addH, [&app]() { openWorldMap(app); });

    const float listTop = hdrTop + 76.0f;
    const float listH = std::min(394.0f, bot - listTop - 12.0f);

    if (app.worldCities.empty()) {
      gfx.drawFrostedPanel(vg, x0, listTop, maxW, 240.0f, 16.0f,
                           {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f},
                           {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f},
                           1.0f, 0.08f);
      drawIcon(vg, IconId::Globe, x0 + maxW * 0.5f, listTop + 88.0f, 40.0f, theme.accent.withAlpha(0.75f));
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 18.0f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGBAf(0.90f, 0.93f, 1.0f, 0.95f));
      nvgText(vg, x0 + maxW * 0.5f, listTop + 140.0f, "Chưa có múi giờ quốc tế nào", nullptr);
    } else {
      const float gap = 16.0f;
      const float cardW = (maxW - gap * 2.0f) / 3.0f;
      const float cardH = 148.0f;
      int rows = (int(app.worldCities.size()) + 2) / 3;
      float maxScroll = std::max(0.0f, float(rows) * (cardH + gap) - listH);
      app.worldListScrollY = std::max(0.0f, std::min(maxScroll, app.worldListScrollY));

      nvgSave(vg);
      nvgIntersectScissor(vg, x0 - 4.0f, listTop - 4.0f, maxW + 8.0f, listH + 8.0f);

      for (size_t i = 0; i < app.worldCities.size(); ++i) {
        const auto& city = app.worldCities[i];
        int col = int(i) % 3, row = int(i) / 3;
        float cx = x0 + col * (cardW + gap);
        float cy = listTop + float(row) * (cardH + gap) - app.worldListScrollY;
        if (cy + cardH < listTop - 8.0f || cy > listTop + listH + 8.0f) continue;

        CityTimeDisplay info = computeCityTime(app.clockTime, city.timezone, app.settings.is24Hour);
        bool isFocused = (int(i) == app.focusedWorldCityIdx);

        gfx.drawFrostedPanel(vg, cx, cy, cardW, cardH, 16.0f,
                             {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f},
                             isFocused ? theme.accent.withAlpha(0.82f)
                                       : ColorRGBA{165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f},
                             isFocused ? 1.4f : 1.0f, 0.08f,
                             (!app.settings.ecoMode && isFocused) ? theme.accent.withAlpha(0.20f) : ColorRGBA{0, 0, 0, 0},
                             18.0f);

        drawIcon(vg, info.isDay ? IconId::Sun : IconId::Moon, cx + 28.0f, cy + 29.0f, 18.0f,
                 info.isDay ? hexColor("#fcd34d") : theme.accent);

        nvgFontFaceId(vg, f.jakartaSemi);
        nvgFontSize(vg, 17.5f);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColor(vg, nvgRGB(255, 255, 255));
        drawTruncatedText(vg, cx + 44.0f, cy + 29.0f, cardW - 96.0f, city.name.c_str());

        std::string meta = city.country + " · " + info.offsetText;
        nvgFontFaceId(vg, f.jakartaMedium);
        nvgFontSize(vg, 12.0f);
        nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.78f));
        drawTruncatedText(vg, cx + 20.0f, cy + 54.0f, cardW - 60.0f, meta.c_str());

        // Trash button
        float delX = cx + cardW - 44.0f, delY = cy + 14.0f;
        drawIcon(vg, IconId::Trash, delX + 16.0f, delY + 16.0f, 15.0f, {0.72f, 0.78f, 0.98f, 0.60f});

        // Bottom Big Time + Date
        nvgFontFaceId(vg, f.orbitronExtra);
        nvgFontSize(vg, 40.0f);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
        nvgFillColor(vg, nvgRGB(255, 255, 255));
        nvgText(vg, cx + 20.0f, cy + cardH - 22.0f, info.timeStr.c_str(), nullptr);

        if (!info.period.empty()) {
          float tw = nvgTextBounds(vg, 0, 0, info.timeStr.c_str(), nullptr, nullptr);
          nvgFontFaceId(vg, f.orbitronBold);
          nvgFontSize(vg, 13.5f);
          nvgFillColor(vg, theme.primary.toNvg(1.0f));
          nvgText(vg, cx + 26.0f + tw, cy + cardH - 22.0f, info.period.c_str(), nullptr);
        }

        nvgFontFaceId(vg, f.jakartaMedium);
        nvgFontSize(vg, 13.0f);
        nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE);
        nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.82f));
        nvgText(vg, cx + cardW - 20.0f, cy + cardH - 22.0f, info.dateLabel.c_str(), nullptr);

        int idx = int(i);
        std::string cId = city.id;
        pushClick(app, cx, cy, cardW, cardH, [&app, idx]() { app.focusedWorldCityIdx = idx; });
        pushClick(app, delX, delY, 32.0f, 32.0f, [&app, cId]() {
          if (app.settings.buttonSound) app.audio.playUiTick();
          app.worldCities.erase(std::remove_if(app.worldCities.begin(), app.worldCities.end(),
                                               [&](const WorldCity& c) { return c.id == cId; }),
                                app.worldCities.end());
          saveWorldCities(app.appDir, app.worldCities);
        });
      }

      nvgRestore(vg);
    }
    nvgRestore(vg);
  }
  if (mapE > 0.005f) {
    nvgSave(vg);
    nvgTranslate(vg, (1.0f - mapE) * float(SCREEN_W), 0.0f);
    nvgGlobalAlpha(vg, mapE);
    // --- FULLSCREEN BORDERLESS DOTTED WORLD MAP ---
    const float barY = top + 6.0f;

    // Top left: Back to World Clock list
    float backW = 148.0f, backH = 38.0f;
    float backX = 20.0f;
    drawGlassButton(vg, gfx, backX, barY, backW, backH, 11.0f, theme,
                    false, false, false, false, app.settings.ecoMode);
    drawIcon(vg, IconId::ChevronLeft, backX + 18.0f, barY + backH * 0.5f, 15.0f, theme.primary);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, backX + 30.0f, barY + backH * 0.5f, "Giờ quốc tế", nullptr);
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 10.0f);
    nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.65f));
    nvgText(vg, backX + backW - 26.0f, barY + backH * 0.5f, "[B]", nullptr);
    pushClick(app, backX, barY, backW, backH, [&app]() {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.worldMapOpen = false;
    });

    // Top right: Search city button
    float srchW = 160.0f;
    float srchX = float(SCREEN_W) - 20.0f - srchW;
    drawGlassButton(vg, gfx, srchX, barY, srchW, backH, 11.0f, theme,
                    false, false, false, false, app.settings.ecoMode);
    drawIcon(vg, IconId::Search, srchX + 20.0f, barY + backH * 0.5f, 15.0f, theme.accent);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, srchX + 34.0f, barY + backH * 0.5f, "Tìm thành phố", nullptr);
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 10.0f);
    nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.65f));
    nvgText(vg, srchX + srchW - 26.0f, barY + backH * 0.5f, "[X]", nullptr);
    pushClick(app, srchX, barY, srchW, backH, [&app]() {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.worldSearchOpen = true;
    });

    // Map Viewport (90% centered between top+24 and bot-74)
    const float mapAreaW = float(SCREEN_W) * 0.88f;
    const float mapAreaH = (bot - 76.0f) - (top + 24.0f);
    const float mapAreaX = (float(SCREEN_W) - mapAreaW) * 0.5f;
    const float mapAreaY = top + 24.0f;

    const float vx = 22.0f, vy = 14.0f, vw = 965.0f, vh = 415.0f;
    float scale = std::min(mapAreaW / vw, mapAreaH / vh);
    float ox = mapAreaX + (mapAreaW - vw * scale) * 0.5f;
    float oy = mapAreaY + (mapAreaH - vh * scale) * 0.5f;
    auto toScreen = [&](float mx, float my) -> std::pair<float, float> {
      return {ox + (mx - vx) * scale, oy + (my - vy) * scale};
    };

    // Continent dot-matrix
    nvgBeginPath(vg);
    for (const auto& pt : app.worldMapDots) {
      auto sp = toScreen(pt.x, pt.y);
      nvgCircle(vg, sp.first, sp.second, 1.95f * scale);
    }
    nvgFillColor(vg, theme.secondary.toNvg(0.35f));
    nvgFill(vg);

    int selIdx = std::max(0, std::min(int(cat.size()) - 1, app.selectedMapCityIdx));
    const auto& selCity = cat[selIdx];
    auto selMapP = projectWorldToMap(selCity.lng, selCity.lat);
    auto selScrP = toScreen(selMapP.first, selMapP.second);

    // Dashed radar crosshair guides
    nvgBeginPath(vg);
    for (float y = oy; y < oy + vh * scale; y += 10.0f * scale) {
      nvgMoveTo(vg, selScrP.first, y);
      nvgLineTo(vg, selScrP.first, std::min(oy + vh * scale, y + 4.0f * scale));
    }
    for (float x = ox; x < ox + vw * scale; x += 10.0f * scale) {
      nvgMoveTo(vg, x, selScrP.second);
      nvgLineTo(vg, std::min(ox + vw * scale, x + 4.0f * scale), selScrP.second);
    }
    nvgStrokeWidth(vg, 1.0f);
    nvgStrokeColor(vg, theme.accent.toNvg(0.22f));
    nvgStroke(vg);

    // Radial Halo for Selected City
    float auraR = 34.0f * scale;
    NVGpaint aura = nvgRadialGradient(vg, selScrP.first, selScrP.second, 0.0f, auraR,
                                      theme.primary.toNvg(0.75f), theme.primary.toNvg(0.0f));
    nvgBeginPath(vg);
    nvgCircle(vg, selScrP.first, selScrP.second, auraR);
    nvgFillPaint(vg, aura);
    nvgFill(vg);

    // City Beacons
    float pingPhase = std::fmod(float(app.steadyMs) * 0.0011f, 1.0f);
    for (size_t i = 0; i < cat.size(); ++i) {
      const auto& c = cat[i];
      auto mp = projectWorldToMap(c.lng, c.lat);
      auto sp = toScreen(mp.first, mp.second);
      bool isSel = (int(i) == selIdx);
      bool isAdded = false;
      for (const auto& ac : app.worldCities) {
        if (ac.timezone == c.timezone) { isAdded = true; break; }
      }

      ColorRGBA dotCol = isSel ? ColorRGBA{1, 1, 1, 1}
                               : (isAdded ? hexColor("#34d399") : theme.primary);
      ColorRGBA ringCol = isSel ? theme.primary : theme.accent;

      if (isSel) {
        float pr = (8.0f + 16.0f * pingPhase) * scale;
        nvgBeginPath(vg);
        nvgCircle(vg, sp.first, sp.second, pr);
        nvgStrokeWidth(vg, 2.0f);
        nvgStrokeColor(vg, ringCol.toNvg((1.0f - pingPhase) * 0.88f));
        nvgStroke(vg);
      } else if (!isAdded) {
        nvgBeginPath(vg);
        nvgCircle(vg, sp.first, sp.second, 6.8f * scale);
        nvgStrokeWidth(vg, 1.1f);
        nvgStrokeColor(vg, ringCol.toNvg(0.42f));
        nvgStroke(vg);
      }

      if (!app.settings.ecoMode) {
        nvgBeginPath(vg);
        nvgCircle(vg, sp.first, sp.second, (isSel ? 12.0f : 7.0f) * scale);
        nvgFillColor(vg, dotCol.toNvg(isSel ? 0.35f : 0.22f));
        nvgFill(vg);
      }

      nvgBeginPath(vg);
      nvgCircle(vg, sp.first, sp.second, (isSel ? 6.6f : 3.7f) * scale);
      nvgFillColor(vg, dotCol.toNvg(1.0f));
      nvgFill(vg);
      nvgStrokeWidth(vg, isSel ? 2.4f : 1.2f);
      nvgStrokeColor(vg, ringCol.toNvg(1.0f));
      nvgStroke(vg);

      int cityIdx = int(i);
      pushClick(app, sp.first - 14.0f, sp.second - 14.0f, 28.0f, 28.0f, [&app, cityIdx, isSel, &cat]() {
        if (isSel) {
          addCatalogCity(app, cat[cityIdx]);
        } else {
          if (app.settings.buttonSound) app.audio.playUiTick();
          app.selectedMapCityIdx = cityIdx;
        }
      });
    }

    // Floating City Label Badge near Selected City
    CityTimeDisplay selInfo = computeCityTime(app.clockTime, selCity.timezone, app.settings.is24Hour);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 14.5f);
    float nameW = nvgTextBounds(vg, 0, 0, selCity.name.c_str(), nullptr, nullptr);
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 13.0f);
    float timeW = nvgTextBounds(vg, 0, 0, selInfo.timeStr.c_str(), nullptr, nullptr);
    float badgeW = nameW + timeW + 34.0f;
    float badgeH = 30.0f;
    bool placeBelow = (selScrP.second < mapAreaY + 54.0f);
    float badgeX = std::max(40.0f, std::min(float(SCREEN_W) - badgeW - 40.0f, selScrP.first - badgeW * 0.5f));
    float badgeY = placeBelow ? (selScrP.second + 16.0f) : (selScrP.second - 14.0f - badgeH);

    gfx.drawFrostedPanel(vg, badgeX, badgeY, badgeW, badgeH, 10.0f,
                         {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.42f},
                         theme.primary.withAlpha(0.45f), 1.0f, 0.12f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 14.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, badgeX + 12.0f, badgeY + badgeH * 0.5f, selCity.name.c_str(), nullptr);
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 13.0f);
    nvgFillColor(vg, theme.primary.toNvg(1.0f));
    nvgText(vg, badgeX + 20.0f + nameW, badgeY + badgeH * 0.5f, selInfo.timeStr.c_str(), nullptr);

    // Bottom Compact Action Pill
    const float pillW = 672.0f, pillH = 58.0f;
    const float pillX = (float(SCREEN_W) - pillW) * 0.5f;
    const float pillY = bot - pillH - 6.0f;
    gfx.drawFrostedPanel(vg, pillX, pillY, pillW, pillH, 16.0f,
                         {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.36f},
                         {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.24f},
                         1.0f, 0.08f);

    gfx.drawFrostedPanel(vg, pillX + 14.0f, pillY + 11.0f, 36.0f, 36.0f, 10.0f,
                         theme.primary.withAlpha(0.14f), theme.primary.withAlpha(0.42f), 1.0f, 0.04f);
    drawIcon(vg, IconId::MapPin, pillX + 32.0f, pillY + 29.0f, 16.0f, theme.primary);

    std::string pillTitle = selCity.name + " · " + selCity.country;
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 15.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    drawTruncatedText(vg, pillX + 60.0f, pillY + 10.0f, 280.0f, pillTitle.c_str());

    std::string pillSub = selInfo.offsetText + " · " + selInfo.dateLabel;
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 12.0f);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.80f));
    drawTruncatedText(vg, pillX + 60.0f, pillY + 32.0f, 280.0f, pillSub.c_str());

    bool selAdded = false;
    for (const auto& ac : app.worldCities) {
      if (ac.timezone == selCity.timezone) { selAdded = true; break; }
    }
    float addCityW = selAdded ? 118.0f : 178.0f;
    float addCityH = 40.0f;
    float addCityX = pillX + pillW - 14.0f - addCityW;
    float addCityY = pillY + (pillH - addCityH) * 0.5f;

    // Big time before button
    nvgFontFaceId(vg, f.orbitronExtra);
    nvgFontSize(vg, 26.0f);
    nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    float tRight = addCityX - (selInfo.period.empty() ? 16.0f : 44.0f);
    nvgText(vg, tRight, pillY + pillH * 0.5f, selInfo.timeStr.c_str(), nullptr);
    if (!selInfo.period.empty()) {
      nvgFontFaceId(vg, f.orbitronBold);
      nvgFontSize(vg, 12.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, theme.primary.toNvg(1.0f));
      nvgText(vg, tRight + 5.0f, pillY + pillH * 0.5f + 2.0f, selInfo.period.c_str(), nullptr);
    }

    if (selAdded) {
      gfx.drawFrostedPanel(vg, addCityX, addCityY, addCityW, addCityH, 11.0f,
                           {16.0f / 255.0f, 185.0f / 255.0f, 129.0f / 255.0f, 0.22f},
                           {52.0f / 255.0f, 211.0f / 255.0f, 153.0f / 255.0f, 0.45f}, 1.0f, 0.05f);
      drawIcon(vg, IconId::Check, addCityX + 20.0f, addCityY + addCityH * 0.5f, 15.0f, hexColor("#a7f3d0"));
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 13.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, hexColor("#a7f3d0").toNvg(1.0f));
      nvgText(vg, addCityX + 34.0f, addCityY + addCityH * 0.5f, "Đã thêm", nullptr);
    } else {
      drawGlassButton(vg, gfx, addCityX, addCityY, addCityW, addCityH, 11.0f, theme,
                      true, false, false, false, app.settings.ecoMode);
      drawIcon(vg, IconId::Plus, addCityX + 20.0f, addCityY + addCityH * 0.5f, 15.0f, {1, 1, 1, 0.96f});
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 13.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, addCityX + 32.0f, addCityY + addCityH * 0.5f, "Thêm thành phố", nullptr);
      nvgFontFaceId(vg, f.orbitronBold);
      nvgFontSize(vg, 10.0f);
      nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.78f));
      nvgText(vg, addCityX + addCityW - 26.0f, addCityY + addCityH * 0.5f, "[A]", nullptr);
      pushClick(app, addCityX, addCityY, addCityW, addCityH, [&app, &selCity]() {
        addCatalogCity(app, selCity);
      });
    }
    nvgRestore(vg);
  }

  // --- SEARCH OVERLAY MODAL ---
  if (app.worldSearchOpen) {
    nvgSave(vg);
    nvgResetTransform(vg);

    nvgBeginPath(vg);
    nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
    nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.42f));
    nvgFill(vg);
    pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), [&app]() { app.worldSearchOpen = false; });

    const float mw = 448.0f, mh = 412.0f;
    const float mx = (float(SCREEN_W) - mw) * 0.5f;
    const float my = (float(SCREEN_H) - mh) * 0.5f;

    gfx.drawFrostedPanel(vg, mx, my, mw, mh, 18.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.78f},
                         theme.primary.withAlpha(0.45f), 1.2f, 0.10f);
    pushClick(app, mx, my, mw, mh, []() {});

    drawIcon(vg, IconId::Search, mx + 28.0f, my + 30.0f, 16.0f, theme.primary);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 17.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + 44.0f, my + 30.0f, "Tìm kiếm thành phố / Múi giờ", nullptr);

    drawIcon(vg, IconId::CloseX, mx + mw - 28.0f, my + 30.0f, 18.0f, {0.75f, 0.8f, 1.0f, 0.85f});
    pushClick(app, mx + mw - 46.0f, my + 12.0f, 36.0f, 36.0f, [&app]() { app.worldSearchOpen = false; });

    // Input bar
    float inX = mx + 20.0f, inY = my + 58.0f, inW = mw - 40.0f, inH = 42.0f;
    gfx.drawFrostedPanel(vg, inX, inY, inW, inH, 11.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.42f},
                         !app.worldSearchQuery.empty() ? theme.primary
                                                       : ColorRGBA{0.65f, 0.71f, 0.99f, 0.24f},
                         1.0f, 0.04f);
    drawIcon(vg, IconId::Search, inX + 18.0f, inY + inH * 0.5f, 15.0f, {0.65f, 0.71f, 0.99f, 0.65f});
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    if (app.worldSearchQuery.empty()) {
      nvgFillColor(vg, nvgRGBAf(0.70f, 0.75f, 0.98f, 0.55f));
      nvgText(vg, inX + 36.0f, inY + inH * 0.5f, "Gõ tên thành phố (VD: Tokyo, London...)", nullptr);
    } else {
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      std::string shown = app.worldSearchQuery + ((app.steadyMs / 500) % 2 == 0 ? "|" : "");
      drawTruncatedText(vg, inX + 36.0f, inY + inH * 0.5f, inW - 48.0f, shown.c_str());
    }

    auto filtered = getFilteredCatalog(app);
    if (filtered.empty()) app.worldSearchFocusIdx = 0;
    else if (app.worldSearchFocusIdx >= int(filtered.size())) {
      app.worldSearchFocusIdx = int(filtered.size()) - 1;
    }

    float listY = inY + inH + 14.0f;
    float listH = mh - (listY - my) - 18.0f;
    float itemH = 54.0f;
    float maxScroll = std::max(0.0f, float(filtered.size()) * (itemH + 6.0f) - listH);
    app.worldSearchScrollY = std::max(0.0f, std::min(maxScroll, app.worldSearchScrollY));

    nvgSave(vg);
    nvgIntersectScissor(vg, inX - 2.0f, listY - 2.0f, inW + 4.0f, listH + 4.0f);
    if (filtered.empty()) {
      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 14.0f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGBAf(0.75f, 0.80f, 0.98f, 0.72f));
      nvgText(vg, mx + mw * 0.5f, listY + listH * 0.45f, "Không tìm thấy thành phố phù hợp", nullptr);
    } else {
      for (size_t i = 0; i < filtered.size(); ++i) {
        const auto& item = filtered[i];
        float iy = listY + float(i) * (itemH + 6.0f) - app.worldSearchScrollY;
        if (iy + itemH < listY || iy > listY + listH) continue;
        bool focused = (int(i) == app.worldSearchFocusIdx);
        CityTimeDisplay pv = computeCityTime(app.clockTime, item.timezone, app.settings.is24Hour);

        gfx.drawFrostedPanel(vg, inX, iy, inW, itemH, 11.0f,
                             focused ? theme.primary.withAlpha(0.16f)
                                     : ColorRGBA{11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.34f},
                             focused ? theme.accent.withAlpha(0.82f)
                                     : ColorRGBA{0.65f, 0.71f, 0.99f, 0.20f},
                             focused ? 1.3f : 1.0f, 0.05f);

        nvgFontFaceId(vg, f.jakartaSemi);
        nvgFontSize(vg, 14.0f);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
        nvgFillColor(vg, nvgRGB(255, 255, 255));
        nvgText(vg, inX + 14.0f, iy + 9.0f, item.name.c_str(), nullptr);

        nvgFontFaceId(vg, f.jakartaMedium);
        nvgFontSize(vg, 11.5f);
        nvgFillColor(vg, nvgRGBAf(0.75f, 0.80f, 0.98f, 0.72f));
        nvgText(vg, inX + 14.0f, iy + 29.0f, item.country.c_str(), nullptr);

        std::string pvStr = pv.timeStr + (pv.period.empty() ? "" : (" " + pv.period));
        nvgFontFaceId(vg, f.orbitronBold);
        nvgFontSize(vg, 14.0f);
        nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        nvgFillColor(vg, theme.primary.toNvg(1.0f));
        nvgText(vg, inX + inW - 14.0f, iy + itemH * 0.5f, pvStr.c_str(), nullptr);

        pushClick(app, inX, iy, inW, itemH, [&app, item]() { addCatalogCity(app, item); });
      }
    }
    nvgRestore(vg);
    nvgRestore(vg);
  }
}

bool handleWorldX55(AppRuntime& app, X55Button btn) {
  if (app.worldSearchOpen) {
    if (btn == X55Button::B || btn == X55Button::START) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.worldSearchOpen = false;
      return true;
    }
    if (btn == X55Button::SELECT) return false;
    auto filtered = getFilteredCatalog(app);
    if (btn == X55Button::UP || btn == X55Button::DOWN) {
      if (!filtered.empty()) {
        if (app.settings.buttonSound) app.audio.playUiTick();
        int delta = (btn == X55Button::UP) ? -1 : 1;
        app.worldSearchFocusIdx = (app.worldSearchFocusIdx + delta + int(filtered.size())) % int(filtered.size());
        float itTop = float(app.worldSearchFocusIdx) * 60.0f;
        if (itTop < app.worldSearchScrollY) app.worldSearchScrollY = itTop;
        else if (itTop + 54.0f > app.worldSearchScrollY + 280.0f) app.worldSearchScrollY = itTop + 54.0f - 280.0f;
      }
      return true;
    }
    if (btn == X55Button::A) {
      if (app.worldSearchFocusIdx >= 0 && app.worldSearchFocusIdx < int(filtered.size())) {
        addCatalogCity(app, filtered[app.worldSearchFocusIdx]);
      }
      return true;
    }
    return true;
  }

  if (app.worldMapOpen) {
    if (btn == X55Button::B) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.worldMapOpen = false;
      return true;
    }
    if (btn == X55Button::X) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.worldSearchOpen = true;
      return true;
    }
    if (btn == X55Button::A) {
      const auto& cat = getCatalogTimezones();
      if (app.selectedMapCityIdx >= 0 && app.selectedMapCityIdx < int(cat.size())) {
        addCatalogCity(app, cat[app.selectedMapCityIdx]);
      }
      return true;
    }
    if (btn == X55Button::UP || btn == X55Button::DOWN || btn == X55Button::LEFT || btn == X55Button::RIGHT) {
      jumpWorldMapCity(app, btn);
      return true;
    }
    return false;
  }

  // List view
  if (btn == X55Button::B) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    switchMode(app, AppMode::Clock);
    return true;
  }
  if (btn == X55Button::X) { openWorldMap(app); return true; }
  if (app.worldCities.empty()) {
    if (btn == X55Button::A) { openWorldMap(app); return true; }
    return false;
  }
  if (btn == X55Button::Y) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.worldCities.erase(app.worldCities.begin() + app.focusedWorldCityIdx);
    saveWorldCities(app.appDir, app.worldCities);
    return true;
  }
  if (btn == X55Button::LEFT || btn == X55Button::RIGHT || btn == X55Button::UP || btn == X55Button::DOWN) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    int n = int(app.worldCities.size());
    int step = (btn == X55Button::LEFT) ? -1 : (btn == X55Button::RIGHT ? 1 : (btn == X55Button::UP ? -3 : 3));
    int next = app.focusedWorldCityIdx + step;
    if (next < 0) next = (app.focusedWorldCityIdx - 1 + n) % n;
    else if (next >= n) next = (app.focusedWorldCityIdx + 1) % n;
    app.focusedWorldCityIdx = next;
    float rTop = float(next / 3) * 164.0f;
    if (rTop < app.worldListScrollY) app.worldListScrollY = rTop;
    else if (rTop + 148.0f > app.worldListScrollY + 390.0f) app.worldListScrollY = rTop + 148.0f - 390.0f;
    return true;
  }
  return false;
}

// =============================================================================
// FULLSCREEN WEATHER VIEW + LOCATION PICKER MODAL
// =============================================================================

void renderWeatherView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot) {
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();

  bool hasData = app.weather.hasWeatherData();
  bool loading = app.weather.isWeatherLoading();
  std::string err = app.weather.weatherError();
  WeatherData wd = app.weather.weatherSnapshot();

  const float maxW = 1024.0f;
  const float x0 = (float(SCREEN_W) - maxW) * 0.5f;
  const float hdrY = top + 10.0f;

  // Top Header: Back button + Location pin + Refresh [Y] + Location [X]
  float backW = 132.0f, btnH = 38.0f;
  drawGlassButton(vg, gfx, x0, hdrY, backW, btnH, 11.0f, theme,
                  false, false, false, false, app.settings.ecoMode);
  drawIcon(vg, IconId::ChevronLeft, x0 + 18.0f, hdrY + btnH * 0.5f, 15.0f, theme.primary);
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 13.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, x0 + 30.0f, hdrY + btnH * 0.5f, "Quay lại", nullptr);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 10.0f);
  nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.65f));
  nvgText(vg, x0 + backW - 26.0f, hdrY + btnH * 0.5f, "[B]", nullptr);
  pushClick(app, x0, hdrY, backW, btnH, [&app]() {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.weatherAnimDir = false;
    app.weatherChangedMs = app.steadyMs;
    app.weatherOpen = false;
  });

  drawIcon(vg, IconId::MapPin, x0 + backW + 22.0f, hdrY + btnH * 0.5f, 16.0f, theme.accent);
  std::string locTitle = hasData ? wd.locationName : app.weatherLoc.name;
  if (!app.weatherLoc.country.empty()) locTitle += " · " + app.weatherLoc.country;
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 18.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  drawTruncatedText(vg, x0 + backW + 38.0f, hdrY + btnH * 0.5f, 440.0f, locTitle.c_str());

  float locBtnW = 116.0f, refBtnW = 128.0f;
  float locBtnX = x0 + maxW - locBtnW;
  float refBtnX = locBtnX - 10.0f - refBtnW;

  drawGlassButton(vg, gfx, refBtnX, hdrY, refBtnW, btnH, 11.0f, theme,
                  false, false, false, false, app.settings.ecoMode);
  drawIcon(vg, IconId::Refresh, refBtnX + 20.0f, hdrY + btnH * 0.5f, 15.0f, {0.88f, 0.91f, 1.0f, 0.95f});
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 12.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, refBtnX + 34.0f, hdrY + btnH * 0.5f, "Cập nhật [Y]", nullptr);
  pushClick(app, refBtnX, hdrY, refBtnW, btnH, [&app]() {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.weather.requestWeather(app.weatherLoc);
  });

  drawGlassButton(vg, gfx, locBtnX, hdrY, locBtnW, btnH, 11.0f, theme,
                  true, false, false, false, app.settings.ecoMode);
  drawIcon(vg, IconId::MapPin, locBtnX + 18.0f, hdrY + btnH * 0.5f, 15.0f, {1, 1, 1, 0.96f});
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 13.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, locBtnX + 32.0f, hdrY + btnH * 0.5f, "Vị trí", nullptr);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 10.0f);
  nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.78f));
  nvgText(vg, locBtnX + locBtnW - 26.0f, hdrY + btnH * 0.5f, "[X]", nullptr);
  pushClick(app, locBtnX, hdrY, locBtnW, btnH, [&app]() {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.weatherLocOpen = true;
    app.weatherLocFocusIdx = 0;
  });

  // --- Center Hero Weather (Completely Transparent over Backdrop) ---
  const float stripH = 192.0f;
  const float heroMidY = hdrY + btnH + ((bot - stripH - 12.0f) - (hdrY + btnH)) * 0.5f;

  if (!err.empty() && !hasData) {
    gfx.drawFrostedPanel(vg, float(SCREEN_W) * 0.5f - 180.0f, heroMidY - 128.0f, 360.0f, 34.0f, 10.0f,
                         {225.0f / 255.0f, 29.0f / 255.0f, 72.0f / 255.0f, 0.22f},
                         {251.0f / 255.0f, 113.0f / 255.0f, 133.0f / 255.0f, 0.35f}, 1.0f, 0.04f);
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 12.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, hexColor("#ffe4e6").toNvg(1.0f));
    nvgText(vg, float(SCREEN_W) * 0.5f, heroMidY - 111.0f, err.c_str(), nullptr);
  }

  WeatherDescription wDesc = hasData ? mapWmoCode(wd.weatherCode) : WeatherDescription{"", WeatherKind::Partly};

  // Large icon + Temp block centered horizontally
  float iconCx = float(SCREEN_W) * 0.5f - 175.0f;
  if (!app.settings.ecoMode) {
    NVGpaint iGlow = nvgRadialGradient(vg, iconCx, heroMidY, 0.0f, 82.0f,
                                       theme.accent.toNvg(0.28f), theme.accent.toNvg(0.0f));
    nvgBeginPath(vg);
    nvgCircle(vg, iconCx, heroMidY, 82.0f);
    nvgFillPaint(vg, iGlow);
    nvgFill(vg);
  }
  if (loading && !hasData) {
    drawIcon(vg, IconId::Refresh, iconCx, heroMidY, 88.0f, theme.primary);
  } else {
    drawWeatherKindIcon(vg, wDesc.kind, iconCx, heroMidY, 116.0f, theme);
  }

  float infoX = float(SCREEN_W) * 0.5f - 78.0f;
  char tempStr[16];
  if (hasData) std::snprintf(tempStr, sizeof(tempStr), "%d°C", wd.temperature);
  else std::snprintf(tempStr, sizeof(tempStr), "--°C");

  nvgFontFaceId(vg, f.orbitronExtra);
  nvgFontSize(vg, 92.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  gfx.drawGlowText(vg, infoX, heroMidY - 22.0f, tempStr,
                   {1, 1, 1, 1}, theme.primary.withAlpha(0.38f), 22.0f,
                   {0.01f, 0.02f, 0.08f, 0.55f}, 12.0f);

  std::string subDesc = hasData ? wDesc.label : (loading ? "Đang cập nhật dữ liệu..." : "Chưa có dữ liệu trực tuyến");
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 22.0f);
  nvgFillColor(vg, theme.primary.toNvg(1.0f));
  nvgText(vg, infoX, heroMidY + 34.0f, subDesc.c_str(), nullptr);

  if (hasData) {
    float detY = heroMidY + 64.0f;
    char feelBuf[64], humBuf[32], windBuf[32];
    std::snprintf(feelBuf, sizeof(feelBuf), "Cảm giác như %d°C  ·", wd.apparentTemperature);
    std::snprintf(humBuf, sizeof(humBuf), "Độ ẩm %d%%  ·", wd.humidity);
    std::snprintf(windBuf, sizeof(windBuf), "Gió %d km/h", wd.windSpeed);

    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.93f, 0.95f, 1.0f, 0.92f));
    nvgText(vg, infoX, detY, feelBuf, nullptr);
    float w1 = nvgTextBounds(vg, 0, 0, feelBuf, nullptr, nullptr);

    drawIcon(vg, IconId::Droplets, infoX + w1 + 16.0f, detY, 15.0f, theme.accent);
    nvgFillColor(vg, nvgRGBAf(0.93f, 0.95f, 1.0f, 0.92f));
    nvgText(vg, infoX + w1 + 28.0f, detY, humBuf, nullptr);
    float w2 = nvgTextBounds(vg, 0, 0, humBuf, nullptr, nullptr);

    drawIcon(vg, IconId::Wind, infoX + w1 + 38.0f + w2, detY, 15.0f, theme.secondary);
    nvgFillColor(vg, nvgRGBAf(0.93f, 0.95f, 1.0f, 0.92f));
    nvgText(vg, infoX + w1 + 50.0f + w2, detY, windBuf, nullptr);
  }

  // --- Bottom 5-Day Forecast Strip ---
  const float stripTop = bot - stripH;
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 12.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.85f));
  nvgText(vg, x0, stripTop, "Dự báo 5 ngày tới", nullptr);

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 11.5f);
  nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.70f));
  nvgText(vg, x0 + maxW, stripTop, "Nhấn [X] hoặc icon Vị trí để đổi thành phố", nullptr);

  const float cardsY = stripTop + 24.0f;
  const float cardsH = bot - cardsY - 8.0f;

  if (hasData && !wd.daily.empty()) {
    int count = std::min(5, int(wd.daily.size()));
    int weekMin = 999, weekMax = -999;
    for (int i = 0; i < count; ++i) {
      weekMin = std::min(weekMin, wd.daily[i].tempMin);
      weekMax = std::max(weekMax, wd.daily[i].tempMax);
    }
    int tempSpan = std::max(1, weekMax - weekMin);

    const float gap = 12.0f;
    const float cw = (maxW - gap * 4.0f) / 5.0f;
    for (int i = 0; i < count; ++i) {
      const auto& d = wd.daily[i];
      float cx = x0 + float(i) * (cw + gap);
      ColorRGBA bg = (i == 0) ? theme.primary.withAlpha(0.11f)
                              : ColorRGBA{10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f};
      ColorRGBA brd = (i == 0) ? theme.primary.withAlpha(0.55f)
                               : ColorRGBA{165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f};
      gfx.drawFrostedPanel(vg, cx, cardsY, cw, cardsH, 16.0f, bg, brd, 1.0f, 0.08f);

      auto [dayLbl, dateLbl] = formatForecastDate(d.date, i);
      WeatherDescription dDesc = mapWmoCode(d.weatherCode);

      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 13.5f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, cx + cw * 0.5f, cardsY + 12.0f, dayLbl.c_str(), nullptr);

      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 11.0f);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
      nvgText(vg, cx + cw * 0.5f, cardsY + 30.0f, dateLbl.c_str(), nullptr);

      drawWeatherKindIcon(vg, dDesc.kind, cx + cw * 0.5f, cardsY + 64.0f, 30.0f, theme);

      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 11.0f);
      nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.85f));
      drawTruncatedText(vg, cx + cw * 0.5f, cardsY + 90.0f, cw - 16.0f, dDesc.label.c_str());

      char minBuf[12], maxBuf[12];
      std::snprintf(minBuf, sizeof(minBuf), "%d°", d.tempMin);
      std::snprintf(maxBuf, sizeof(maxBuf), "%d°", d.tempMax);
      nvgFontFaceId(vg, f.orbitronBold);
      nvgFontSize(vg, 12.5f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.82f));
      nvgText(vg, cx + 14.0f, cardsY + 114.0f, minBuf, nullptr);
      nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, cx + cw - 14.0f, cardsY + 114.0f, maxBuf, nullptr);

      // Temp range progress bar
      float barX = cx + 14.0f, barW = cw - 28.0f, barBaseY = cardsY + 136.0f, barH = 6.0f;
      nvgBeginPath(vg);
      nvgRoundedRect(vg, barX, barBaseY, barW, barH, 3.0f);
      nvgFillColor(vg, nvgRGBAf(0.12f, 0.11f, 0.29f, 0.65f));
      nvgFill(vg);

      float leftPct = std::min(0.86f, float(d.tempMin - weekMin) / float(tempSpan));
      float widthPct = std::max(0.14f, float(d.tempMax - d.tempMin) / float(tempSpan));
      widthPct = std::min(1.0f - leftPct, widthPct);
      float fillX = barX + barW * leftPct;
      float fillW = barW * widthPct;
      NVGpaint tp = nvgLinearGradient(vg, fillX, barBaseY, fillX + fillW, barBaseY,
                                      theme.accent.toNvg(1.0f), theme.primary.toNvg(1.0f));
      nvgBeginPath(vg);
      nvgRoundedRect(vg, fillX, barBaseY, fillW, barH, 3.0f);
      nvgFillPaint(vg, tp);
      nvgFill(vg);
    }
  } else {
    gfx.drawFrostedPanel(vg, x0, cardsY, maxW, 64.0f, 16.0f,
                         {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f},
                         {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f}, 1.0f, 0.06f);
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.80f));
    nvgText(vg, x0 + maxW * 0.5f, cardsY + 32.0f,
            loading ? "Đang tải dự báo 5 ngày..." : "Chưa có dữ liệu dự báo 5 ngày", nullptr);
  }

  // --- LOCATION PICKER MODAL ---
  if (app.weatherLocOpen) {
    nvgSave(vg);
    nvgResetTransform(vg);

    nvgBeginPath(vg);
    nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
    nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.48f));
    nvgFill(vg);
    pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), [&app]() { app.weatherLocOpen = false; });

    const float mw = 448.0f, mh = 434.0f;
    const float mx = (float(SCREEN_W) - mw) * 0.5f;
    const float my = (float(SCREEN_H) - mh) * 0.5f;

    gfx.drawFrostedPanel(vg, mx, my, mw, mh, 18.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.80f},
                         theme.primary.withAlpha(0.45f), 1.2f, 0.12f);
    pushClick(app, mx, my, mw, mh, []() {});

    drawIcon(vg, IconId::MapPin, mx + 28.0f, my + 30.0f, 16.0f, theme.primary);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 17.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + 44.0f, my + 30.0f, "Chọn vị trí thời tiết", nullptr);

    drawIcon(vg, IconId::CloseX, mx + mw - 28.0f, my + 30.0f, 18.0f, {0.75f, 0.8f, 1.0f, 0.85f});
    pushClick(app, mx + mw - 46.0f, my + 12.0f, 36.0f, 36.0f, [&app]() { app.weatherLocOpen = false; });

    // Search row
    float inX = mx + 20.0f, inY = my + 58.0f, sBtnW = 64.0f, inW = mw - 40.0f - sBtnW - 8.0f, inH = 38.0f;
    gfx.drawFrostedPanel(vg, inX, inY, inW, inH, 10.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.48f},
                         {0.65f, 0.71f, 0.99f, 0.24f}, 1.0f, 0.04f);
    drawIcon(vg, IconId::Search, inX + 16.0f, inY + inH * 0.5f, 14.0f, {0.65f, 0.71f, 0.99f, 0.65f});
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    if (app.weatherSearchQuery.empty()) {
      nvgFillColor(vg, nvgRGBAf(0.70f, 0.75f, 0.98f, 0.55f));
      nvgText(vg, inX + 32.0f, inY + inH * 0.5f, "Tìm thành phố (VD: Đà Lạt, Tokyo...)", nullptr);
    } else {
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      std::string shown = app.weatherSearchQuery + ((app.steadyMs / 500) % 2 == 0 ? "|" : "");
      drawTruncatedText(vg, inX + 32.0f, inY + inH * 0.5f, inW - 40.0f, shown.c_str());
    }

    bool srchLoading = app.weather.isSearchLoading();
    float sBtnX = inX + inW + 8.0f;
    gfx.drawFrostedPanel(vg, sBtnX, inY, sBtnW, inH, 10.0f,
                         theme.primary.withAlpha(0.24f), theme.primary.withAlpha(0.60f), 1.0f, 0.06f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 12.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, sBtnX + sBtnW * 0.5f, inY + inH * 0.5f, srchLoading ? "Tìm..." : "Tìm", nullptr);
    pushClick(app, sBtnX, inY, sBtnW, inH, [&app]() {
      if (!app.weatherSearchQuery.empty()) {
        app.weather.requestCitySearch(app.weatherSearchQuery);
        app.weatherLocFocusIdx = 0;
      }
    });

    auto searchRes = app.weather.searchResultsSnapshot();
    const auto& presets = getPresetWeatherCities();
    const auto& cityList = searchRes.empty() ? presets : searchRes;
    int totalItems = 1 + int(cityList.size());
    app.weatherLocFocusIdx = std::max(0, std::min(totalItems - 1, app.weatherLocFocusIdx));

    float listY = inY + inH + 14.0f;
    float listH = mh - (listY - my) - 42.0f;
    float itemH = 44.0f;
    float maxScroll = std::max(0.0f, float(totalItems) * (itemH + 6.0f) - listH);
    app.weatherLocScrollY = std::max(0.0f, std::min(maxScroll, app.weatherLocScrollY));

    nvgSave(vg);
    nvgIntersectScissor(vg, inX - 2.0f, listY - 2.0f, mw - 36.0f, listH + 4.0f);

    // Item 0: Auto / GPS fallback
    {
      float iy = listY - app.weatherLocScrollY;
      bool foc = (app.weatherLocFocusIdx == 0);
      gfx.drawFrostedPanel(vg, inX, iy, mw - 40.0f, itemH, 10.0f,
                           foc ? theme.accent.withAlpha(0.16f)
                               : ColorRGBA{11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.38f},
                           foc ? theme.accent : ColorRGBA{0.65f, 0.71f, 0.99f, 0.22f}, 1.0f, 0.04f);
      drawIcon(vg, IconId::Navigation, inX + 18.0f, iy + itemH * 0.5f, 15.0f, theme.accent);
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 13.5f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, inX + 34.0f, iy + itemH * 0.5f, "Sử dụng định vị GPS hiện tại", nullptr);
      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 11.0f);
      nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGBAf(0.75f, 0.80f, 0.98f, 0.75f));
      nvgText(vg, mx + mw - 34.0f, iy + itemH * 0.5f, "Tự động", nullptr);
      pushClick(app, inX, iy, mw - 40.0f, itemH, [&app]() {
        if (app.settings.buttonSound) app.audio.playUiTick();
        useGeoFallbackLocation(app);
        app.weatherLocOpen = false;
      });
    }

    for (size_t i = 0; i < cityList.size(); ++i) {
      const auto& c = cityList[i];
      float iy = listY + float(i + 1) * (itemH + 6.0f) - app.weatherLocScrollY;
      if (iy + itemH < listY || iy > listY + listH) continue;
      bool foc = (app.weatherLocFocusIdx == int(i) + 1);
      gfx.drawFrostedPanel(vg, inX, iy, mw - 40.0f, itemH, 10.0f,
                           foc ? theme.primary.withAlpha(0.18f)
                               : ColorRGBA{11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.38f},
                           foc ? theme.accent : ColorRGBA{0.65f, 0.71f, 0.99f, 0.20f}, 1.0f, 0.04f);
      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 13.5f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGBAf(0.92f, 0.95f, 1.0f, 0.96f));
      nvgText(vg, inX + 14.0f, iy + itemH * 0.5f, c.name.c_str(), nullptr);
      if (!c.country.empty()) {
        nvgFontSize(vg, 11.5f);
        nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        nvgFillColor(vg, nvgRGBAf(0.75f, 0.80f, 0.98f, 0.70f));
        nvgText(vg, mx + mw - 34.0f, iy + itemH * 0.5f, c.country.c_str(), nullptr);
      }
      pushClick(app, inX, iy, mw - 40.0f, itemH, [&app, c]() {
        if (app.settings.buttonSound) app.audio.playUiTick();
        app.weatherLoc = c;
        saveWeatherLocation(app.appDir, c);
        app.weather.requestWeather(c);
        app.weather.clearSearchResults();
        app.weatherSearchQuery.clear();
        app.weatherLocOpen = false;
      });
    }

    nvgRestore(vg);

    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
    nvgText(vg, mx + 20.0f, my + mh - 20.0f, "↑/↓ chọn vị trí · A xác nhận", nullptr);
    nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
    nvgText(vg, mx + mw - 20.0f, my + mh - 20.0f, "B đóng", nullptr);

    nvgRestore(vg);
  }
}

bool handleWeatherX55(AppRuntime& app, X55Button btn) {
  if (app.weatherLocOpen) {
    auto searchRes = app.weather.searchResultsSnapshot();
    const auto& presets = getPresetWeatherCities();
    const auto& cityList = searchRes.empty() ? presets : searchRes;
    int totalItems = 1 + int(cityList.size());

    if (btn == X55Button::UP) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.weatherLocFocusIdx = (app.weatherLocFocusIdx - 1 + totalItems) % totalItems;
      float itTop = float(app.weatherLocFocusIdx) * 50.0f;
      if (itTop < app.weatherLocScrollY) app.weatherLocScrollY = itTop;
      else if (itTop + 44.0f > app.weatherLocScrollY + 260.0f) app.weatherLocScrollY = itTop + 44.0f - 260.0f;
      return true;
    }
    if (btn == X55Button::DOWN) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.weatherLocFocusIdx = (app.weatherLocFocusIdx + 1) % totalItems;
      float itTop = float(app.weatherLocFocusIdx) * 50.0f;
      if (itTop < app.weatherLocScrollY) app.weatherLocScrollY = itTop;
      else if (itTop + 44.0f > app.weatherLocScrollY + 260.0f) app.weatherLocScrollY = itTop + 44.0f - 260.0f;
      return true;
    }
    if (btn == X55Button::A) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      if (app.weatherLocFocusIdx == 0) {
        useGeoFallbackLocation(app);
        app.weatherLocOpen = false;
      } else {
        int idx = app.weatherLocFocusIdx - 1;
        if (idx >= 0 && idx < int(cityList.size())) {
          app.weatherLoc = cityList[idx];
          saveWeatherLocation(app.appDir, app.weatherLoc);
          app.weather.requestWeather(app.weatherLoc);
          app.weather.clearSearchResults();
          app.weatherSearchQuery.clear();
          app.weatherLocOpen = false;
        }
      }
      return true;
    }
    if (btn == X55Button::B || btn == X55Button::X) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.weatherLocOpen = false;
      return true;
    }
    return true;
  }

  if (btn == X55Button::X) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.weatherLocOpen = true;
    app.weatherLocFocusIdx = 0;
    return true;
  }
  if (btn == X55Button::Y) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.weather.requestWeather(app.weatherLoc);
    return true;
  }
  if (btn == X55Button::B) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.weatherAnimDir = false;
    app.weatherChangedMs = app.steadyMs;
    app.weatherOpen = false;
    return true;
  }
  return false;
}

} // namespace neon85
