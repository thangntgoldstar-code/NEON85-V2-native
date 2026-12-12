#include "ui_common.hpp"
#include "icons.hpp"
#include "storage.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace neon85 {

namespace {

constexpr float kPi = 3.14159265358979323846f;

const char* kCalWeekdaysHdr[7] = {"T2", "T3", "T4", "T5", "T6", "T7", "CN"};
const char* kVnWeekdays[7] = {"Chủ Nhật", "Thứ Hai", "Thứ Ba", "Thứ Tư",
                              "Thứ Năm", "Thứ Sáu", "Thứ Bảy"};

const char* kDayLabels[7] = {"CN", "T2", "T3", "T4", "T5", "T6", "T7"};
const char* kAlarmPresetLabels[6] = {"Thức dậy", "Chào buổi sáng", "Nghỉ ngơi",
                                     "Giờ chơi retro", "Uống nước", "Họp / Việc"};

int daysInMonth(int year, int month1to12) {
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month1to12 == 2) {
    bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    return leap ? 29 : 28;
  }
  return kDays[std::max(0, std::min(11, month1to12 - 1))];
}

// Returns day of week 0=Sunday..6=Saturday using Sakamoto's algorithm
int weekdayFromYmd(int y, int m, int d) {
  static const int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  int yy = y - (m < 3 ? 1 : 0);
  return (yy + yy / 4 - yy / 100 + yy / 400 + t[m - 1] + d) % 7;
}

void shiftYmd(int& y, int& m, int& d, int deltaDays) {
  struct tm t {};
  t.tm_year = y - 1900;
  t.tm_mon = m - 1;
  t.tm_mday = d + deltaDays;
  t.tm_hour = 12;
  mktime(&t);
  y = t.tm_year + 1900;
  m = t.tm_mon + 1;
  d = t.tm_mday;
}

void shiftCalMonth(AppRuntime& app, int delta) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  int totalM = (app.calViewYear * 12 + (app.calViewMonth - 1)) + delta;
  app.calViewYear = totalM / 12;
  app.calViewMonth = (totalM % 12) + 1;
  if (app.calViewMonth <= 0) {
    app.calViewMonth += 12;
    app.calViewYear -= 1;
  }
  int maxD = daysInMonth(app.calViewYear, app.calViewMonth);
  app.calSelYear = app.calViewYear;
  app.calSelMonth = app.calViewMonth;
  app.calSelDay = std::min(app.calSelDay, maxD);
}

void shiftCalYear(AppRuntime& app, int deltaYears) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  int nextYear = std::max(1900, std::min(2199, app.calViewYear + deltaYears));
  app.calViewYear = nextYear;
  int maxD = daysInMonth(nextYear, app.calViewMonth);
  app.calSelYear = nextYear;
  app.calSelMonth = app.calViewMonth;
  app.calSelDay = std::min(app.calSelDay, maxD);
}

void shiftCalSelectedMonth(AppRuntime& app, int deltaMonths) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  int totalM = (app.calViewYear * 12 + (app.calViewMonth - 1)) + deltaMonths;
  int nextYear = totalM / 12;
  int nextMon = (totalM % 12) + 1;
  if (nextMon <= 0) {
    nextMon += 12;
    nextYear -= 1;
  }
  if (nextYear < 1900) {
    nextYear = 1900;
    nextMon = app.calViewMonth;
  } else if (nextYear > 2199) {
    nextYear = 2199;
    nextMon = app.calViewMonth;
  }
  app.calViewYear = nextYear;
  app.calViewMonth = nextMon;
  int maxD = daysInMonth(nextYear, nextMon);
  app.calSelYear = nextYear;
  app.calSelMonth = nextMon;
  app.calSelDay = std::min(app.calSelDay, maxD);
}

void shiftCalDay(AppRuntime& app, int deltaDays) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  shiftYmd(app.calSelYear, app.calSelMonth, app.calSelDay, deltaDays);
  app.calViewYear = app.calSelYear;
  app.calViewMonth = app.calSelMonth;
}

void jumpCalToday(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  app.calSelYear = app.clockTime.localTm.tm_year + 1900;
  app.calSelMonth = app.clockTime.localTm.tm_mon + 1;
  app.calSelDay = app.clockTime.localTm.tm_mday;
  app.calViewYear = app.calSelYear;
  app.calViewMonth = app.calSelMonth;
  app.calViewMode = CalViewMode::Month;
  app.calArrowFocus = false;
}

struct SwFormatted {
  std::string main;
  std::string centis;
  bool hasHours = false;
};

SwFormatted formatSwMs(int64_t ms) {
  int64_t totalCentis = ms / 10;
  int centis = int(totalCentis % 100);
  int64_t totalSecs = totalCentis / 100;
  int secs = int(totalSecs % 60);
  int mins = int((totalSecs / 60) % 60);
  int hrs = int(totalSecs / 3600);
  SwFormatted out;
  out.hasHours = hrs > 0;
  char buf[32];
  if (out.hasHours) {
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", hrs, mins, secs);
  } else {
    std::snprintf(buf, sizeof(buf), "%02d:%02d", mins, secs);
  }
  out.main = buf;
  std::snprintf(buf, sizeof(buf), "%02d", centis);
  out.centis = buf;
  return out;
}

void drawFixedSlotClockString(NVGcontext* vg, float xStart, float yBaseline,
                              float charStep, float colonStep,
                              const std::string& text, NVGcolor col) {
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
  nvgFillColor(vg, col);
  float cx = xStart;
  for (char c : text) {
    float step = (c == ':' || c == '.') ? colonStep : charStep;
    char s[2] = {c, '\0'};
    nvgText(vg, cx + step * 0.5f, yBaseline, s, nullptr);
    cx += step;
  }
}

float measureFixedSlotWidth(const std::string& text, float charStep, float colonStep) {
  float w = 0.0f;
  for (char c : text) {
    w += (c == ':' || c == '.') ? colonStep : charStep;
  }
  return w;
}

void adjustAlarmModalTime(AppRuntime& app, bool isHour, int delta) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  if (isHour) {
    app.alarmHourInput = (app.alarmHourInput + delta + 24) % 24;
  } else {
    app.alarmMinInput = (app.alarmMinInput + delta + 60) % 60;
  }
}

void toggleAlarmModalDay(AppRuntime& app, int dayIdx) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  app.alarmDaysInput[dayIdx] = !app.alarmDaysInput[dayIdx];
}

void openCreateAlarmModal(AppRuntime& app) {
  if (app.settings.buttonSound) app.audio.playUiTick();
  app.alarmModalRow = 0;
  app.alarmModalBtn = 0;
  app.alarmModalOpen = true;
}

std::pair<std::string, std::string> formatAlarmDisplay(const std::string& time24, bool is24Hour) {
  int h = 0, m = 0;
  if (std::sscanf(time24.c_str(), "%d:%d", &h, &m) != 2) {
    return {time24, ""};
  }
  char buf[16];
  if (is24Hour) {
    std::snprintf(buf, sizeof(buf), "%02d:%02d", h, m);
    return {buf, ""};
  }
  int h12 = h % 12 ? h % 12 : 12;
  std::snprintf(buf, sizeof(buf), "%02d:%02d", h12, m);
  return {buf, h >= 12 ? "PM" : "AM"};
}

} // namespace

// =============================================================================
// 1. VIETNAMESE PERPETUAL CALENDAR VIEW
// =============================================================================

void renderCalendarView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot) {
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();
  const auto& tm = app.clockTime.localTm;

  const float maxW = 1152.0f;
  const float x0 = (float(SCREEN_W) - maxW) * 0.5f;

  // --- Top Strip ---
  int h24 = tm.tm_hour;
  int dispH = app.settings.is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  char hhStr[4], mmStr[4], ssStr[4];
  std::snprintf(hhStr, sizeof(hhStr), "%02d", dispH);
  std::snprintf(mmStr, sizeof(mmStr), "%02d", tm.tm_min);
  std::snprintf(ssStr, sizeof(ssStr), "%02d", tm.tm_sec);

  float topY = top + 24.0f;
  float cx = x0;
  nvgFontFaceId(vg, f.orbitronExtra);
  nvgFontSize(vg, 28.0f);
  std::string mainTime = std::string(hhStr) + ":" + mmStr;
  if (!app.settings.ecoMode) {
    nvgFontBlur(vg, 8.0f);
    drawFixedSlotClockString(vg, cx, topY, 21.0f, 9.5f, mainTime, theme.primary.toNvg(0.55f));
    nvgFontBlur(vg, 0.0f);
  }
  drawFixedSlotClockString(vg, cx, topY, 21.0f, 9.5f, mainTime, nvgRGB(255, 255, 255));
  cx += measureFixedSlotWidth(mainTime, 21.0f, 9.5f) + 4.0f;

  if (app.settings.showSeconds) {
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 16.0f);
    std::string secTime = std::string(":") + ssStr;
    drawFixedSlotClockString(vg, cx, topY, 12.0f, 5.0f, secTime, theme.accent.toNvg(1.0f));
    cx += measureFixedSlotWidth(secTime, 12.0f, 5.0f) + 6.0f;
  }
  if (!app.settings.is24Hour) {
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 12.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    nvgFillColor(vg, theme.secondary.toNvg(1.0f));
    nvgText(vg, cx, topY, h24 >= 12 ? "PM" : "AM", nullptr);
    cx += 30.0f;
  }

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 14.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
  nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.78f));
  nvgText(vg, cx + 12.0f, topY - 2.0f, "·  Lịch Vạn Niên Âm · Dương Việt Nam", nullptr);

  // Right side of Top Strip
  int todayY = tm.tm_year + 1900;
  int todayM = tm.tm_mon + 1;
  int todayD = tm.tm_mday;
  bool isViewingToday = (app.calSelYear == todayY && app.calSelMonth == todayM && app.calSelDay == todayD);

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 11.5f);
  nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE);
  nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.70f));
  nvgText(vg, x0 + maxW, topY - 2.0f, "D-Pad chọn · X tiến/lùi · Y Tháng/Năm/30 Năm · A hôm nay", nullptr);

  if (!isViewingToday || app.calViewMode != CalViewMode::Month) {
    float btnW = 126.0f, btnH = 34.0f;
    float btnX = x0 + maxW - 352.0f - btnW;
    float btnY = top + 3.0f;
    gfx.drawGradientButton(vg, btnX, btnY, btnW, btnH, 10.0f,
                           theme.primary.withAlpha(0.24f), theme.secondary.withAlpha(0.20f),
                           theme.primary.withAlpha(0.55f), 1.0f,
                           {0, 0, 0, 0}, 0.0f);
    drawIcon(vg, IconId::RotateCcw, btnX + 16.0f, btnY + btnH * 0.5f, 13.0f, {1, 1, 1, 0.95f});
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 12.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, btnX + 28.0f, btnY + btnH * 0.5f, "Hôm nay [A]", nullptr);
    pushClick(app, btnX, btnY, btnW, btnH, [&app]() { jumpCalToday(app); });
  }

  // --- Main Split: Left Grid Card (7/12) + Right Borderless Day Sheet (5/12) ---
  const float areaTop = top + 48.0f;
  const float areaH = std::min(460.0f, (bot - 12.0f) - areaTop);
  const float leftW = 656.0f;
  const float rightX = x0 + leftW + 32.0f;
  const float rightW = maxW - leftW - 32.0f;

  // Frosted Left Calendar Card
  gfx.drawFrostedPanel(vg, x0, areaTop, leftW, areaH, 16.0f,
                       {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.30f},
                       {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.20f},
                       1.0f, 0.08f);

  // Switcher Header (Month / Year / 30-Year Decade)
  int decadeStart = (app.calViewYear / 30) * 30;
  int decadeEnd = decadeStart + 29;
  float hdrY = areaTop + 14.0f;
  drawIcon(vg, IconId::Calendar, x0 + 24.0f, hdrY + 17.0f, 16.0f, theme.primary);

  char hdrTitle[64];
  float hdrTitleW = 140.0f;
  if (app.calViewMode == CalViewMode::Month) {
    std::snprintf(hdrTitle, sizeof(hdrTitle), "Tháng %02d · %d", app.calViewMonth, app.calViewYear);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 17.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, x0 + 40.0f, hdrY + 17.0f, hdrTitle, nullptr);
    hdrTitleW = nvgTextBounds(vg, 0, 0, hdrTitle, nullptr, nullptr);
  } else if (app.calViewMode == CalViewMode::Year) {
    std::snprintf(hdrTitle, sizeof(hdrTitle), "%d", app.calViewYear);
    nvgFontFaceId(vg, f.orbitronExtra);
    nvgFontSize(vg, 26.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    gfx.drawGlowText(vg, x0 + 40.0f, hdrY + 17.0f, hdrTitle, {1, 1, 1, 1},
                     app.settings.ecoMode ? ColorRGBA{0, 0, 0, 0} : theme.primary.withAlpha(0.42f), 14.0f,
                     {0, 0, 0, 0}, 0.0f);
    hdrTitleW = nvgTextBounds(vg, 0, 0, hdrTitle, nullptr, nullptr);
  } else {
    std::snprintf(hdrTitle, sizeof(hdrTitle), "%d – %d", decadeStart, decadeEnd);
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 19.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, x0 + 40.0f, hdrY + 17.0f, hdrTitle, nullptr);
    hdrTitleW = nvgTextBounds(vg, 0, 0, hdrTitle, nullptr, nullptr);
  }
  pushClick(app, x0 + 36.0f, hdrY, hdrTitleW + 16.0f, 34.0f, [&app]() {
    if (app.settings.buttonSound) app.audio.playUiTick();
    if (app.calViewMode == CalViewMode::Month) app.calViewMode = CalViewMode::Year;
    else if (app.calViewMode == CalViewMode::Year) app.calViewMode = CalViewMode::Decade;
    else app.calViewMode = CalViewMode::Month;
  });

  // [Y] Mode badge pill
  const char* badgeTxt = (app.calViewMode == CalViewMode::Month) ? "Tháng [Y]"
                         : (app.calViewMode == CalViewMode::Year) ? "Năm [Y]" : "30 Năm [Y]";
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 10.5f);
  float badgeW = nvgTextBounds(vg, 0, 0, badgeTxt, nullptr, nullptr) + 16.0f;
  float badgeX = x0 + 40.0f + hdrTitleW + 12.0f;
  gfx.drawFrostedPanel(vg, badgeX, hdrY + 6.0f, badgeW, 22.0f, 7.0f,
                       theme.primary.withAlpha(0.12f), theme.primary.withAlpha(0.36f),
                       1.0f, 0.02f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.90f));
  nvgText(vg, badgeX + badgeW * 0.5f, hdrY + 17.0f, badgeTxt, nullptr);
  pushClick(app, badgeX, hdrY + 4.0f, badgeW, 26.0f, [&app]() {
    if (app.settings.buttonSound) app.audio.playUiTick();
    if (app.calViewMode == CalViewMode::Month) app.calViewMode = CalViewMode::Year;
    else if (app.calViewMode == CalViewMode::Year) app.calViewMode = CalViewMode::Decade;
    else app.calViewMode = CalViewMode::Month;
  });

  // Prev/Next header buttons (highlighted with theme.primary when calArrowFocus active)
  float prevBtnX = x0 + leftW - 16.0f - 74.0f;
  float nextBtnX = x0 + leftW - 16.0f - 34.0f;
  ColorRGBA arrowBg = app.calArrowFocus ? theme.primary.withAlpha(0.22f)
                                        : ColorRGBA{11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.36f};
  ColorRGBA arrowBorder = app.calArrowFocus ? theme.primary
                                            : ColorRGBA{165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f};
  ColorRGBA arrowGlow = app.calArrowFocus ? theme.primary.withAlpha(0.35f) : ColorRGBA{0, 0, 0, 0};

  gfx.drawFrostedPanel(vg, prevBtnX, hdrY, 34.0f, 34.0f, 10.0f,
                       arrowBg, arrowBorder, app.calArrowFocus ? 1.4f : 1.0f, 0.04f,
                       arrowGlow, app.calArrowFocus ? 10.0f : 0.0f);
  drawIcon(vg, IconId::ChevronLeft, prevBtnX + 17.0f, hdrY + 17.0f, 15.0f, {0.9f, 0.92f, 1.0f, 0.95f});
  pushClick(app, prevBtnX, hdrY, 34.0f, 34.0f, [&app]() {
    if (app.calViewMode == CalViewMode::Month) shiftCalMonth(app, -1);
    else if (app.calViewMode == CalViewMode::Year) shiftCalYear(app, -1);
    else shiftCalYear(app, -30);
  });

  gfx.drawFrostedPanel(vg, nextBtnX, hdrY, 34.0f, 34.0f, 10.0f,
                       arrowBg, arrowBorder, app.calArrowFocus ? 1.4f : 1.0f, 0.04f,
                       arrowGlow, app.calArrowFocus ? 10.0f : 0.0f);
  drawIcon(vg, IconId::ChevronRight, nextBtnX + 17.0f, hdrY + 17.0f, 15.0f, {0.9f, 0.92f, 1.0f, 0.95f});
  pushClick(app, nextBtnX, hdrY, 34.0f, 34.0f, [&app]() {
    if (app.calViewMode == CalViewMode::Month) shiftCalMonth(app, 1);
    else if (app.calViewMode == CalViewMode::Year) shiftCalYear(app, 1);
    else shiftCalYear(app, 30);
  });

  const float gridX = x0 + 16.0f;
  const float gridW = leftW - 32.0f;

  if (app.calViewMode == CalViewMode::Month) {
    // Weekday headers
    const float cellGap = 4.0f;
    const float cellW = (gridW - cellGap * 6.0f) / 7.0f;
    const float wdY = hdrY + 46.0f;

    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 11.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    for (int i = 0; i < 7; ++i) {
      nvgFillColor(vg, i >= 5 ? theme.primary.toNvg(1.0f) : nvgRGBAf(0.88f, 0.91f, 1.0f, 0.72f));
      nvgText(vg, gridX + i * (cellW + cellGap) + cellW * 0.5f, wdY, kCalWeekdaysHdr[i], nullptr);
    }

    // 42 cells (6 rows x 7 cols)
    int firstWday = weekdayFromYmd(app.calViewYear, app.calViewMonth, 1);
    int mondayIdx = (firstWday + 6) % 7;
    int startY = app.calViewYear, startM = app.calViewMonth, startD = 1;
    shiftYmd(startY, startM, startD, -mondayIdx);

    const float cellsTop = wdY + 14.0f;
    const float cellsBot = areaTop + areaH - 14.0f;
    const float cellH = (cellsBot - cellsTop - cellGap * 5.0f) / 6.0f;

    for (int i = 0; i < 42; ++i) {
      int cyY = startY, cyM = startM, cyD = startD;
      shiftYmd(cyY, cyM, cyD, i);

      int col = i % 7;
      int row = i / 7;
      float cxPos = gridX + col * (cellW + cellGap);
      float cyPos = cellsTop + row * (cellH + cellGap);

      bool inCurMonth = (cyM == app.calViewMonth && cyY == app.calViewYear);
      bool isSelected = (cyD == app.calSelDay && cyM == app.calSelMonth && cyY == app.calSelYear);
      bool isToday = (cyD == todayD && cyM == todayM && cyY == todayY);
      int dow = weekdayFromYmd(cyY, cyM, cyD);
      bool isWeekend = (dow == 0 || dow == 6);

      VietnameseLunarDate lunar = getVietnameseLunarDate(cyD, cyM, cyY);
      bool isLunarSpecial = (lunar.day == 1 || lunar.day == 15);

      if (isSelected) {
        gfx.drawGradientButton(vg, cxPos, cyPos, cellW, cellH, 10.0f,
                               theme.primary.withAlpha(0.30f), theme.secondary.withAlpha(0.24f),
                               theme.primary.withAlpha(0.92f), 1.3f,
                               app.settings.ecoMode ? ColorRGBA{0, 0, 0, 0} : theme.primary.withAlpha(0.28f),
                               app.settings.ecoMode ? 0.0f : 16.0f);
      } else if (isToday) {
        gfx.drawFrostedPanel(vg, cxPos, cyPos, cellW, cellH, 10.0f,
                             theme.accent.withAlpha(0.08f), theme.accent.withAlpha(0.42f),
                             1.0f, 0.03f);
      } else if (inCurMonth) {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, cxPos, cyPos, cellW, cellH, 10.0f);
        nvgFillColor(vg, nvgRGBAf(11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.24f));
        nvgFill(vg);
        nvgStrokeWidth(vg, 1.0f);
        nvgStrokeColor(vg, nvgRGBAf(165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.12f));
        nvgStroke(vg);
      }

      // Solar day number
      char solBuf[8];
      std::snprintf(solBuf, sizeof(solBuf), "%d", cyD);
      nvgFontFaceId(vg, f.orbitronBold);
      nvgFontSize(vg, 15.5f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      NVGcolor numCol;
      if (!inCurMonth) numCol = nvgRGBAf(199.0f / 255.0f, 210.0f / 255.0f, 254.0f / 255.0f, 0.36f);
      else if (isWeekend && !isSelected) numCol = nvgRGBAf(1.0f, 0.80f, 0.83f, 0.96f);
      else numCol = nvgRGB(255, 255, 255);
      nvgFillColor(vg, numCol);
      nvgText(vg, cxPos + cellW * 0.5f, cyPos + cellH * 0.37f, solBuf, nullptr);

      // Lunar day text
      char lunBuf[16];
      if (lunar.day == 1) {
        std::snprintf(lunBuf, sizeof(lunBuf), "%d/%d%s", lunar.day, lunar.month, lunar.isLeap ? "N" : "");
      } else {
        std::snprintf(lunBuf, sizeof(lunBuf), "%d", lunar.day);
      }
      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 10.0f);
      NVGcolor lunCol;
      if (!inCurMonth) lunCol = nvgRGBAf(199.0f / 255.0f, 210.0f / 255.0f, 254.0f / 255.0f, 0.32f);
      else if (isLunarSpecial) lunCol = theme.accent.toNvg(1.0f);
      else if (!lunar.holidayLabel.empty()) lunCol = theme.primary.toNvg(1.0f);
      else lunCol = nvgRGBAf(224.0f / 255.0f, 231.0f / 255.0f, 1.0f, 0.64f);
      nvgFillColor(vg, lunCol);
      nvgText(vg, cxPos + cellW * 0.5f, cyPos + cellH * 0.74f, lunBuf, nullptr);

      if (isToday) {
        nvgBeginPath(vg);
        nvgCircle(vg, cxPos + cellW - 7.0f, cyPos + 7.0f, 3.0f);
        nvgFillColor(vg, theme.accent.toNvg(1.0f));
        nvgFill(vg);
      }

      pushClick(app, cxPos, cyPos, cellW, cellH, [&app, cyY, cyM, cyD]() {
        if (app.settings.buttonSound) app.audio.playUiTick();
        app.calSelYear = cyY;
        app.calSelMonth = cyM;
        app.calSelDay = cyD;
        app.calViewYear = cyY;
        app.calViewMonth = cyM;
      });
    }
  } else if (app.calViewMode == CalViewMode::Year) {
    // 1-Year View: 4x3 Month Grid
    const float cellsTop = hdrY + 46.0f;
    const float cellsBot = areaTop + areaH - 14.0f;
    const float cellGap = 8.0f;
    const float cellW = (gridW - cellGap * 3.0f) / 4.0f;
    const float cellH = (cellsBot - cellsTop - cellGap * 2.0f) / 3.0f;

    for (int m = 1; m <= 12; ++m) {
      int col = (m - 1) % 4;
      int row = (m - 1) / 4;
      float cxPos = gridX + col * (cellW + cellGap);
      float cyPos = cellsTop + row * (cellH + cellGap);

      bool isSelMo = (m == app.calViewMonth);
      bool isCurMo = (app.calViewYear == todayY && m == todayM);
      int daysInMo = daysInMonth(app.calViewYear, m);
      VietnameseLunarDate firstLun = getVietnameseLunarDate(1, m, app.calViewYear);

      if (isSelMo) {
        gfx.drawGradientButton(vg, cxPos, cyPos, cellW, cellH, 12.0f,
                               theme.primary.withAlpha(0.28f), theme.secondary.withAlpha(0.22f),
                               theme.primary.withAlpha(0.88f), 1.3f,
                               app.settings.ecoMode ? ColorRGBA{0, 0, 0, 0} : theme.primary.withAlpha(0.24f),
                               app.settings.ecoMode ? 0.0f : 14.0f);
      } else if (isCurMo) {
        gfx.drawFrostedPanel(vg, cxPos, cyPos, cellW, cellH, 12.0f,
                             theme.accent.withAlpha(0.08f), theme.accent.withAlpha(0.45f), 1.0f, 0.04f);
      } else {
        gfx.drawFrostedPanel(vg, cxPos, cyPos, cellW, cellH, 12.0f,
                             {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.26f},
                             {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.14f}, 1.0f, 0.03f);
      }

      char mTitle[16];
      std::snprintf(mTitle, sizeof(mTitle), "T%02d", m);
      nvgFontFaceId(vg, f.orbitronExtra);
      nvgFontSize(vg, 22.0f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, cxPos + cellW * 0.5f, cyPos + cellH * 0.34f, mTitle, nullptr);

      char mSub[32];
      std::snprintf(mSub, sizeof(mSub), "Tháng %d · %dn", m, daysInMo);
      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 11.5f);
      nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.82f));
      nvgText(vg, cxPos + cellW * 0.5f, cyPos + cellH * 0.62f, mSub, nullptr);

      char mLun[24];
      std::snprintf(mLun, sizeof(mLun), "ÂL T%d%s", firstLun.month, firstLun.isLeap ? "N" : "");
      nvgFontSize(vg, 10.5f);
      nvgFillColor(vg, theme.accent.toNvg(1.0f));
      nvgText(vg, cxPos + cellW * 0.5f, cyPos + cellH * 0.81f, mLun, nullptr);

      if (isCurMo) {
        nvgBeginPath(vg);
        nvgCircle(vg, cxPos + cellW - 9.0f, cyPos + 9.0f, 3.0f);
        nvgFillColor(vg, theme.accent.toNvg(1.0f));
        nvgFill(vg);
      }

      pushClick(app, cxPos, cyPos, cellW, cellH, [&app, m]() {
        if (app.settings.buttonSound) app.audio.playUiTick();
        app.calViewMonth = m;
        int maxD = daysInMonth(app.calViewYear, m);
        app.calSelYear = app.calViewYear;
        app.calSelMonth = m;
        app.calSelDay = std::min(app.calSelDay, maxD);
        app.calViewMode = CalViewMode::Month;
      });
    }
  } else {
    // 30-Year Decade View: 6x5 Year Grid
    const float cellsTop = hdrY + 46.0f;
    const float cellsBot = areaTop + areaH - 14.0f;
    const float cellGap = 6.0f;
    const float cellW = (gridW - cellGap * 5.0f) / 6.0f;
    const float cellH = (cellsBot - cellsTop - cellGap * 4.0f) / 5.0f;

    for (int i = 0; i < 30; ++i) {
      int yr = decadeStart + i;
      int col = i % 6;
      int row = i / 6;
      float cxPos = gridX + col * (cellW + cellGap);
      float cyPos = cellsTop + row * (cellH + cellGap);

      bool isSelYr = (yr == app.calViewYear);
      bool isCurYr = (yr == todayY);

      if (isSelYr) {
        gfx.drawGradientButton(vg, cxPos, cyPos, cellW, cellH, 11.0f,
                               theme.primary.withAlpha(0.28f), theme.secondary.withAlpha(0.22f),
                               theme.primary.withAlpha(0.88f), 1.3f,
                               app.settings.ecoMode ? ColorRGBA{0, 0, 0, 0} : theme.primary.withAlpha(0.24f),
                               app.settings.ecoMode ? 0.0f : 14.0f);
      } else if (isCurYr) {
        gfx.drawFrostedPanel(vg, cxPos, cyPos, cellW, cellH, 11.0f,
                             theme.accent.withAlpha(0.08f), theme.accent.withAlpha(0.45f), 1.0f, 0.04f);
      } else {
        gfx.drawFrostedPanel(vg, cxPos, cyPos, cellW, cellH, 11.0f,
                             {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.24f},
                             {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.14f}, 1.0f, 0.03f);
      }

      char yBuf[16];
      std::snprintf(yBuf, sizeof(yBuf), "%d", yr);
      nvgFontFaceId(vg, f.orbitronBold);
      nvgFontSize(vg, 16.5f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, cxPos + cellW * 0.5f, cyPos + cellH * 0.5f, yBuf, nullptr);

      if (isCurYr) {
        nvgBeginPath(vg);
        nvgCircle(vg, cxPos + cellW - 8.0f, cyPos + 8.0f, 3.0f);
        nvgFillColor(vg, theme.accent.toNvg(1.0f));
        nvgFill(vg);
      }

      pushClick(app, cxPos, cyPos, cellW, cellH, [&app, yr]() {
        if (app.settings.buttonSound) app.audio.playUiTick();
        app.calViewYear = yr;
        int maxD = daysInMonth(yr, app.calViewMonth);
        app.calSelYear = yr;
        app.calSelMonth = app.calViewMonth;
        app.calSelDay = std::min(app.calSelDay, maxD);
        app.calViewMode = CalViewMode::Year;
      });
    }
  }

  // --- Right Column: Large Borderless Day Sheet ---
  const float rCx = rightX + rightW * 0.5f;
  const float rMidY = areaTop + areaH * 0.5f;

  int selDow = weekdayFromYmd(app.calSelYear, app.calSelMonth, app.calSelDay);
  VietnameseLunarDate selLunar = getVietnameseLunarDate(app.calSelDay, app.calSelMonth, app.calSelYear);

  // Weekday uppercase label
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 16.0f);
  nvgTextLetterSpacing(vg, 3.5f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  gfx.drawGlowText(vg, rCx, rMidY - 128.0f, kVnWeekdays[selDow],
                   theme.accent, theme.accent.withAlpha(0.58f), 12.0f, {0, 0, 0, 0}, 0.0f);
  nvgTextLetterSpacing(vg, 0.0f);

  // Giant Day number
  char bigDayBuf[8];
  std::snprintf(bigDayBuf, sizeof(bigDayBuf), "%02d", app.calSelDay);
  nvgFontFaceId(vg, f.orbitronExtra);
  nvgFontSize(vg, 134.0f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  gfx.drawGlowText(vg, rCx, rMidY - 46.0f, bigDayBuf,
                   {1, 1, 1, 1}, theme.primary.withAlpha(0.42f), 26.0f,
                   {0.01f, 0.02f, 0.08f, 0.6f}, 12.0f);

  // Month & Year subtitle
  char myBuf[48];
  std::snprintf(myBuf, sizeof(myBuf), "Tháng %02d · %d", app.calSelMonth, app.calSelYear);
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 22.0f);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, rCx, rMidY + 34.0f, myBuf, nullptr);

  // Delicate gradient horizontal divider
  float divW = 280.0f;
  float divY = rMidY + 62.0f;
  NVGpaint divL = nvgLinearGradient(vg, rCx - divW * 0.5f, divY, rCx, divY,
                                    theme.primary.toNvg(0.0f), theme.primary.toNvg(0.8f));
  nvgBeginPath(vg);
  nvgRect(vg, rCx - divW * 0.5f, divY, divW * 0.5f, 1.5f);
  nvgFillPaint(vg, divL);
  nvgFill(vg);
  NVGpaint divR = nvgLinearGradient(vg, rCx, divY, rCx + divW * 0.5f, divY,
                                    theme.accent.toNvg(0.8f), theme.accent.toNvg(0.0f));
  nvgBeginPath(vg);
  nvgRect(vg, rCx, divY, divW * 0.5f, 1.5f);
  nvgFillPaint(vg, divR);
  nvgFill(vg);

  // Lunar calendar details (floating typography)
  char lunLine1[128];
  std::snprintf(lunLine1, sizeof(lunLine1), "Âm lịch: Ngày %d tháng %d%s (%s)",
                selLunar.day, selLunar.month, selLunar.isLeap ? " (Nhuận)" : "",
                selLunar.monthLength == 30 ? "Đủ" : "Thiếu");
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 17.0f);
  nvgFillColor(vg, nvgRGBAf(0.01f, 0.02f, 0.08f, 0.62f));
  nvgText(vg, rCx, rMidY + 90.0f + 1.5f, lunLine1, nullptr);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, rCx, rMidY + 90.0f, lunLine1, nullptr);

  char lunLine2[160];
  std::snprintf(lunLine2, sizeof(lunLine2), "Năm %s · Tháng %s · Ngày %s",
                selLunar.canChiYear.c_str(), selLunar.canChiMonth.c_str(), selLunar.canChiDay.c_str());
  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 13.5f);
  nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.92f));
  nvgText(vg, rCx, rMidY + 116.0f, lunLine2, nullptr);

  std::string lunLine3 = "Tiết " + selLunar.tietKhi;
  if (!selLunar.holidayLabel.empty()) lunLine3 += " · " + selLunar.holidayLabel;
  nvgFontSize(vg, 12.5f);
  nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.82f));
  nvgText(vg, rCx, rMidY + 140.0f, lunLine3.c_str(), nullptr);
}

bool handleCalendarX55(AppRuntime& app, X55Button btn) {
  if (btn == X55Button::X) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.calArrowFocus = !app.calArrowFocus;
    return true;
  }
  if (btn == X55Button::Y) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    if (app.calViewMode == CalViewMode::Month) app.calViewMode = CalViewMode::Year;
    else if (app.calViewMode == CalViewMode::Year) app.calViewMode = CalViewMode::Decade;
    else app.calViewMode = CalViewMode::Month;
    return true;
  }
  if (btn == X55Button::A) {
    jumpCalToday(app);
    return true;
  }
  if (btn == X55Button::B) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    switchMode(app, AppMode::Clock);
    return true;
  }

  if (app.calArrowFocus) {
    if (btn == X55Button::LEFT) {
      if (app.calViewMode == CalViewMode::Month) shiftCalMonth(app, -1);
      else if (app.calViewMode == CalViewMode::Year) shiftCalYear(app, -1);
      else shiftCalYear(app, -30);
      return true;
    }
    if (btn == X55Button::RIGHT) {
      if (app.calViewMode == CalViewMode::Month) shiftCalMonth(app, 1);
      else if (app.calViewMode == CalViewMode::Year) shiftCalYear(app, 1);
      else shiftCalYear(app, 30);
      return true;
    }
    return true;
  }

  if (app.calViewMode == CalViewMode::Month) {
    if (btn == X55Button::LEFT) { shiftCalDay(app, -1); return true; }
    if (btn == X55Button::RIGHT) { shiftCalDay(app, 1); return true; }
    if (btn == X55Button::UP) { shiftCalDay(app, -7); return true; }
    if (btn == X55Button::DOWN) { shiftCalDay(app, 7); return true; }
  } else if (app.calViewMode == CalViewMode::Year) {
    if (btn == X55Button::LEFT) { shiftCalSelectedMonth(app, -1); return true; }
    if (btn == X55Button::RIGHT) { shiftCalSelectedMonth(app, 1); return true; }
    if (btn == X55Button::UP) { shiftCalSelectedMonth(app, -4); return true; }
    if (btn == X55Button::DOWN) { shiftCalSelectedMonth(app, 4); return true; }
  } else {
    if (btn == X55Button::LEFT) { shiftCalYear(app, -1); return true; }
    if (btn == X55Button::RIGHT) { shiftCalYear(app, 1); return true; }
    if (btn == X55Button::UP) { shiftCalYear(app, -6); return true; }
    if (btn == X55Button::DOWN) { shiftCalYear(app, 6); return true; }
  }
  return false;
}

// =============================================================================
// 2. STOPWATCH VIEW
// =============================================================================

void renderStopwatchView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot,
                         float containerAlpha) {
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();

  int64_t elapsed = getStopwatchElapsedMs(app);
  SwFormatted sw = formatSwMs(elapsed);
  bool hasLaps = !app.swLaps.empty();
  float e = 1.0f - std::pow(1.0f - std::max(0.0f, std::min(1.0f, app.swLapsAnim)), 3.0f);

  float idleMainPx = sw.hasHours ? 152.0f : 228.0f;
  float lapsMainPx = sw.hasHours ? 112.0f : 148.0f;
  float mainFontPx = idleMainPx + (lapsMainPx - idleMainPx) * e;

  float idleCentPx = sw.hasHours ? 74.0f : 106.0f;
  float lapsCentPx = sw.hasHours ? 54.0f : 70.0f;
  float centFontPx = idleCentPx + (lapsCentPx - idleCentPx) * e;

  float mainStep = mainFontPx * 0.76f;
  float mainColon = mainFontPx * 0.36f;
  float centStep = centFontPx * 0.76f;
  float centDot = centFontPx * 0.32f;

  float mainW = measureFixedSlotWidth(sw.main, mainStep, mainColon);
  std::string centStr = "." + sw.centis;
  float centW = measureFixedSlotWidth(centStr, centStep, centDot);
  float gap = 10.0f;
  float totalW = mainW + gap + centW;
  float startX = (float(SCREEN_W) - totalW) * 0.5f;

  float midY = (top + bot) * 0.5f;
  float idleDigitsY = midY - 34.0f;
  float lapsDigitsY = top + 150.0f;
  float digitsY = idleDigitsY + (lapsDigitsY - idleDigitsY) * e;

  // Main hero digits
  nvgFontFaceId(vg, f.orbitronExtra);
  nvgFontSize(vg, mainFontPx);
  if (!app.settings.ecoMode) {
    nvgFontBlur(vg, 24.0f);
    drawFixedSlotClockString(vg, startX, digitsY, mainStep, mainColon, sw.main, theme.primary.toNvg(0.75f));
    nvgFontBlur(vg, 10.0f);
    drawFixedSlotClockString(vg, startX, digitsY, mainStep, mainColon, sw.main, nvgRGBAf(1, 1, 1, 0.55f));
    nvgFontBlur(vg, 0.0f);
  }
  drawFixedSlotClockString(vg, startX, digitsY, mainStep, mainColon, sw.main, nvgRGB(255, 255, 255));

  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, centFontPx);
  if (!app.settings.ecoMode) {
    nvgFontBlur(vg, 16.0f);
    drawFixedSlotClockString(vg, startX + mainW + gap, digitsY, centStep, centDot, centStr,
                             theme.accent.toNvg(0.62f));
    nvgFontBlur(vg, 0.0f);
  }
  drawFixedSlotClockString(vg, startX + mainW + gap, digitsY, centStep, centDot, centStr,
                           theme.accent.toNvg(1.0f));

  // Glossy floor reflection fading smoothly out as laps drawer opens (GLES2 shader mask, zero lines)
  if (!app.settings.ecoMode && (1.0f - e) > 0.02f) {
    const float refTop = digitsY + 8.0f;
    const float refH = 74.0f;
    float fadeRef = 1.0f - e;
    gfx.beginMaskCapture(vg);
    nvgSave(vg);
    nvgTranslate(vg, 0.0f, refTop);
    nvgScale(vg, 1.0f, -0.60f);
    nvgFontBlur(vg, 1.5f);
    nvgFontFaceId(vg, f.orbitronExtra);
    nvgFontSize(vg, mainFontPx);
    drawFixedSlotClockString(vg, startX, 0.0f, mainStep, mainColon, sw.main, theme.primary.toNvg(1.0f));
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, centFontPx);
    drawFixedSlotClockString(vg, startX + mainW + gap, 0.0f, centStep, centDot, centStr,
                             theme.accent.toNvg(1.0f));
    nvgFontBlur(vg, 0.0f);
    nvgRestore(vg);
    gfx.endMaskVertFade(vg, refTop, refH, 0.24f * fadeRef, 0.08f * fadeRef, 0.0f, 0.55f,
                        containerAlpha, 1);
  }

  // Action Controls Row
  float btnY = (digitsY + 94.0f) + ((digitsY + 34.0f) - (digitsY + 94.0f)) * e;
  float b1W = 192.0f, b2W = 172.0f, b3W = 160.0f, bGap = 16.0f;
  float rowW = b1W + b2W + b3W + bGap * 2.0f;
  float rx = (float(SCREEN_W) - rowW) * 0.5f;
  float btnH = 48.0f;

  // Toggle button
  drawGlassButton(vg, gfx, rx, btnY, b1W, btnH, 12.0f, theme,
                  !app.swRunning, app.swRunning, false, false, app.settings.ecoMode);
  drawIcon(vg, app.swRunning ? IconId::Pause : IconId::Play, rx + 26.0f, btnY + btnH * 0.5f, 18.0f,
           {1, 1, 1, 0.96f});
  const char* toggleLbl = app.swRunning ? "Tạm dừng" : (elapsed > 0 ? "Tiếp tục" : "Bắt đầu");
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 15.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, rx + 42.0f, btnY + btnH * 0.5f, toggleLbl, nullptr);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 10.5f);
  nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.78f));
  nvgText(vg, rx + b1W - 18.0f, btnY + btnH * 0.5f, "[A]", nullptr);
  pushClick(app, rx, btnY, b1W, btnH, [&app]() { stopwatchToggle(app); });

  // Lap button
  float b2X = rx + b1W + bGap;
  bool lapDisabled = (!app.swRunning && elapsed == 0);
  drawGlassButton(vg, gfx, b2X, btnY, b2W, btnH, 12.0f, theme,
                  false, false, false, lapDisabled, app.settings.ecoMode);
  drawIcon(vg, IconId::Flag, b2X + 26.0f, btnY + btnH * 0.5f, 16.0f,
           lapDisabled ? ColorRGBA{0.8f, 0.85f, 1.0f, 0.45f} : theme.accent);
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 15.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, lapDisabled ? nvgRGBAf(0.8f, 0.85f, 1.0f, 0.45f) : nvgRGB(255, 255, 255));
  nvgText(vg, b2X + 42.0f, btnY + btnH * 0.5f, "Ghi vòng", nullptr);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 10.5f);
  nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(1, 1, 1, lapDisabled ? 0.35f : 0.70f));
  nvgText(vg, b2X + b2W - 18.0f, btnY + btnH * 0.5f, "[X]", nullptr);
  if (!lapDisabled) {
    pushClick(app, b2X, btnY, b2W, btnH, [&app]() { stopwatchLap(app); });
  }

  // Reset button
  float b3X = b2X + b2W + bGap;
  bool resetDisabled = (elapsed == 0 && app.swLaps.empty());
  drawGlassButton(vg, gfx, b3X, btnY, b3W, btnH, 12.0f, theme,
                  false, false, false, resetDisabled, app.settings.ecoMode);
  drawIcon(vg, IconId::RotateCcw, b3X + 26.0f, btnY + btnH * 0.5f, 16.0f,
           resetDisabled ? ColorRGBA{0.8f, 0.85f, 1.0f, 0.45f} : ColorRGBA{1, 1, 1, 0.95f});
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 15.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, resetDisabled ? nvgRGBAf(0.8f, 0.85f, 1.0f, 0.45f) : nvgRGB(255, 255, 255));
  nvgText(vg, b3X + 42.0f, btnY + btnH * 0.5f, "Đặt lại", nullptr);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 10.5f);
  nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(1, 1, 1, resetDisabled ? 0.35f : 0.70f));
  nvgText(vg, b3X + b3W - 18.0f, btnY + btnH * 0.5f, "[Y]", nullptr);
  if (!resetDisabled) {
    pushClick(app, b3X, btnY, b3W, btnH, [&app]() { stopwatchReset(app); });
  }

  // Laps Panel with smooth reveal
  if (hasLaps && e > 0.02f) {
    int fastestId = -1, slowestId = -1;
    if (app.swLaps.size() >= 2) {
      int64_t mn = INT64_MAX, mx = -1;
      for (const auto& lap : app.swLaps) {
        if (lap.lapMs < mn) { mn = lap.lapMs; fastestId = lap.id; }
        if (lap.lapMs > mx) { mx = lap.lapMs; slowestId = lap.id; }
      }
    }

    float panelW = 672.0f;
    float panelX = (float(SCREEN_W) - panelW) * 0.5f;
    float panelY = btnY + btnH + 22.0f;
    float rowH = 42.0f;
    float panelTargetH = std::min(190.0f, bot - panelY - 10.0f);
    float panelH = std::max(28.0f, panelTargetH * e);
    float maxScroll = std::max(0.0f, float(app.swLaps.size()) * rowH - panelTargetH);
    app.swLapsScrollY = std::max(0.0f, std::min(maxScroll, app.swLapsScrollY));

    nvgSave(vg);
    nvgGlobalAlpha(vg, e);
    nvgTranslate(vg, 0.0f, (1.0f - e) * 16.0f);

    gfx.drawFrostedPanel(vg, panelX, panelY, panelW, panelH, 16.0f,
                         {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f},
                         {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f},
                         1.0f, 0.08f);

    nvgSave(vg);
    nvgIntersectScissor(vg, panelX + 2.0f, panelY + 2.0f, panelW - 4.0f, panelH - 4.0f);

    for (size_t i = 0; i < app.swLaps.size(); ++i) {
      const auto& lap = app.swLaps[i];
      float ry = panelY + float(i) * rowH - app.swLapsScrollY;
      if (ry + rowH < panelY || ry > panelY + panelH) continue;

      if (i > 0) {
        nvgBeginPath(vg);
        nvgMoveTo(vg, panelX + 16.0f, ry);
        nvgLineTo(vg, panelX + panelW - 16.0f, ry);
        nvgStrokeWidth(vg, 1.0f);
        nvgStrokeColor(vg, nvgRGBAf(165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.14f));
        nvgStroke(vg);
      }

      char lapTitle[32];
      std::snprintf(lapTitle, sizeof(lapTitle), "Vòng %02d", lap.id);
      nvgFontFaceId(vg, f.monoSemi);
      nvgFontSize(vg, 15.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.95f));
      nvgText(vg, panelX + 22.0f, ry + rowH * 0.5f, lapTitle, nullptr);

      if (lap.id == fastestId) {
        nvgFontFaceId(vg, f.jakartaSemi);
        nvgFontSize(vg, 12.0f);
        nvgFillColor(vg, hexColor("#67e8f9").toNvg(1.0f));
        nvgText(vg, panelX + 96.0f, ry + rowH * 0.5f, "· Nhanh nhất", nullptr);
      } else if (lap.id == slowestId) {
        nvgFontFaceId(vg, f.jakartaSemi);
        nvgFontSize(vg, 12.0f);
        nvgFillColor(vg, hexColor("#fda4af").toNvg(1.0f));
        nvgText(vg, panelX + 96.0f, ry + rowH * 0.5f, "· Chậm nhất", nullptr);
      }

      SwFormatted sp = formatSwMs(lap.lapMs);
      SwFormatted tt = formatSwMs(lap.totalMs);
      std::string spStr = "+" + sp.main + "." + sp.centis;
      std::string ttStr = tt.main + "." + tt.centis;

      nvgFontFaceId(vg, f.monoSemi);
      nvgFontSize(vg, 14.0f);
      nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.75f));
      nvgText(vg, panelX + panelW - 22.0f, ry + rowH * 0.5f, ttStr.c_str(), nullptr);

      nvgFontSize(vg, 15.5f);
      nvgFillColor(vg, theme.primary.toNvg(1.0f));
      nvgText(vg, panelX + panelW - 122.0f, ry + rowH * 0.5f, spStr.c_str(), nullptr);
    }

    nvgRestore(vg);
    nvgRestore(vg);
  }
}

bool handleStopwatchX55(AppRuntime& app, X55Button btn) {
  if (btn == X55Button::A) { stopwatchToggle(app); return true; }
  if (btn == X55Button::X) { stopwatchLap(app); return true; }
  if (btn == X55Button::Y) { stopwatchReset(app); return true; }
  if (btn == X55Button::UP) {
    app.swLapsScrollY = std::max(0.0f, app.swLapsScrollY - 72.0f);
    return true;
  }
  if (btn == X55Button::DOWN) {
    app.swLapsScrollY = std::max(0.0f, app.swLapsScrollY + 72.0f);
    return true;
  }
  if (btn == X55Button::B) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    switchMode(app, AppMode::Clock);
    return true;
  }
  return false;
}

// =============================================================================
// 3. COUNTDOWN TIMER VIEW + SOUND PICKER MODAL
// =============================================================================

void renderTimerView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot) {
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();

  const float midY = (top + bot) * 0.5f;
  const float totalW = 360.0f + 56.0f + 448.0f;
  const float leftX = (float(SCREEN_W) - totalW) * 0.5f;
  const float ringCx = leftX + 180.0f;
  const float ringCy = midY;
  const float ringR = 152.0f;

  // Background disc & track
  nvgBeginPath(vg);
  nvgCircle(vg, ringCx, ringCy, ringR);
  nvgFillColor(vg, nvgRGBAf(7.0f / 255.0f, 15.0f / 255.0f, 54.0f / 255.0f, 0.36f));
  nvgFill(vg);
  nvgStrokeWidth(vg, 11.0f);
  nvgStrokeColor(vg, nvgRGBAf(129.0f / 255.0f, 140.0f / 255.0f, 248.0f / 255.0f, 0.16f));
  nvgStroke(vg);

  float progress = (app.timerTotalSec > 0) ? (float(app.timerRemSec) / float(app.timerTotalSec)) : 0.0f;
  progress = std::max(0.0f, std::min(1.0f, progress));
  ColorRGBA ringCol = app.timerFinished ? hexColor("#fb7185") : theme.primary;

  if (progress > 0.001f) {
    float a0 = -kPi * 0.5f;
    float a1 = a0 + progress * 2.0f * kPi;
    if (!app.settings.ecoMode) {
      for (int s = 6; s >= 0; --s) {
        float u = float(s) / 6.0f;
        float w = 13.5f + u * 22.0f;
        float a = 0.16f * std::exp(-2.8f * u * u);
        nvgBeginPath(vg);
        nvgArc(vg, ringCx, ringCy, ringR, a0, a1, NVG_CW);
        nvgLineCap(vg, NVG_ROUND);
        nvgStrokeWidth(vg, w);
        nvgStrokeColor(vg, ringCol.toNvg(a));
        nvgStroke(vg);
      }
    }
    nvgBeginPath(vg);
    nvgArc(vg, ringCx, ringCy, ringR, a0, a1, NVG_CW);
    nvgLineCap(vg, NVG_ROUND);
    nvgStrokeWidth(vg, 11.5f);
    nvgStrokeColor(vg, ringCol.toNvg(1.0f));
    nvgStroke(vg);
  }

  // Time formatting inside ring
  int hrs = app.timerRemSec / 3600;
  int mins = (app.timerRemSec % 3600) / 60;
  int secs = app.timerRemSec % 60;
  char tBuf[24];
  if (hrs > 0) std::snprintf(tBuf, sizeof(tBuf), "%02d:%02d:%02d", hrs, mins, secs);
  else std::snprintf(tBuf, sizeof(tBuf), "%02d:%02d", mins, secs);
  std::string formatted(tBuf);

  float tFontPx = hrs > 0 ? 52.0f : 68.0f;
  float tStep = tFontPx * 0.76f;
  float tColon = tFontPx * 0.36f;
  float tW = measureFixedSlotWidth(formatted, tStep, tColon);

  if (!app.timerRunning && !app.timerFinished) {
    float arrowYTop = ringCy - 66.0f;
    float arrowYBot = ringCy + 64.0f;
    drawIcon(vg, IconId::ChevronUp, ringCx - 38.0f, arrowYTop, 22.0f, {0.75f, 0.80f, 0.99f, 0.85f});
    drawIcon(vg, IconId::ChevronUp, ringCx + 38.0f, arrowYTop, 22.0f, {0.75f, 0.80f, 0.99f, 0.85f});
    pushClick(app, ringCx - 60.0f, arrowYTop - 20.0f, 44.0f, 40.0f, [&app]() { timerAdjust(app, 60); });
    pushClick(app, ringCx + 16.0f, arrowYTop - 20.0f, 44.0f, 40.0f, [&app]() { timerAdjust(app, 10); });

    drawIcon(vg, IconId::ChevronDown, ringCx - 38.0f, arrowYBot, 22.0f, {0.75f, 0.80f, 0.99f, 0.85f});
    drawIcon(vg, IconId::ChevronDown, ringCx + 38.0f, arrowYBot, 22.0f, {0.75f, 0.80f, 0.99f, 0.85f});
    pushClick(app, ringCx - 60.0f, arrowYBot - 20.0f, 44.0f, 40.0f, [&app]() { timerAdjust(app, -60); });
    pushClick(app, ringCx + 16.0f, arrowYBot - 20.0f, 44.0f, 40.0f, [&app]() { timerAdjust(app, -10); });
  }

  float pulseAlpha = app.timerFinished ? (0.65f + 0.35f * std::sin(float(app.steadyMs) * 0.008f)) : 1.0f;
  NVGcolor digCol = app.timerFinished ? hexColor("#fda4af").toNvg(pulseAlpha) : nvgRGB(255, 255, 255);

  nvgFontFaceId(vg, f.orbitronExtra);
  nvgFontSize(vg, tFontPx);
  if (!app.settings.ecoMode) {
    nvgFontBlur(vg, 18.0f);
    drawFixedSlotClockString(vg, ringCx - tW * 0.5f, ringCy + tFontPx * 0.34f, tStep, tColon, formatted,
                             ringCol.toNvg(0.75f * pulseAlpha));
    nvgFontBlur(vg, 0.0f);
  }
  drawFixedSlotClockString(vg, ringCx - tW * 0.5f, ringCy + tFontPx * 0.34f, tStep, tColon, formatted, digCol);

  if (app.timerFinished) {
    drawIcon(vg, IconId::BellRing, ringCx - 42.0f, ringCy + 56.0f, 16.0f, hexColor("#fda4af"));
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 16.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, hexColor("#fda4af").toNvg(1.0f));
    nvgText(vg, ringCx - 24.0f, ringCy + 56.0f, "Hết giờ!", nullptr);
  }

  // Right Column: Presets + Actions + Sound Selector
  const float rx = leftX + 360.0f + 56.0f;
  const float rw = 448.0f;
  float ry = midY - 150.0f;

  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 24.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, rx, ry, "Đếm ngược thời gian", nullptr);

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 13.0f);
  nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.78f));
  nvgText(vg, rx, ry + 32.0f, "Chọn mốc nhanh hoặc dùng ↑/↓ (±1 phút) · ←/→ (±10 giây)", nullptr);

  // 2x2 Presets grid
  struct Preset { const char* label; int secs; };
  static const Preset kPresets[4] = {{"1 phút", 60}, {"5 phút", 300}, {"10 phút", 600}, {"25 phút", 1500}};
  float preY = ry + 68.0f;
  float preW = (rw - 10.0f) * 0.5f;
  float preH = 46.0f;
  for (int i = 0; i < 4; ++i) {
    int col = i % 2, row = i / 2;
    float px = rx + col * (preW + 10.0f);
    float py = preY + row * (preH + 10.0f);
    bool active = (app.timerTotalSec == kPresets[i].secs && !app.timerRunning);
    drawGlassButton(vg, gfx, px, py, preW, preH, 12.0f, theme,
                    false, false, active, false, app.settings.ecoMode);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 14.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, active ? nvgRGB(255, 255, 255) : nvgRGBAf(0.88f, 0.91f, 1.0f, 0.92f));
    nvgText(vg, px + preW * 0.5f, py + preH * 0.5f, kPresets[i].label, nullptr);
    int secsVal = kPresets[i].secs;
    pushClick(app, px, py, preW, preH, [&app, secsVal]() { timerApplyPreset(app, secsVal); });
  }

  // Start / Pause / Stop Ring + Reset row
  float actY = preY + preH * 2.0f + 26.0f;
  float actH = 48.0f;
  float resetW = 144.0f;
  float mainActW = rw - resetW - 12.0f;
  bool isDanger = app.timerFinished || app.timerRunning;
  drawGlassButton(vg, gfx, rx, actY, mainActW, actH, 12.0f, theme,
                  !isDanger, isDanger, false, false, app.settings.ecoMode);

  IconId actIcon = app.timerFinished ? IconId::BellRing : (app.timerRunning ? IconId::Pause : IconId::Play);
  const char* actLbl = app.timerFinished ? "Tắt chuông" : (app.timerRunning ? "Tạm dừng" : "Bắt đầu");
  drawIcon(vg, actIcon, rx + 84.0f, actY + actH * 0.5f, 18.0f, {1, 1, 1, 0.96f});
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 15.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, rx + 102.0f, actY + actH * 0.5f, actLbl, nullptr);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 10.5f);
  nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.75f));
  nvgText(vg, rx + mainActW - 58.0f, actY + actH * 0.5f, "[A]", nullptr);
  pushClick(app, rx, actY, mainActW, actH, [&app]() { timerToggle(app); });

  float resX = rx + mainActW + 12.0f;
  drawGlassButton(vg, gfx, resX, actY, resetW, actH, 12.0f, theme,
                  false, false, false, false, app.settings.ecoMode);
  drawIcon(vg, IconId::RotateCcw, resX + 24.0f, actY + actH * 0.5f, 15.0f, {1, 1, 1, 0.92f});
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 14.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, resX + 38.0f, actY + actH * 0.5f, "Đặt lại", nullptr);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 10.5f);
  nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.70f));
  nvgText(vg, resX + resetW - 34.0f, actY + actH * 0.5f, "[Y]", nullptr);
  pushClick(app, resX, actY, resetW, actH, [&app]() { timerReset(app); });

  // Sound Selector Bar
  float sndY = actY + actH + 16.0f;
  float sndH = 46.0f;
  float previewW = 46.0f;
  float pickerW = rw - previewW - 8.0f;

  drawGlassButton(vg, gfx, rx, sndY, pickerW, sndH, 12.0f, theme,
                  false, false, false, false, app.settings.ecoMode);
  drawIcon(vg, IconId::BellRing, rx + 22.0f, sndY + sndH * 0.5f, 16.0f, theme.primary);
  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 13.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(0.82f, 0.85f, 1.0f, 0.85f));
  nvgText(vg, rx + 38.0f, sndY + sndH * 0.5f, "Chuông báo:", nullptr);

  const auto& sndOpts = getAlarmSoundOptions();
  std::string sndName = sndOpts[0].name;
  for (const auto& o : sndOpts) {
    if (o.id == app.timerSoundId) { sndName = o.name; break; }
  }
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 13.5f);
  nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, rx + pickerW - 58.0f, sndY + sndH * 0.5f, sndName.c_str(), nullptr);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 10.0f);
  nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.65f));
  nvgText(vg, rx + pickerW - 32.0f, sndY + sndH * 0.5f, "[X]", nullptr);
  drawIcon(vg, IconId::ChevronDown, rx + pickerW - 18.0f, sndY + sndH * 0.5f, 14.0f, {0.65f, 0.72f, 0.99f, 0.9f});
  pushClick(app, rx, sndY, pickerW, sndH, [&app]() {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.timerSoundPickerOpen = true;
  });

  float pvX = rx + pickerW + 8.0f;
  drawGlassButton(vg, gfx, pvX, sndY, previewW, sndH, 12.0f, theme,
                  false, false, false, false, app.settings.ecoMode);
  drawIcon(vg, IconId::VolumeOn, pvX + previewW * 0.5f, sndY + sndH * 0.5f, 16.0f, theme.accent);
  pushClick(app, pvX, sndY, previewW, sndH, [&app]() { app.audio.playSinglePhrase(app.timerSoundId); });

  // Sound Picker Fullscreen Modal
  if (app.timerSoundPickerOpen) {
    nvgSave(vg);
    nvgResetTransform(vg);

    nvgBeginPath(vg);
    nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
    nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.42f));
    nvgFill(vg);
    pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), [&app]() {
      app.timerSoundPickerOpen = false;
    });

    const float mw = 448.0f, mh = 436.0f;
    const float mx = (float(SCREEN_W) - mw) * 0.5f;
    const float my = (float(SCREEN_H) - mh) * 0.5f;

    gfx.drawFrostedPanel(vg, mx, my, mw, mh, 18.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.78f},
                         theme.primary.withAlpha(0.45f), 1.2f, 0.10f);
    pushClick(app, mx, my, mw, mh, []() {});

    drawIcon(vg, IconId::BellRing, mx + 30.0f, my + 32.0f, 18.0f, theme.primary);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 18.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + 46.0f, my + 32.0f, "Chọn chuông đếm ngược", nullptr);

    drawIcon(vg, IconId::CloseX, mx + mw - 26.0f, my + 32.0f, 18.0f, {0.75f, 0.8f, 1.0f, 0.85f});
    pushClick(app, mx + mw - 44.0f, my + 14.0f, 36.0f, 36.0f, [&app]() {
      app.timerSoundPickerOpen = false;
    });

    float listY = my + 62.0f;
    float itemH = 56.0f;
    for (size_t i = 0; i < sndOpts.size(); ++i) {
      const auto& opt = sndOpts[i];
      float iy = listY + float(i) * (itemH + 8.0f);
      bool active = (app.timerSoundId == opt.id);

      drawGlassButton(vg, gfx, mx + 20.0f, iy, mw - 40.0f, itemH, 12.0f, theme,
                      false, false, active, false, app.settings.ecoMode);

      nvgBeginPath(vg);
      nvgCircle(vg, mx + 38.0f, iy + itemH * 0.5f, 5.0f);
      nvgFillColor(vg, active ? theme.primary.toNvg(1.0f) : nvgRGBAf(0.50f, 0.55f, 0.97f, 0.35f));
      nvgFill(vg);

      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 14.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, mx + 52.0f, iy + 11.0f, opt.name.c_str(), nullptr);

      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 11.5f);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.75f));
      drawTruncatedText(vg, mx + 52.0f, iy + 31.0f, mw - 185.0f, opt.description.c_str());

      // Nghe thu button
      float tryW = 86.0f, tryH = 30.0f;
      float tryX = mx + mw - 30.0f - tryW;
      float tryY = iy + (itemH - tryH) * 0.5f;
      gfx.drawFrostedPanel(vg, tryX, tryY, tryW, tryH, 8.0f,
                           {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.45f},
                           {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.24f}, 1.0f, 0.05f);
      drawIcon(vg, IconId::VolumeOn, tryX + 14.0f, tryY + tryH * 0.5f, 13.0f, theme.accent);
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 11.5f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, tryX + 25.0f, tryY + tryH * 0.5f, "Nghe thử", nullptr);

      AlarmSoundId optId = opt.id;
      pushClick(app, mx + 20.0f, iy, mw - 40.0f - tryW - 12.0f, itemH, [&app, optId]() {
        app.timerSoundId = optId;
        app.audio.playSinglePhrase(optId);
      });
      pushClick(app, tryX, tryY, tryW, tryH, [&app, optId]() {
        app.audio.playSinglePhrase(optId);
      });
    }

    // Footer hint + Done button
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
    nvgText(vg, mx + 22.0f, my + mh - 32.0f, "↑/↓ chọn & nghe · A/B đóng", nullptr);

    float doneW = 110.0f, doneH = 38.0f;
    float doneX = mx + mw - 20.0f - doneW;
    float doneY = my + mh - 50.0f;
    drawGlassButton(vg, gfx, doneX, doneY, doneW, doneH, 11.0f, theme,
                    true, false, false, false, app.settings.ecoMode);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, doneX + doneW * 0.5f, doneY + doneH * 0.5f, "Xong [A/B]", nullptr);
    pushClick(app, doneX, doneY, doneW, doneH, [&app]() { app.timerSoundPickerOpen = false; });

    nvgRestore(vg);
  }
}

bool handleTimerX55(AppRuntime& app, X55Button btn) {
  if (app.timerSoundPickerOpen) {
    const auto& opts = getAlarmSoundOptions();
    if (btn == X55Button::UP || btn == X55Button::DOWN) {
      int idx = 0;
      for (size_t i = 0; i < opts.size(); ++i) {
        if (opts[i].id == app.timerSoundId) { idx = int(i); break; }
      }
      int delta = (btn == X55Button::UP) ? -1 : 1;
      int next = (idx + delta + int(opts.size())) % int(opts.size());
      app.timerSoundId = opts[next].id;
      app.audio.playSinglePhrase(app.timerSoundId);
      return true;
    }
    if (btn == X55Button::A || btn == X55Button::B || btn == X55Button::START) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.timerSoundPickerOpen = false;
      return true;
    }
    if (btn == X55Button::SELECT) return false;
    return true;
  }

  if (btn == X55Button::A) { timerToggle(app); return true; }
  if (btn == X55Button::Y) { timerReset(app); return true; }
  if (btn == X55Button::X) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.timerSoundPickerOpen = true;
    return true;
  }
  if (btn == X55Button::UP) { timerAdjust(app, 60); return true; }
  if (btn == X55Button::DOWN) { timerAdjust(app, -60); return true; }
  if (btn == X55Button::RIGHT) { timerAdjust(app, 10); return true; }
  if (btn == X55Button::LEFT) { timerAdjust(app, -10); return true; }
  if (btn == X55Button::B) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    switchMode(app, AppMode::Clock);
    return true;
  }
  return false;
}

// =============================================================================
// 4. ALARMS VIEW + CREATE ALARM MODAL
// =============================================================================

void renderAlarmsView(NVGcontext* vg, GlEffects& gfx, AppRuntime& app, float top, float bot) {
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();
  const auto& tm = app.clockTime.localTm;

  if (app.alarms.empty()) app.focusedAlarmIdx = 0;
  else if (app.focusedAlarmIdx >= int(app.alarms.size())) app.focusedAlarmIdx = int(app.alarms.size()) - 1;

  const float maxW = 1024.0f;
  const float x0 = (float(SCREEN_W) - maxW) * 0.5f;
  const float hdrTop = top + 20.0f;

  // Title left
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 28.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, x0, hdrTop, "Báo thức", nullptr);

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 13.5f);
  nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.78f));
  nvgText(vg, x0, hdrTop + 34.0f, "Âm thanh tổng hợp thập niên 80 · Tùy chỉnh lịch lặp lại", nullptr);

  // Center live clock (Fixed slot)
  int h24 = tm.tm_hour;
  int dispH = app.settings.is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  char clkBuf[16];
  std::snprintf(clkBuf, sizeof(clkBuf), "%02d:%02d:%02d", dispH, tm.tm_min, tm.tm_sec);
  float cStep = 33.0f, cColon = 14.0f;
  float cW = measureFixedSlotWidth(clkBuf, cStep, cColon);
  float clkX = float(SCREEN_W) * 0.5f - cW * 0.5f - (app.settings.is24Hour ? 0.0f : 18.0f);

  nvgFontFaceId(vg, f.orbitronExtra);
  nvgFontSize(vg, 40.0f);
  if (!app.settings.ecoMode) {
    nvgFontBlur(vg, 14.0f);
    drawFixedSlotClockString(vg, clkX, hdrTop + 38.0f, cStep, cColon, clkBuf, theme.primary.toNvg(0.6f));
    nvgFontBlur(vg, 0.0f);
  }
  drawFixedSlotClockString(vg, clkX, hdrTop + 38.0f, cStep, cColon, clkBuf, nvgRGB(255, 255, 255));
  if (!app.settings.is24Hour) {
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 16.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    nvgFillColor(vg, theme.primary.toNvg(1.0f));
    nvgText(vg, clkX + cW + 6.0f, hdrTop + 38.0f, h24 >= 12 ? "PM" : "AM", nullptr);
  }

  // Right: Add Alarm button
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
  nvgText(vg, addX + 38.0f, addY + addH * 0.5f, "Thêm báo thức", nullptr);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 10.5f);
  nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.78f));
  nvgText(vg, addX + addW - 30.0f, addY + addH * 0.5f, "[X]", nullptr);
  pushClick(app, addX, addY, addW, addH, [&app]() { openCreateAlarmModal(app); });

  // Alarms List
  const float listTop = hdrTop + 78.0f;
  const float listH = std::min(388.0f, bot - listTop - 12.0f);

  if (app.alarms.empty()) {
    gfx.drawFrostedPanel(vg, x0, listTop, maxW, 240.0f, 16.0f,
                         {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f},
                         {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f},
                         1.0f, 0.08f);
    drawIcon(vg, IconId::AlarmClock, x0 + maxW * 0.5f, listTop + 82.0f, 40.0f, theme.primary.withAlpha(0.75f));
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 18.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.90f, 0.93f, 1.0f, 0.95f));
    nvgText(vg, x0 + maxW * 0.5f, listTop + 132.0f, "Chưa có báo thức nào", nullptr);
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.5f);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
    nvgText(vg, x0 + maxW * 0.5f, listTop + 160.0f, "Nhấn \"Thêm báo thức\" để tạo lịch hẹn mới", nullptr);
  } else {
    const float cardGap = 14.0f;
    const float cardW = (maxW - cardGap) * 0.5f;
    const float cardH = 122.0f;
    int rows = (int(app.alarms.size()) + 1) / 2;
    float maxScroll = std::max(0.0f, float(rows) * (cardH + cardGap) - listH);
    app.alarmsMaxScrollY = maxScroll;
    app.alarmsTargetScrollY = std::max(0.0f, std::min(maxScroll, app.alarmsTargetScrollY));
    app.alarmsScrollY = std::max(0.0f, std::min(maxScroll, app.alarmsScrollY));

    const auto& sndOpts = getAlarmSoundOptions();

    nvgSave(vg);
    nvgIntersectScissor(vg, x0 - 4.0f, listTop - 4.0f, maxW + 8.0f, listH + 8.0f);

    for (size_t i = 0; i < app.alarms.size(); ++i) {
      const auto& al = app.alarms[i];
      int col = int(i) % 2, row = int(i) / 2;
      float cx = x0 + col * (cardW + cardGap);
      float cy = listTop + float(row) * (cardH + cardGap) - app.alarmsScrollY;
      if (cy + cardH < listTop - 8.0f || cy > listTop + listH + 8.0f) continue;

      bool isFocused = (int(i) == app.focusedAlarmIdx);
      ColorRGBA borderCol = isFocused
          ? theme.accent.withAlpha(0.82f)
          : (al.enabled ? theme.primary.withAlpha(0.55f)
                        : ColorRGBA{165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f});
      ColorRGBA glowCol = (!app.settings.ecoMode && (isFocused || al.enabled))
          ? (isFocused ? theme.accent.withAlpha(0.20f) : theme.primary.withAlpha(0.14f))
          : ColorRGBA{0, 0, 0, 0};

      gfx.drawFrostedPanel(vg, cx, cy, cardW, cardH, 16.0f,
                           {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f},
                           borderCol, isFocused ? 1.4f : 1.0f, 0.08f, glowCol, 18.0f);

      auto [tDisp, pDisp] = formatAlarmDisplay(al.time, app.settings.is24Hour);
      float textOp = al.enabled ? 1.0f : 0.65f;

      nvgFontFaceId(vg, f.orbitronExtra);
      nvgFontSize(vg, 34.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      nvgFillColor(vg, nvgRGBAf(1, 1, 1, textOp));
      nvgText(vg, cx + 20.0f, cy + 16.0f, tDisp.c_str(), nullptr);

      if (!pDisp.empty()) {
        float tw = nvgTextBounds(vg, 0, 0, tDisp.c_str(), nullptr, nullptr);
        nvgFontFaceId(vg, f.orbitronBold);
        nvgFontSize(vg, 14.0f);
        nvgFillColor(vg, theme.primary.toNvg(textOp));
        nvgText(vg, cx + 24.0f + tw, cy + 32.0f, pDisp.c_str(), nullptr);
      }

      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 15.0f);
      nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, textOp));
      drawTruncatedText(vg, cx + 20.0f, cy + 62.0f, cardW - 190.0f, al.label.c_str());

      std::string dayStr;
      if (al.days.empty()) dayStr = "Một lần";
      else if (al.days.size() == 7) dayStr = "Hàng ngày";
      else {
        for (size_t d = 0; d < al.days.size(); ++d) {
          if (d > 0) dayStr += ", ";
          int idxD = std::max(0, std::min(6, al.days[d]));
          dayStr += kDayLabels[idxD];
        }
      }
      std::string sndName = toKey(al.sound);
      for (const auto& o : sndOpts) {
        if (o.id == al.sound) { sndName = o.name; break; }
      }
      std::string subLine = dayStr + " · " + sndName;
      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 12.0f);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.75f * textOp));
      drawTruncatedText(vg, cx + 20.0f, cy + 88.0f, cardW - 190.0f, subLine.c_str());

      // Action controls right side: Preview (40x40), Toggle (48x28), Delete (40x40)
      float ayMid = cy + cardH * 0.5f;
      float delX = cx + cardW - 18.0f - 40.0f;
      float togX = delX - 8.0f - 48.0f;
      float pvX = togX - 8.0f - 40.0f;

      // Preview speaker (clean button matching Toggle/Trash with zero drop shadow)
      gfx.drawFrostedPanel(vg, pvX, ayMid - 20.0f, 40.0f, 40.0f, 11.0f,
                           {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.34f},
                           {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f},
                           1.0f, 0.04f);
      drawIcon(vg, IconId::VolumeOn, pvX + 20.0f, ayMid, 16.0f, {0.82f, 0.86f, 1.0f, 0.9f});
      if (isFocused && app.focusedAlarmAction == 0) {
        gfx.drawFocusOutline(vg, pvX - 2.0f, ayMid - 22.0f, 44.0f, 44.0f, 12.0f, 0.95f, theme.accent);
      }

      // Toggle switch
      float swH = 28.0f;
      nvgBeginPath(vg);
      nvgRoundedRect(vg, togX, ayMid - swH * 0.5f, 48.0f, swH, swH * 0.5f);
      nvgFillColor(vg, al.enabled ? theme.primary.toNvg(0.80f)
                                  : nvgRGBAf(11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.48f));
      nvgFill(vg);
      if (!al.enabled) {
        nvgStrokeWidth(vg, 1.0f);
        nvgStrokeColor(vg, nvgRGBAf(165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.28f));
        nvgStroke(vg);
      }
      nvgBeginPath(vg);
      nvgCircle(vg, al.enabled ? (togX + 48.0f - 14.0f) : (togX + 14.0f), ayMid, 10.0f);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgFill(vg);
      if (isFocused && app.focusedAlarmAction == 1) {
        gfx.drawFocusOutline(vg, togX - 2.0f, ayMid - swH * 0.5f - 2.0f, 52.0f, swH + 4.0f, 16.0f, 0.95f, theme.accent);
      }

      // Delete button
      drawIcon(vg, IconId::Trash, delX + 20.0f, ayMid, 16.0f, {0.72f, 0.78f, 0.98f, 0.72f});
      if (isFocused && app.focusedAlarmAction == 2) {
        gfx.drawFocusOutline(vg, delX - 2.0f, ayMid - 22.0f, 44.0f, 44.0f, 12.0f, 0.95f, theme.accent);
      }

      // Card clicks & action clicks
      std::string alId = al.id;
      AlarmSoundId alSnd = al.sound;
      int cardIdx = int(i);
      pushClick(app, cx, cy, cardW, cardH, [&app, cardIdx]() { app.focusedAlarmIdx = cardIdx; });
      pushClick(app, pvX, ayMid - 20.0f, 40.0f, 40.0f, [&app, cardIdx, alSnd]() {
        app.focusedAlarmIdx = cardIdx;
        app.audio.playSinglePhrase(alSnd);
      });
      pushClick(app, togX, ayMid - swH * 0.5f - 4.0f, 48.0f, swH + 8.0f, [&app, cardIdx, alId]() {
        app.focusedAlarmIdx = cardIdx;
        if (app.settings.buttonSound) app.audio.playUiTick();
        for (auto& item : app.alarms) {
          if (item.id == alId) { item.enabled = !item.enabled; break; }
        }
        saveAlarms(app.appDir, app.alarms);
      });
      pushClick(app, delX, ayMid - 20.0f, 40.0f, 40.0f, [&app, alId]() {
        if (app.settings.buttonSound) app.audio.playUiTick();
        app.alarms.erase(std::remove_if(app.alarms.begin(), app.alarms.end(),
                                        [&](const AlarmItem& a) { return a.id == alId; }),
                         app.alarms.end());
        saveAlarms(app.appDir, app.alarms);
      });
    }

    nvgRestore(vg);
  }

  // Create Alarm Modal Overlay
  if (app.alarmModalOpen) {
    nvgSave(vg);
    nvgResetTransform(vg);

    nvgBeginPath(vg);
    nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
    nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.42f));
    nvgFill(vg);
    pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), [&app]() { app.alarmModalOpen = false; });

    const float mw = 520.0f, mh = 532.0f;
    const float mx = (float(SCREEN_W) - mw) * 0.5f;
    const float my = (float(SCREEN_H) - mh) * 0.5f;

    gfx.drawFrostedPanel(vg, mx, my, mw, mh, 18.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.78f},
                         theme.primary.withAlpha(0.45f), 1.2f, 0.10f);
    pushClick(app, mx, my, mw, mh, []() {});

    // Modal Header
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 18.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + 22.0f, my + 30.0f, "Tạo báo thức mới", nullptr);

    // Compact live clock in header
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 19.0f);
    nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + mw - 56.0f, my + 30.0f, clkBuf, nullptr);

    drawIcon(vg, IconId::CloseX, mx + mw - 28.0f, my + 30.0f, 18.0f, {0.75f, 0.8f, 1.0f, 0.85f});
    pushClick(app, mx + mw - 46.0f, my + 12.0f, 36.0f, 36.0f, [&app]() { app.alarmModalOpen = false; });

    nvgBeginPath(vg);
    nvgMoveTo(vg, mx + 20.0f, my + 54.0f);
    nvgLineTo(vg, mx + mw - 20.0f, my + 54.0f);
    nvgStrokeWidth(vg, 1.0f);
    nvgStrokeColor(vg, nvgRGBAf(165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.18f));
    nvgStroke(vg);

    // Row 0 & 1: Time steppers (Left half) + Row 2: Label (Right half)
    const float halfW = (mw - 52.0f) * 0.5f;
    const float rowTop = my + 66.0f;

    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.88f));
    nvgText(vg, mx + 20.0f, rowTop, "Giờ báo thức (←→ chỉnh)", nullptr);
    nvgText(vg, mx + 32.0f + halfW, rowTop, "Nhãn nhắc nhở (←→ đổi mẫu)", nullptr);

    float boxY = rowTop + 20.0f;
    float boxH = 50.0f;
    float stepW = (halfW - 8.0f) * 0.5f;

    // Hour box
    gfx.drawFrostedPanel(vg, mx + 20.0f, boxY, stepW, boxH, 12.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.36f},
                         app.alarmModalRow == 0 ? theme.primary : ColorRGBA{0.65f, 0.71f, 0.99f, 0.24f},
                         app.alarmModalRow == 0 ? 1.4f : 1.0f, 0.05f);
    drawIcon(vg, IconId::ChevronLeft, mx + 34.0f, boxY + boxH * 0.5f, 14.0f, {0.75f, 0.8f, 1.0f, 0.9f});
    drawIcon(vg, IconId::ChevronRight, mx + 20.0f + stepW - 14.0f, boxY + boxH * 0.5f, 14.0f, {0.75f, 0.8f, 1.0f, 0.9f});
    char hrBuf[8];
    std::snprintf(hrBuf, sizeof(hrBuf), "%02dh", app.alarmHourInput);
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 18.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + 20.0f + stepW * 0.5f, boxY + boxH * 0.5f, hrBuf, nullptr);
    pushClick(app, mx + 20.0f, boxY, 32.0f, boxH, [&app]() {
      app.alarmModalRow = 0;
      adjustAlarmModalTime(app, true, -1);
    });
    pushClick(app, mx + 20.0f + stepW - 32.0f, boxY, 32.0f, boxH, [&app]() {
      app.alarmModalRow = 0;
      adjustAlarmModalTime(app, true, 1);
    });

    // Minute box
    float minX = mx + 20.0f + stepW + 8.0f;
    gfx.drawFrostedPanel(vg, minX, boxY, stepW, boxH, 12.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.36f},
                         app.alarmModalRow == 1 ? theme.primary : ColorRGBA{0.65f, 0.71f, 0.99f, 0.24f},
                         app.alarmModalRow == 1 ? 1.4f : 1.0f, 0.05f);
    drawIcon(vg, IconId::ChevronLeft, minX + 14.0f, boxY + boxH * 0.5f, 14.0f, {0.75f, 0.8f, 1.0f, 0.9f});
    drawIcon(vg, IconId::ChevronRight, minX + stepW - 14.0f, boxY + boxH * 0.5f, 14.0f, {0.75f, 0.8f, 1.0f, 0.9f});
    char minBuf[8];
    std::snprintf(minBuf, sizeof(minBuf), "%02dp", app.alarmMinInput);
    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 18.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, minX + stepW * 0.5f, boxY + boxH * 0.5f, minBuf, nullptr);
    pushClick(app, minX, boxY, 32.0f, boxH, [&app]() {
      app.alarmModalRow = 1;
      adjustAlarmModalTime(app, false, -1);
    });
    pushClick(app, minX + stepW - 32.0f, boxY, 32.0f, boxH, [&app]() {
      app.alarmModalRow = 1;
      adjustAlarmModalTime(app, false, 1);
    });

    // Label input box
    float lblX = mx + 32.0f + halfW;
    gfx.drawFrostedPanel(vg, lblX, boxY, halfW, boxH, 12.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.36f},
                         app.alarmModalRow == 2 ? theme.primary : ColorRGBA{0.65f, 0.71f, 0.99f, 0.24f},
                         app.alarmModalRow == 2 ? 1.4f : 1.0f, 0.05f);
    drawIcon(vg, IconId::ChevronLeft, lblX + 14.0f, boxY + boxH * 0.5f, 14.0f, {0.75f, 0.8f, 1.0f, 0.9f});
    drawIcon(vg, IconId::ChevronRight, lblX + halfW - 14.0f, boxY + boxH * 0.5f, 14.0f, {0.75f, 0.8f, 1.0f, 0.9f});
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    drawTruncatedText(vg, lblX + halfW * 0.5f, boxY + boxH * 0.5f, halfW - 48.0f,
                      app.alarmLabelInput.empty() ? "Báo thức" : app.alarmLabelInput.c_str());

    auto cyclePresetLbl = [&app](int delta) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      int found = -1;
      for (int p = 0; p < 6; ++p) {
        if (app.alarmLabelInput == kAlarmPresetLabels[p]) { found = p; break; }
      }
      int next = (found == -1) ? 0 : (found + delta + 6) % 6;
      app.alarmLabelInput = kAlarmPresetLabels[next];
    };
    pushClick(app, lblX, boxY, 32.0f, boxH, [&app, cyclePresetLbl]() { app.alarmModalRow = 2; cyclePresetLbl(-1); });
    pushClick(app, lblX + halfW - 32.0f, boxY, 32.0f, boxH, [&app, cyclePresetLbl]() { app.alarmModalRow = 2; cyclePresetLbl(1); });
    pushClick(app, lblX + 32.0f, boxY, halfW - 64.0f, boxH, [&app]() { app.alarmModalRow = 2; });

    // Row 3: Days of Week
    float daysTop = boxY + boxH + 16.0f;
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.88f));
    nvgText(vg, mx + 20.0f, daysTop,
            app.alarmModalRow == 3 ? "Ngày lặp lại · [A] bật/tắt ngày" : "Ngày lặp lại", nullptr);

    float dayGridY = daysTop + 20.0f;
    float dayW = (mw - 40.0f - 6.0f * 6.0f) / 7.0f;
    float dayH = 38.0f;
    for (int d = 0; d < 7; ++d) {
      float dx = mx + 20.0f + float(d) * (dayW + 6.0f);
      bool sel = app.alarmDaysInput[d];
      bool dFocus = (app.alarmModalRow == 3 && app.alarmFocusedDay == d);
      drawGlassButton(vg, gfx, dx, dayGridY, dayW, dayH, 9.0f, theme,
                      false, false, sel, false, app.settings.ecoMode);
      if (dFocus) gfx.drawFocusOutline(vg, dx - 1.5f, dayGridY - 1.5f, dayW + 3.0f, dayH + 3.0f, 10.0f, 0.95f, theme.primary);
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 12.5f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, sel ? nvgRGB(255, 255, 255) : nvgRGBAf(0.88f, 0.91f, 1.0f, 0.85f));
      nvgText(vg, dx + dayW * 0.5f, dayGridY + dayH * 0.5f, kDayLabels[d], nullptr);
      pushClick(app, dx, dayGridY, dayW, dayH, [&app, d]() {
        app.alarmModalRow = 3;
        app.alarmFocusedDay = d;
        toggleAlarmModalDay(app, d);
      });
    }

    // Row 4: Sound Options (scrollable inside modal)
    float sndTop = dayGridY + dayH + 16.0f;
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.88f));
    nvgText(vg, mx + 20.0f, sndTop,
            app.alarmModalRow == 4 ? "Âm thanh thông báo · ←→ đổi & nghe" : "Âm thanh thông báo", nullptr);

    float sndBoxY = sndTop + 20.0f;
    float sndBoxH = 176.0f;
    gfx.drawFrostedPanel(vg, mx + 20.0f, sndBoxY, mw - 40.0f, sndBoxH, 12.0f,
                         {7.0f / 255.0f, 15.0f / 255.0f, 54.0f / 255.0f, 0.28f},
                         app.alarmModalRow == 4 ? theme.primary.withAlpha(0.55f)
                                                : ColorRGBA{0.65f, 0.71f, 0.99f, 0.18f},
                         1.0f, 0.04f);

    const auto& sndOpts = getAlarmSoundOptions();
    float sItemH = 50.0f;
    float sMaxScroll = std::max(0.0f, float(sndOpts.size()) * (sItemH + 6.0f) - (sndBoxH - 12.0f));
    app.alarmSoundScrollY = std::max(0.0f, std::min(sMaxScroll, app.alarmSoundScrollY));

    nvgSave(vg);
    nvgIntersectScissor(vg, mx + 22.0f, sndBoxY + 4.0f, mw - 44.0f, sndBoxH - 8.0f);
    for (size_t i = 0; i < sndOpts.size(); ++i) {
      const auto& opt = sndOpts[i];
      float sy = sndBoxY + 6.0f + float(i) * (sItemH + 6.0f) - app.alarmSoundScrollY;
      if (sy + sItemH < sndBoxY || sy > sndBoxY + sndBoxH) continue;
      bool active = (app.alarmSoundInput == opt.id);

      drawGlassButton(vg, gfx, mx + 26.0f, sy, mw - 52.0f, sItemH, 10.0f, theme,
                      false, false, active, false, app.settings.ecoMode);
      nvgBeginPath(vg);
      nvgCircle(vg, mx + 42.0f, sy + sItemH * 0.5f, 4.5f);
      nvgFillColor(vg, active ? theme.primary.toNvg(1.0f) : nvgRGBAf(0.5f, 0.55f, 0.97f, 0.35f));
      nvgFill(vg);

      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 13.5f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, mx + 54.0f, sy + 8.0f, opt.name.c_str(), nullptr);

      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 11.0f);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
      drawTruncatedText(vg, mx + 54.0f, sy + 27.0f, mw - 190.0f, opt.description.c_str());

      float tryW = 84.0f, tryH = 28.0f;
      float tryX = mx + mw - 34.0f - tryW;
      float tryY = sy + (sItemH - tryH) * 0.5f;
      gfx.drawFrostedPanel(vg, tryX, tryY, tryW, tryH, 8.0f,
                           {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.45f},
                           {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.24f}, 1.0f, 0.05f);
      drawIcon(vg, IconId::VolumeOn, tryX + 14.0f, tryY + tryH * 0.5f, 12.5f, theme.accent);
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 11.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, tryX + 24.0f, tryY + tryH * 0.5f, "Nghe thử", nullptr);

      AlarmSoundId optId = opt.id;
      pushClick(app, mx + 26.0f, sy, mw - 52.0f - tryW - 10.0f, sItemH, [&app, optId]() {
        app.alarmModalRow = 4;
        app.alarmSoundInput = optId;
        app.audio.playSinglePhrase(optId);
      });
      pushClick(app, tryX, tryY, tryW, tryH, [&app, optId]() { app.audio.playSinglePhrase(optId); });
    }
    nvgRestore(vg);

    // Row 5: Footer Save / Cancel
    float ftrY = my + mh - 56.0f;
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
    nvgText(vg, mx + 20.0f, ftrY + 20.0f, "[START] Lưu nhanh · [B] Hủy", nullptr);

    float saveW = 148.0f, cancelW = 78.0f, btnH = 40.0f;
    float saveX = mx + mw - 20.0f - saveW;
    float cancelX = saveX - 10.0f - cancelW;

    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.82f, 0.86f, 1.0f, 0.9f));
    nvgText(vg, cancelX + cancelW * 0.5f, ftrY + btnH * 0.5f, "Hủy", nullptr);
    if (app.alarmModalRow == 5 && app.alarmModalBtn == 1) {
      gfx.drawFocusOutline(vg, cancelX, ftrY, cancelW, btnH, 10.0f, 0.92f, theme.primary);
    }
    pushClick(app, cancelX, ftrY, cancelW, btnH, [&app]() { app.alarmModalOpen = false; });

    drawGlassButton(vg, gfx, saveX, ftrY, saveW, btnH, 11.0f, theme,
                    true, false, false, false, app.settings.ecoMode);
    if (app.alarmModalRow == 5 && app.alarmModalBtn == 0) {
      gfx.drawFocusOutline(vg, saveX - 2.0f, ftrY - 2.0f, saveW + 4.0f, btnH + 4.0f, 12.0f, 0.95f, theme.primary);
    }
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, saveX + saveW * 0.5f, ftrY + btnH * 0.5f, "Lưu báo thức [A]", nullptr);
    pushClick(app, saveX, ftrY, saveW, btnH, [&app]() { commitNewAlarm(app); });

    nvgRestore(vg);
  }
}

bool handleAlarmsX55(AppRuntime& app, X55Button btn) {
  if (app.alarmModalOpen) {
    if (btn == X55Button::B) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.alarmModalOpen = false;
      return true;
    }
    if (btn == X55Button::START) { commitNewAlarm(app); return true; }
    if (btn == X55Button::SELECT) return false;
    if (btn == X55Button::UP || btn == X55Button::DOWN) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      int delta = (btn == X55Button::UP) ? -1 : 1;
      app.alarmModalRow = (app.alarmModalRow + delta + 6) % 6;
      return true;
    }
    if (btn == X55Button::LEFT || btn == X55Button::RIGHT) {
      int delta = (btn == X55Button::RIGHT) ? 1 : -1;
      if (app.alarmModalRow == 0) adjustAlarmModalTime(app, true, delta);
      else if (app.alarmModalRow == 1) adjustAlarmModalTime(app, false, delta);
      else if (app.alarmModalRow == 2) {
        if (app.settings.buttonSound) app.audio.playUiTick();
        int found = -1;
        for (int p = 0; p < 6; ++p) {
          if (app.alarmLabelInput == kAlarmPresetLabels[p]) { found = p; break; }
        }
        int next = (found == -1) ? 0 : (found + delta + 6) % 6;
        app.alarmLabelInput = kAlarmPresetLabels[next];
      } else if (app.alarmModalRow == 3) {
        if (app.settings.buttonSound) app.audio.playUiTick();
        app.alarmFocusedDay = (app.alarmFocusedDay + delta + 7) % 7;
      } else if (app.alarmModalRow == 4) {
        const auto& opts = getAlarmSoundOptions();
        int idx = 0;
        for (size_t i = 0; i < opts.size(); ++i) {
          if (opts[i].id == app.alarmSoundInput) { idx = int(i); break; }
        }
        int next = (idx + delta + int(opts.size())) % int(opts.size());
        app.alarmSoundInput = opts[next].id;
        app.audio.playSinglePhrase(app.alarmSoundInput);
        // Ensure visible in sound scrollbox
        float itemTop = float(next) * 56.0f;
        if (itemTop < app.alarmSoundScrollY) app.alarmSoundScrollY = itemTop;
        else if (itemTop + 50.0f > app.alarmSoundScrollY + 164.0f) {
          app.alarmSoundScrollY = itemTop + 50.0f - 164.0f;
        }
      } else if (app.alarmModalRow == 5) {
        if (app.settings.buttonSound) app.audio.playUiTick();
        app.alarmModalBtn = (app.alarmModalBtn == 0) ? 1 : 0;
      }
      return true;
    }
    if (btn == X55Button::A) {
      if (app.alarmModalRow == 3) toggleAlarmModalDay(app, app.alarmFocusedDay);
      else if (app.alarmModalRow == 4) app.audio.playSinglePhrase(app.alarmSoundInput);
      else if (app.alarmModalRow == 5) {
        if (app.alarmModalBtn == 0) commitNewAlarm(app);
        else {
          if (app.settings.buttonSound) app.audio.playUiTick();
          app.alarmModalOpen = false;
        }
      } else {
        if (app.settings.buttonSound) app.audio.playUiTick();
        if (app.alarmModalRow < 5) app.alarmModalRow++;
      }
      return true;
    }
    return true;
  }

  if (btn == X55Button::B) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    switchMode(app, AppMode::Clock);
    return true;
  }
  if (btn == X55Button::X) { openCreateAlarmModal(app); return true; }
  if (app.alarms.empty()) {
    if (btn == X55Button::A) { openCreateAlarmModal(app); return true; }
    return false;
  }

  if (btn == X55Button::UP || btn == X55Button::DOWN) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    int delta = (btn == X55Button::UP) ? -1 : 1;
    app.focusedAlarmIdx = (app.focusedAlarmIdx + delta + int(app.alarms.size())) % int(app.alarms.size());
    float rTop = float(app.focusedAlarmIdx / 2) * 136.0f;
    if (rTop < app.alarmsTargetScrollY) app.alarmsTargetScrollY = rTop;
    else if (rTop + 122.0f > app.alarmsTargetScrollY + 380.0f) app.alarmsTargetScrollY = rTop + 122.0f - 380.0f;
    app.alarmsTargetScrollY = std::max(0.0f, std::min(app.alarmsMaxScrollY, app.alarmsTargetScrollY));
    return true;
  }
  if (btn == X55Button::LEFT || btn == X55Button::RIGHT) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    int delta = (btn == X55Button::RIGHT) ? 1 : -1;
    app.focusedAlarmAction = (app.focusedAlarmAction + delta + 3) % 3;
    return true;
  }
  if (btn == X55Button::A) {
    auto& target = app.alarms[app.focusedAlarmIdx];
    if (app.focusedAlarmAction == 0) {
      app.audio.playSinglePhrase(target.sound);
    } else if (app.focusedAlarmAction == 1) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      target.enabled = !target.enabled;
      saveAlarms(app.appDir, app.alarms);
    } else {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.alarms.erase(app.alarms.begin() + app.focusedAlarmIdx);
      saveAlarms(app.appDir, app.alarms);
    }
    return true;
  }
  return false;
}

} // namespace neon85
