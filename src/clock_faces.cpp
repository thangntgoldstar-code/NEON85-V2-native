#include "clock_faces.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace neon85 {

namespace {

constexpr float kPi = 3.14159265358979323846f;

const char* kVietnameseDays[7] = {
    "Chủ Nhật", "Thứ Hai", "Thứ Ba", "Thứ Tư", "Thứ Năm", "Thứ Sáu", "Thứ Bảy",
};

const char* kShortVnDays[7] = {"CN", "T2", "T3", "T4", "T5", "T6", "T7"};

inline float clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }

inline float easeOutExpoish(float t) {
  t = clamp01(t);
  return 1.0f - std::pow(1.0f - t, 3.4f);
}

inline float easeInQuad(float t) {
  t = clamp01(t);
  return t * t;
}

std::string formatDateVietnamese(const struct tm& tmVal) {
  int wday = std::max(0, std::min(6, tmVal.tm_wday));
  char buf[96];
  std::snprintf(buf, sizeof(buf), "%s, %02d Tháng %02d, %d",
                kVietnameseDays[wday], tmVal.tm_mday, tmVal.tm_mon + 1, tmVal.tm_year + 1900);
  return std::string(buf);
}

// 7-Segment lookup & exact 100x106 polygons from ClockFaces.tsx
const bool kSegmentMap[11][7] = {
    {true, true, true, true, true, true, false},     // 0
    {false, true, true, false, false, false, false}, // 1
    {true, true, false, true, true, false, true},    // 2
    {true, true, true, true, false, false, true},    // 3
    {false, true, true, false, false, true, true},   // 4
    {true, false, true, true, false, true, true},    // 5
    {true, false, true, true, true, true, true},     // 6
    {true, true, true, false, false, false, false},  // 7
    {true, true, true, true, true, true, true},      // 8
    {true, true, true, true, false, true, true},     // 9
    {false, false, false, false, false, false, true} // '-'
};

const float kSegmentPolys[7][12] = {
    {11.5f, 10.75f, 19.25f, 3.0f, 80.75f, 3.0f, 88.5f, 10.75f, 80.75f, 18.5f, 19.25f, 18.5f},     // a
    {89.25f, 13.5f, 97.0f, 21.25f, 97.0f, 42.75f, 89.25f, 50.5f, 81.5f, 42.75f, 81.5f, 21.25f},   // b
    {89.25f, 55.5f, 97.0f, 63.25f, 97.0f, 84.75f, 89.25f, 92.5f, 81.5f, 84.75f, 81.5f, 63.25f},   // c
    {11.5f, 95.25f, 19.25f, 87.5f, 80.75f, 87.5f, 88.5f, 95.25f, 80.75f, 103.0f, 19.25f, 103.0f}, // d
    {10.75f, 55.5f, 18.5f, 63.25f, 18.5f, 84.75f, 10.75f, 92.5f, 3.0f, 84.75f, 3.0f, 63.25f},     // e
    {10.75f, 13.5f, 18.5f, 21.25f, 18.5f, 42.75f, 10.75f, 50.5f, 3.0f, 42.75f, 3.0f, 21.25f},     // f
    {11.75f, 53.0f, 19.5f, 45.25f, 80.5f, 45.25f, 88.25f, 53.0f, 80.5f, 60.75f, 19.5f, 60.75f},   // g
};

int segCharIndex(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c == '-') return 10;
  return -1;
}

void drawSevenSegmentDigit(NVGcontext* vg, float x, float y, float w, char ch,
                           ColorRGBA color, bool ecoMode, float alphaMul = 1.0f) {
  int ci = segCharIndex(ch);
  const float sx = w / 100.0f;
  nvgSave(vg);
  nvgTranslate(vg, x, y);
  nvgScale(vg, sx, sx);

  // Dim inactive segments (fillOpacity 0.09)
  for (int s = 0; s < 7; ++s) {
    bool lit = (ci >= 0) ? kSegmentMap[ci][s] : false;
    if (lit) continue;
    nvgBeginPath(vg);
    nvgMoveTo(vg, kSegmentPolys[s][0], kSegmentPolys[s][1]);
    for (int p = 1; p < 6; ++p) {
      nvgLineTo(vg, kSegmentPolys[s][p * 2], kSegmentPolys[s][p * 2 + 1]);
    }
    nvgClosePath(vg);
    nvgFillColor(vg, color.withAlpha(color.a * 0.09f * alphaMul).toNvg());
    nvgFill(vg);
  }

  if (ci >= 0) {
    // Uniform rounded-miter neon halo hugging each lit segment (eliminates centroid-scale offset)
    if (!ecoMode) {
      static constexpr float kHaloWidths[3] = {13.0f, 7.0f, 3.2f};
      static constexpr float kHaloAlphas[3] = {0.07f, 0.14f, 0.24f};
      nvgLineJoin(vg, NVG_ROUND);
      for (int pass = 0; pass < 3; ++pass) {
        for (int s = 0; s < 7; ++s) {
          if (!kSegmentMap[ci][s]) continue;
          nvgBeginPath(vg);
          nvgMoveTo(vg, kSegmentPolys[s][0], kSegmentPolys[s][1]);
          for (int p = 1; p < 6; ++p) {
            nvgLineTo(vg, kSegmentPolys[s][p * 2], kSegmentPolys[s][p * 2 + 1]);
          }
          nvgClosePath(vg);
          nvgStrokeWidth(vg, kHaloWidths[pass]);
          nvgStrokeColor(vg, color.withAlpha(color.a * kHaloAlphas[pass] * alphaMul).toNvg());
          nvgStroke(vg);
        }
      }
      nvgLineJoin(vg, NVG_MITER);
    }

    // Crisp lit segments
    for (int s = 0; s < 7; ++s) {
      if (!kSegmentMap[ci][s]) continue;
      nvgBeginPath(vg);
      nvgMoveTo(vg, kSegmentPolys[s][0], kSegmentPolys[s][1]);
      for (int p = 1; p < 6; ++p) {
        nvgLineTo(vg, kSegmentPolys[s][p * 2], kSegmentPolys[s][p * 2 + 1]);
      }
      nvgClosePath(vg);
      nvgFillColor(vg, color.withAlpha(color.a * alphaMul).toNvg());
      nvgFill(vg);
    }
  }

  nvgRestore(vg);
}

// 5x7 Matrix font exact bit patterns from ClockFaces.tsx
const char* kMatrixFont[10][7] = {
    {"01110", "10001", "10011", "10101", "11001", "10001", "01110"}, // 0
    {"00100", "01100", "00100", "00100", "00100", "00100", "01110"}, // 1
    {"01110", "10001", "00001", "00110", "01000", "10000", "11111"}, // 2
    {"11110", "00001", "00001", "01110", "00001", "00001", "11110"}, // 3
    {"00010", "00110", "01010", "10010", "11111", "00010", "00010"}, // 4
    {"11111", "10000", "11110", "00001", "00001", "10001", "01110"}, // 5
    {"01110", "10000", "11110", "00001", "00001", "10001", "01110"}, // 6
    {"11111", "00001", "00010", "00100", "01000", "01000", "01000"}, // 7
    {"01110", "10001", "10001", "01110", "10001", "10001", "01110"}, // 8
    {"01110", "10001", "10001", "01111", "00001", "00001", "01110"}, // 9
};

struct LightBarSpec {
  int segIdx;
  int subIdx;
  float leftPct;
  float topPct;
  float widthPct;
  float heightPct;
  bool horiz;
};

const LightBarSpec kFallingBars[21] = {
    {0, 0, 0.16f, 0.02f, 0.68f, 0.036f, true},
    {0, 1, 0.19f, 0.066f, 0.62f, 0.036f, true},
    {0, 2, 0.22f, 0.112f, 0.56f, 0.032f, true},
    {1, 0, 0.89f, 0.10f, 0.052f, 0.36f, false},
    {1, 1, 0.82f, 0.13f, 0.052f, 0.33f, false},
    {1, 2, 0.75f, 0.16f, 0.046f, 0.29f, false},
    {2, 0, 0.89f, 0.54f, 0.052f, 0.36f, false},
    {2, 1, 0.82f, 0.54f, 0.052f, 0.33f, false},
    {2, 2, 0.75f, 0.55f, 0.046f, 0.29f, false},
    {3, 0, 0.22f, 0.856f, 0.56f, 0.032f, true},
    {3, 1, 0.19f, 0.898f, 0.62f, 0.036f, true},
    {3, 2, 0.16f, 0.944f, 0.68f, 0.036f, true},
    {4, 0, 0.058f, 0.54f, 0.052f, 0.36f, false},
    {4, 1, 0.128f, 0.54f, 0.052f, 0.33f, false},
    {4, 2, 0.198f, 0.55f, 0.046f, 0.29f, false},
    {5, 0, 0.058f, 0.10f, 0.052f, 0.36f, false},
    {5, 1, 0.128f, 0.13f, 0.052f, 0.33f, false},
    {5, 2, 0.198f, 0.16f, 0.046f, 0.29f, false},
    {6, 0, 0.20f, 0.445f, 0.60f, 0.032f, true},
    {6, 1, 0.17f, 0.484f, 0.66f, 0.036f, true},
    {6, 2, 0.20f, 0.526f, 0.60f, 0.032f, true},
};

const char* kFallingHexPool[8] = {
    "#38bdf8", "#818cf8", "#f472b6", "#fb923c", "#34d399", "#a855f7", "#facc15", "#22d3ee",
};

void drawNeonArcRing(NVGcontext* vg, float cx, float cy, float r, float startAngle,
                     float endAngle, float strokeW, ColorRGBA col, bool ecoMode) {
  if (endAngle <= startAngle + 0.0005f) return;
  if (!ecoMode) {
    nvgLineCap(vg, NVG_ROUND);
    for (int s = 6; s >= 0; --s) {
      float u = float(s) / 6.0f;
      float w = strokeW + 2.0f + u * 20.0f;
      float a = 0.16f * std::exp(-2.8f * u * u);
      nvgBeginPath(vg);
      nvgArc(vg, cx, cy, r, startAngle, endAngle, NVG_CW);
      nvgStrokeWidth(vg, w);
      nvgStrokeColor(vg, col.withAlpha(col.a * a).toNvg());
      nvgStroke(vg);
    }
  }

  nvgBeginPath(vg);
  nvgArc(vg, cx, cy, r, startAngle, endAngle, NVG_CW);
  nvgStrokeWidth(vg, strokeW);
  nvgLineCap(vg, NVG_ROUND);
  nvgStrokeColor(vg, col.toNvg());
  nvgStroke(vg);
}

void drawNeonDot(NVGcontext* vg, float cx, float cy, float r, ColorRGBA col,
                 bool ecoMode, float glowRadius) {
  if (!ecoMode && glowRadius > 1.0f) {
    float rOuter = r + glowRadius * 0.85f;
    NVGpaint gOut = nvgRadialGradient(vg, cx, cy, r * 0.9f, rOuter,
                                      col.withAlpha(col.a * 0.16f).toNvg(),
                                      col.withAlpha(0.0f).toNvg());
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, rOuter);
    nvgFillPaint(vg, gOut);
    nvgFill(vg);

    float rInner = r + glowRadius * 0.40f;
    NVGpaint gIn = nvgRadialGradient(vg, cx, cy, r * 0.7f, rInner,
                                     col.withAlpha(col.a * 0.46f).toNvg(),
                                     col.withAlpha(0.0f).toNvg());
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, rInner);
    nvgFillPaint(vg, gIn);
    nvgFill(vg);
  }
  nvgBeginPath(vg);
  nvgCircle(vg, cx, cy, r);
  nvgFillColor(vg, col.toNvg());
  nvgFill(vg);
}

// Smooth vertical linear-gradient text rendered via clipped bands so NanoVG font glyphs
// match CSS background-clip: text gradients (used by Minimal & GlassCrystal).
void drawVerticalGradientChar(NVGcontext* vg, float x, float y, float ascentTop, float height,
                              const char* str, ColorRGBA topCol, ColorRGBA botCol) {
  constexpr int kBands = 64;
  float bandH = height / float(kBands);
  for (int i = 0; i < kBands; ++i) {
    float t = (float(i) + 0.5f) / float(kBands);
    ColorRGBA c = lerpColor(topCol, botCol, t);
    nvgSave(vg);
    nvgIntersectScissor(vg, x - 140.0f, ascentTop + float(i) * bandH, 280.0f, bandH + 0.8f);
    nvgFillColor(vg, c.toNvg());
    nvgText(vg, x, y, str, nullptr);
    nvgRestore(vg);
  }
}

void drawFlipCard(NVGcontext* vg, GlEffects& gfx, float x, float y, float w, float h,
                  float radius, const std::string& curr, const std::string& prev,
                  float animT, bool hasLabel, const char* label, float fontSize,
                  const PaletteTheme& theme, ColorRGBA cardGlowColor, ColorRGBA labelColor,
                  bool ecoMode) {
  // Ambient drop shadow & neon bloom
  NVGpaint drop = nvgBoxGradient(vg, x, y + 8.0f, w, h, radius, ecoMode ? 18.0f : 38.0f,
                                 nvgRGBAf(0.0f, 0.0f, 0.0f, ecoMode ? 0.55f : 0.72f),
                                 nvgRGBAf(0.0f, 0.0f, 0.0f, 0.0f));
  nvgBeginPath(vg);
  nvgRect(vg, x - 48.0f, y - 34.0f, w + 96.0f, h + 96.0f);
  nvgFillPaint(vg, drop);
  nvgFill(vg);

  if (!ecoMode) {
    gfx.drawNeonGlowBox(vg, x, y, w, h, radius, cardGlowColor, 26.0f, 0.22f);
  }

  // Frosted interior fill
  if (gfx.blurImageHandle() >= 0) {
    NVGpaint bp = nvgImagePattern(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H),
                                  0.0f, gfx.blurImageHandle(), 1.0f);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, radius);
    nvgFillPaint(vg, bp);
    nvgFill(vg);
  }

  float midY = y + h * 0.5f;

  auto drawHalfText = [&](const std::string& txt, bool topHalf, float scaleY, float darken) {
    if (std::abs(scaleY) < 0.02f) return;
    nvgSave(vg);
    nvgIntersectScissor(vg, x, topHalf ? y : midY, w, h * 0.5f);

    // Clip to rounded card
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, radius);
    // Gradient half-card fill
    NVGpaint bg = topHalf
                      ? nvgLinearGradient(vg, x, y, x, midY,
                                          nvgRGBA(13, 24, 77, 232), nvgRGBA(8, 16, 54, 232))
                      : nvgLinearGradient(vg, x, midY, x, y + h,
                                          nvgRGBA(6, 12, 43, 232), nvgRGBA(10, 20, 66, 232));
    nvgFillPaint(vg, bg);
    nvgFill(vg);

    nvgTranslate(vg, x + w * 0.5f, midY);
    nvgScale(vg, 1.0f, scaleY);

    nvgFontFaceId(vg, gfx.fonts().orbitronExtra);
    nvgFontSize(vg, fontSize);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    if (!ecoMode) {
      gfx.drawGlowText(vg, 0.0f, 2.0f, txt.c_str(),
                       {1.0f - darken * 0.35f, 1.0f - darken * 0.35f, 1.0f - darken * 0.35f, 1.0f},
                       cardGlowColor.withAlpha(0.62f * (1.0f - darken)), 14.0f, {0, 0, 0, 0}, 0.0f);
    } else {
      nvgFontBlur(vg, 0.0f);
      nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 1.0f));
      nvgText(vg, 0.0f, 2.0f, txt.c_str(), nullptr);
    }
    nvgRestore(vg);
  };

  bool animating = !ecoMode && animT >= 0.0f && animT < 1.0f && curr != prev;
  if (!animating) {
    drawHalfText(curr, true, 1.0f, 0.0f);
    drawHalfText(curr, false, 1.0f, 0.0f);
  } else {
    // Base static halves: top shows curr, bottom shows prev until covered
    drawHalfText(curr, true, 1.0f, 0.0f);
    drawHalfText(prev, false, 1.0f, 0.0f);

    if (animT < 0.5f) {
      float f = 1.0f - easeInQuad(animT * 2.0f);
      drawHalfText(prev, true, f, (1.0f - f) * 0.45f);
    } else {
      float f = easeOutExpoish((animT - 0.5f) * 2.0f);
      drawHalfText(curr, false, f, (1.0f - f) * 0.35f);
    }
  }

  // Center split bar + latch hinges
  nvgBeginPath(vg);
  nvgRect(vg, x, midY - 1.5f, w, 3.0f);
  nvgFillColor(vg, nvgRGBAf(0.0f, 0.0f, 0.0f, 0.80f));
  nvgFill(vg);

  nvgBeginPath(vg);
  nvgRoundedRect(vg, x + 8.0f, midY - 7.0f, 6.0f, 14.0f, 2.0f);
  nvgRoundedRect(vg, x + w - 14.0f, midY - 7.0f, 6.0f, 14.0f, 2.0f);
  nvgFillColor(vg, nvgRGBA(165, 180, 252, 92));
  nvgFill(vg);

  if (hasLabel && label && label[0] != '\0') {
    nvgFontFaceId(vg, gfx.fonts().orbitronBold);
    nvgFontSize(vg, 12.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, labelColor.toNvg());
    nvgText(vg, x + 14.0f, y + 10.0f, label, nullptr);
  }

  // Outer crisp border
  nvgBeginPath(vg);
  nvgRoundedRect(vg, x + 0.5f, y + 0.5f, w - 1.0f, h - 1.0f, radius);
  nvgStrokeWidth(vg, 1.2f);
  nvgStrokeColor(vg, nvgRGBA(129, 140, 248, 92));
  nvgStroke(vg);
}

} // namespace

void ClockFacesRenderer::render(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                ClockStyle style, bool is24Hour, bool showSeconds, bool ecoMode,
                                const PaletteTheme& theme, float stageTop, float stageBot,
                                float alpha) {
  if (alpha <= 0.005f) return;
  nvgSave(vg);
  nvgGlobalAlpha(vg, alpha);
  const float cx = float(SCREEN_W) * 0.5f;
  const float cy = (stageTop + stageBot) * 0.5f;

  switch (style) {
    case ClockStyle::Analog:
      renderAnalog(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
    case ClockStyle::Segment:
      renderSegment(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
    case ClockStyle::Flip:
      renderFlip(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
    case ClockStyle::Matrix:
      renderMatrix(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
    case ClockStyle::Radar:
      renderRadar(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
    case ClockStyle::GlassDual:
      renderGlassDual(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
    case ClockStyle::GlassCrystal:
      renderGlassCrystal(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
    case ClockStyle::FallingBars:
      renderFallingBars(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
    case ClockStyle::Minimal:
      renderMinimal(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
    case ClockStyle::Digital:
    default:
      renderDigital(vg, gfx, t, is24Hour, showSeconds, ecoMode, theme, cx, cy);
      break;
  }

  nvgRestore(vg);
}

// -----------------------------------------------------------------------------
// 1. GIANT 80S DIGITAL NEON + MIRRORED FLOOR REFLECTION
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderDigital(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                       bool is24Hour, bool showSeconds, bool ecoMode,
                                       const PaletteTheme& theme, float cx, float cy) {
  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  const char* ampm = (h24 >= 12) ? "PM" : "AM";

  char digits[6] = {
      char('0' + dh / 10), char('0' + dh % 10),
      char('0' + t.localTm.tm_min / 10), char('0' + t.localTm.tm_min % 10),
      char('0' + t.localTm.tm_sec / 10), char('0' + t.localTm.tm_sec % 10),
  };
  for (int i = 0; i < 6; ++i) {
    digitalSlots_[i].update(digits[i], t.steadyMs);
  }

  // Matches fontSize: clamp(4.8rem, min(19cqw, 33cqh), 14.5rem) on 1280x720 = 232px
  const float mainSize = 232.0f;
  const float slotW = mainSize * 0.78f;   // 180.96px
  const float colonW = mainSize * 0.38f;  // ~88px incl mx-2
  const float secSize = 79.2f;            // clamp(1.8rem, min(6.2cqw, 11cqh), 5rem)
  const float secSlotW = secSize * 0.78f; // 61.78px

  const float mainRowW = slotW * 4.0f + colonW;
  const bool hasSide = showSeconds || !is24Hour;
  const float sideW = hasSide ? (12.0f + (showSeconds ? secSlotW * 2.0f : 56.0f)) : 0.0f;
  const float totalW = mainRowW + sideW;

  const float reflH = 97.0f; // 13.5cqh
  const float dateH = 38.0f;
  const float mainBaselineY = cy - (reflH + dateH) * 0.36f + mainSize * 0.36f;
  const float startX = cx - totalW * 0.5f;

  const float digitAnimDurMs = ecoMode ? 120.0f : 240.0f;
  auto drawSlotChar = [&](int slotIdx, float sx, float by, float fSize, int fontId,
                          ColorRGBA txtCol, ColorRGBA g1, float b1, ColorRGBA g2, float b2) {
    const auto& sl = digitalSlots_[slotIdx];
    float p = clamp01(float(t.steadyMs - sl.changedAtMs) / digitAnimDurMs);
    nvgFontFaceId(vg, fontId);
    nvgFontSize(vg, fSize);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);

    auto drawCh = [&](char c, float dy, float a, float blurOff) {
      if (a <= 0.01f) return;
      char str[2] = {c, '\0'};
      if (ecoMode) {
        nvgFontBlur(vg, blurOff);
        nvgFillColor(vg, txtCol.withAlpha(txtCol.a * a).toNvg());
        nvgText(vg, sx, by + dy, str, nullptr);
      } else {
        gfx.drawGlowText(vg, sx, by + dy, str,
                         txtCol.withAlpha(txtCol.a * a),
                         g1.withAlpha(g1.a * a), b1 + blurOff,
                         g2.withAlpha(g2.a * a), b2 + blurOff);
      }
    };

    if (p < 0.999f && sl.curr != sl.prev) {
      float ep = easeOutExpoish(p);
      if (!ecoMode) {
        drawCh(sl.prev, -18.0f * ep, 1.0f - ep, 3.0f * ep);
        drawCh(sl.curr, 18.0f * (1.0f - ep), ep, 3.0f * (1.0f - ep));
      } else {
        drawCh(sl.prev, 0.0f, 1.0f - p, 0.0f);
        drawCh(sl.curr, 0.0f, 0.7f + 0.3f * p, 0.0f);
      }
    } else {
      drawCh(sl.curr, 0.0f, 1.0f, 0.0f);
    }
  };

  // Main HH:MM digits
  const ColorRGBA whiteCol = {1.0f, 1.0f, 1.0f, 1.0f};
  const ColorRGBA g1 = theme.primary.withAlpha(0.86f);
  const ColorRGBA g2 = theme.secondary.withAlpha(0.66f);

  float x0 = startX + slotW * 0.5f;
  drawSlotChar(0, x0, mainBaselineY, mainSize, gfx.fonts().orbitronExtra, whiteCol, g1, 14.0f, g2, 32.0f);
  drawSlotChar(1, x0 + slotW, mainBaselineY, mainSize, gfx.fonts().orbitronExtra, whiteCol, g1, 14.0f, g2, 32.0f);

  float colonAlpha = (!ecoMode && (t.localTm.tm_sec % 2 == 1)) ? 0.65f : 1.0f;
  float colonX = startX + slotW * 2.0f + colonW * 0.5f;
  nvgFontFaceId(vg, gfx.fonts().orbitronExtra);
  nvgFontSize(vg, mainSize);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
  if (ecoMode) {
    nvgFontBlur(vg, 0.0f);
    nvgFillColor(vg, theme.primary.withAlpha(colonAlpha).toNvg());
    nvgText(vg, colonX, mainBaselineY - 12.0f, ":", nullptr);
  } else {
    gfx.drawGlowText(vg, colonX, mainBaselineY - 12.0f, ":",
                     theme.primary.withAlpha(colonAlpha),
                     g1.withAlpha(colonAlpha * 0.86f), 14.0f,
                     g2.withAlpha(colonAlpha * 0.66f), 30.0f);
  }

  float mStart = startX + slotW * 2.0f + colonW;
  drawSlotChar(2, mStart + slotW * 0.5f, mainBaselineY, mainSize, gfx.fonts().orbitronExtra, whiteCol, g1, 14.0f, g2, 32.0f);
  drawSlotChar(3, mStart + slotW * 1.5f, mainBaselineY, mainSize, gfx.fonts().orbitronExtra, whiteCol, g1, 14.0f, g2, 32.0f);

  // Side AM/PM & Seconds
  float sideX = startX + mainRowW + 14.0f;
  if (showSeconds) {
    drawSlotChar(4, sideX + secSlotW * 0.5f, mainBaselineY, secSize, gfx.fonts().orbitronBold,
                 theme.accent, theme.accent.withAlpha(0.92f), 10.0f, theme.secondary.withAlpha(0.65f), 20.0f);
    drawSlotChar(5, sideX + secSlotW * 1.5f, mainBaselineY, secSize, gfx.fonts().orbitronBold,
                 theme.accent, theme.accent.withAlpha(0.92f), 10.0f, theme.secondary.withAlpha(0.65f), 20.0f);
  }
  if (!is24Hour) {
    float ampmY = showSeconds ? (mainBaselineY - secSize * 0.88f - 10.0f) : mainBaselineY;
    nvgFontFaceId(vg, gfx.fonts().orbitronBold);
    nvgFontSize(vg, 24.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    if (ecoMode) {
      nvgFontBlur(vg, 0.0f);
      nvgFillColor(vg, theme.primary.toNvg());
      nvgText(vg, sideX + 4.0f, ampmY, ampm, nullptr);
    } else {
      gfx.drawGlowText(vg, sideX + 4.0f, ampmY, ampm, theme.primary,
                       theme.primary.withAlpha(0.8f), 10.0f, {0, 0, 0, 0}, 0.0f);
    }
  }

  // Aligned Mirrored Floor Reflection (97px tall, stepped horizontal alpha strips)
  const float reflTop = mainBaselineY + 8.0f;
  constexpr int kReflStrips = 10;
  float stripH = reflH / float(kReflStrips);
  for (int i = 0; i < kReflStrips; ++i) {
    float frac = (float(i) + 0.5f) / float(kReflStrips);
    float fadeA = (frac < 0.54f)
                      ? (0.48f - (0.48f - 0.18f) * (frac / 0.54f))
                      : (0.18f * (1.0f - (frac - 0.54f) / 0.44f));
    if (fadeA <= 0.005f) continue;

    nvgSave(vg);
    nvgIntersectScissor(vg, startX - 60.0f, reflTop + float(i) * stripH, totalW + 120.0f, stripH + 0.6f);
    nvgTranslate(vg, 0.0f, reflTop);
    nvgScale(vg, 1.0f, -0.6f);

    float drawBaseY = 0.0f;
    nvgFontFaceId(vg, gfx.fonts().orbitronExtra);
    nvgFontSize(vg, mainSize);
    nvgFontBlur(vg, ecoMode ? 1.5f : 3.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
    nvgFillColor(vg, theme.primary.withAlpha(fadeA).toNvg());
    char cbuf[2] = {0, 0};
    cbuf[0] = digits[0]; nvgText(vg, x0, drawBaseY, cbuf, nullptr);
    cbuf[0] = digits[1]; nvgText(vg, x0 + slotW, drawBaseY, cbuf, nullptr);
    nvgFillColor(vg, theme.primary.withAlpha(fadeA * colonAlpha).toNvg());
    nvgText(vg, colonX, drawBaseY - 12.0f, ":", nullptr);
    nvgFillColor(vg, theme.primary.withAlpha(fadeA).toNvg());
    cbuf[0] = digits[2]; nvgText(vg, mStart + slotW * 0.5f, drawBaseY, cbuf, nullptr);
    cbuf[0] = digits[3]; nvgText(vg, mStart + slotW * 1.5f, drawBaseY, cbuf, nullptr);

    if (showSeconds) {
      nvgFontFaceId(vg, gfx.fonts().orbitronBold);
      nvgFontSize(vg, secSize);
      nvgFillColor(vg, theme.accent.withAlpha(fadeA).toNvg());
      cbuf[0] = digits[4]; nvgText(vg, sideX + secSlotW * 0.5f, drawBaseY, cbuf, nullptr);
      cbuf[0] = digits[5]; nvgText(vg, sideX + secSlotW * 1.5f, drawBaseY, cbuf, nullptr);
    }
    nvgRestore(vg);
  }

  // Date string below reflection
  std::string dateStr = formatDateVietnamese(t.localTm);
  float dateY = reflTop + reflH + 22.0f;
  nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
  nvgFontSize(vg, 27.2f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  ColorRGBA dateTxt = hexColor("#eef2ff", 0.95f);
  if (ecoMode) {
    nvgFontBlur(vg, 0.0f);
    nvgFillColor(vg, dateTxt.toNvg());
    nvgText(vg, cx, dateY, dateStr.c_str(), nullptr);
  } else {
    gfx.drawGlowText(vg, cx, dateY, dateStr.c_str(), dateTxt,
                     theme.secondary.withAlpha(0.67f), 11.0f, {0, 0, 0, 0}, 0.0f);
  }
}

// -----------------------------------------------------------------------------
// 2. 7-SEGMENT LCD / VFD DISPLAY
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderSegment(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                       bool is24Hour, bool showSeconds, bool ecoMode,
                                       const PaletteTheme& theme, float cx, float cy) {
  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  const char* ampm = (h24 >= 12) ? "PM" : "AM";
  char hh[2] = {char('0' + dh / 10), char('0' + dh % 10)};
  char mm[2] = {char('0' + t.localTm.tm_min / 10), char('0' + t.localTm.tm_min % 10)};
  char ss[2] = {char('0' + t.localTm.tm_sec / 10), char('0' + t.localTm.tm_sec % 10)};

  const float segW = 171.5f;
  const float segH = segW * 1.06f; // 181.8px
  const float gap = 10.8f;
  const float colonDotW = 20.5f;
  const float colonGap = 27.4f;
  const float colonSlotW = colonDotW + 16.0f;

  const float secW = 84.5f;
  const float secH = secW * 1.06f; // 89.57px
  const float secGap = 7.0f;
  const bool hasSide = showSeconds || !is24Hour;
  const float sideW = hasSide ? (18.0f + (showSeconds ? secW * 2.0f + secGap : 56.0f)) : 0.0f;

  const float totalW = segW * 4.0f + gap * 2.0f + colonSlotW + sideW;
  const float reflH = 90.0f;
  const float segTop = cy - (segH + reflH + 44.0f) * 0.45f;
  float curX = cx - totalW * 0.5f;

  drawSevenSegmentDigit(vg, curX, segTop, segW, hh[0], theme.primary, ecoMode);
  curX += segW + gap;
  drawSevenSegmentDigit(vg, curX, segTop, segW, hh[1], theme.primary, ecoMode);
  curX += segW + gap;

  bool colonLit = ecoMode || (t.localTm.tm_sec % 2 == 0);
  float colonOpacity = colonLit ? 1.0f : 0.16f;
  float cDotX = curX + (colonSlotW - colonDotW) * 0.5f;
  float cTopY = segTop + (segH - colonGap - colonDotW * 2.0f) * 0.5f;
  for (int d = 0; d < 2; ++d) {
    float dy = cTopY + d * (colonDotW + colonGap);
    if (colonLit && !ecoMode) {
      gfx.drawNeonGlowBox(vg, cDotX, dy, colonDotW, colonDotW, 4.0f, theme.accent, 14.0f, 0.72f);
    }
    nvgBeginPath(vg);
    nvgRoundedRect(vg, cDotX, dy, colonDotW, colonDotW, 4.0f);
    nvgFillColor(vg, theme.accent.withAlpha(colonOpacity).toNvg());
    nvgFill(vg);
  }
  curX += colonSlotW;

  drawSevenSegmentDigit(vg, curX, segTop, segW, mm[0], theme.primary, ecoMode);
  curX += segW + gap;
  drawSevenSegmentDigit(vg, curX, segTop, segW, mm[1], theme.primary, ecoMode);
  curX += segW;

  float sideStartX = curX + 16.0f;
  float secTopY = segTop + segH - secH;
  if (showSeconds) {
    drawSevenSegmentDigit(vg, sideStartX, secTopY, secW, ss[0], theme.accent, ecoMode);
    drawSevenSegmentDigit(vg, sideStartX + secW + secGap, secTopY, secW, ss[1], theme.accent, ecoMode);
  }
  if (!is24Hour) {
    float ampmY = showSeconds ? (secTopY - 14.0f) : (segTop + segH - 8.0f);
    nvgFontFaceId(vg, gfx.fonts().orbitronBold);
    nvgFontSize(vg, 28.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    if (ecoMode) {
      nvgFillColor(vg, theme.secondary.toNvg());
      nvgText(vg, sideStartX, ampmY, ampm, nullptr);
    } else {
      gfx.drawGlowText(vg, sideStartX, ampmY, ampm, theme.secondary,
                       theme.secondary.withAlpha(0.5f), 9.0f, {0, 0, 0, 0}, 0.0f);
    }
  }

  // Mirrored VFD Floor Reflection (scaleY -0.58)
  const float reflTop = segTop + segH + 4.0f;
  constexpr int kReflStrips = 8;
  float stripH = reflH / float(kReflStrips);
  for (int i = 0; i < kReflStrips; ++i) {
    float frac = (float(i) + 0.5f) / float(kReflStrips);
    float fadeA = (frac < 0.54f)
                      ? (0.44f - (0.44f - 0.16f) * (frac / 0.54f))
                      : (0.16f * (1.0f - (frac - 0.54f) / 0.44f));
    if (fadeA <= 0.005f) continue;

    nvgSave(vg);
    nvgIntersectScissor(vg, cx - totalW * 0.5f - 20.0f, reflTop + float(i) * stripH, totalW + 40.0f, stripH + 0.6f);
    nvgTranslate(vg, 0.0f, reflTop + segH * 0.58f);
    nvgScale(vg, 1.0f, -0.58f);

    float rx = cx - totalW * 0.5f;
    drawSevenSegmentDigit(vg, rx, 0.0f, segW, hh[0], theme.primary, true, fadeA);
    rx += segW + gap;
    drawSevenSegmentDigit(vg, rx, 0.0f, segW, hh[1], theme.primary, true, fadeA);
    rx += segW + gap;
    float rcX = rx + (colonSlotW - colonDotW) * 0.5f;
    float rcTop = (segH - colonGap - colonDotW * 2.0f) * 0.5f;
    for (int d = 0; d < 2; ++d) {
      nvgBeginPath(vg);
      nvgRoundedRect(vg, rcX, rcTop + d * (colonDotW + colonGap), colonDotW, colonDotW, 4.0f);
      nvgFillColor(vg, theme.accent.withAlpha(colonOpacity * fadeA).toNvg());
      nvgFill(vg);
    }
    rx += colonSlotW;
    drawSevenSegmentDigit(vg, rx, 0.0f, segW, mm[0], theme.primary, true, fadeA);
    rx += segW + gap;
    drawSevenSegmentDigit(vg, rx, 0.0f, segW, mm[1], theme.primary, true, fadeA);
    if (showSeconds) {
      drawSevenSegmentDigit(vg, sideStartX, segH - secH, secW, ss[0], theme.accent, true, fadeA);
      drawSevenSegmentDigit(vg, sideStartX + secW + secGap, segH - secH, secW, ss[1], theme.accent, true, fadeA);
    }
    nvgRestore(vg);
  }

  // Synchronized Wide-Ratio LCD Date + Weekday Strip below reflection
  int wday = std::max(0, std::min(6, t.localTm.tm_wday));
  const char* wdLabel = kVietnameseDays[wday];
  char lcdDate[48];
  std::snprintf(lcdDate, sizeof(lcdDate), "%02d-%02d-%04d",
                t.localTm.tm_mday, t.localTm.tm_mon + 1, t.localTm.tm_year + 1900);

  nvgFontFaceId(vg, gfx.fonts().orbitronBold);
  nvgFontSize(vg, 28.8f);
  float wdW = nvgTextBounds(vg, 0.0f, 0.0f, wdLabel, nullptr, nullptr);
  float dateDigitsW = 0.0f;
  for (int i = 0; lcdDate[i]; ++i) {
    dateDigitsW += (lcdDate[i] == '-') ? 22.0f : 28.0f;
    if (lcdDate[i + 1]) dateDigitsW += 3.0f;
  }
  const float dateRowW = wdW + 20.0f + dateDigitsW;
  const float dateRowY = reflTop + reflH + 22.0f;
  float dx = cx - dateRowW * 0.5f;

  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  if (ecoMode) {
    nvgFillColor(vg, theme.secondary.toNvg());
    nvgText(vg, dx, dateRowY, wdLabel, nullptr);
  } else {
    gfx.drawGlowText(vg, dx, dateRowY, wdLabel, theme.secondary,
                     theme.secondary.withAlpha(0.5f), 8.0f, {0, 0, 0, 0}, 0.0f);
  }
  dx += wdW + 20.0f;

  for (int i = 0; lcdDate[i]; ++i) {
    float dw = (lcdDate[i] == '-') ? 17.6f : 27.5f;
    float dhSeg = dw * 1.06f;
    if (lcdDate[i] == '-') dx += 2.0f;
    drawSevenSegmentDigit(vg, dx, dateRowY - dhSeg * 0.5f, dw, lcdDate[i], theme.accent, ecoMode);
    dx += dw + (lcdDate[i] == '-' ? 5.0f : 3.0f);
  }
}

// -----------------------------------------------------------------------------
// 3. 3D SPLIT-FLAP CALENDAR CLOCK
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderFlip(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                    bool is24Hour, bool showSeconds, bool ecoMode,
                                    const PaletteTheme& theme, float cx, float cy) {
  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  const char* ampm = (h24 >= 12) ? "PM" : "AM";

  char b0[4], b1[4], b2[4];
  std::snprintf(b0, sizeof(b0), "%02d", dh);
  std::snprintf(b1, sizeof(b1), "%02d", t.localTm.tm_min);
  std::snprintf(b2, sizeof(b2), "%02d", t.localTm.tm_sec);
  flipCards_[0].update(b0, t.steadyMs);
  flipCards_[1].update(b1, t.steadyMs);
  flipCards_[2].update(b2, t.steadyMs);

  const float lgW = 345.6f; // 27cqw
  const float lgH = 273.6f; // 38cqh
  const float smW = 156.8f; // 9.8rem
  const float smH = 144.0f; // 20cqh
  const float gap = 20.0f;
  const float colonColW = 16.0f;

  float totalW = lgW * 2.0f + gap * 2.0f + colonColW + (showSeconds ? (gap + smW) : 0.0f);
  float cardTop = cy - (lgH + 54.0f) * 0.5f;
  float x = cx - totalW * 0.5f;

  auto getAnimT = [&](int idx) {
    return clamp01(float(t.steadyMs - flipCards_[idx].changedAtMs) / 420.0f);
  };

  drawFlipCard(vg, gfx, x, cardTop, lgW, lgH, 24.0f, flipCards_[0].curr, flipCards_[0].prev,
               getAnimT(0), true, is24Hour ? "24H" : ampm, 144.0f, theme,
               theme.primary, theme.secondary, ecoMode);
  x += lgW + gap;

  // Colon dots
  float colonX = x + colonColW * 0.5f;
  drawNeonDot(vg, colonX, cardTop + lgH * 0.5f - 16.0f, 8.0f, theme.primary, ecoMode, 10.0f);
  drawNeonDot(vg, colonX, cardTop + lgH * 0.5f + 16.0f, 8.0f, theme.primary, ecoMode, 10.0f);
  x += colonColW + gap;

  drawFlipCard(vg, gfx, x, cardTop, lgW, lgH, 24.0f, flipCards_[1].curr, flipCards_[1].prev,
               getAnimT(1), false, nullptr, 144.0f, theme,
               theme.primary, theme.secondary, ecoMode);
  x += lgW + gap;

  if (showSeconds) {
    float smTop = cardTop + (lgH - smH) * 0.5f;
    drawFlipCard(vg, gfx, x, smTop, smW, smH, 20.0f, flipCards_[2].curr, flipCards_[2].prev,
                 getAnimT(2), true, "SEC", 68.4f, theme,
                 theme.accent, theme.accent, ecoMode);
  }

  // Date row below cards
  float dateY = cardTop + lgH + 34.0f;
  int wday = std::max(0, std::min(6, t.localTm.tm_wday));
  const char* wdLabel = kVietnameseDays[wday];
  char dateNum[48];
  std::snprintf(dateNum, sizeof(dateNum), "%02d / %02d / %04d",
                t.localTm.tm_mday, t.localTm.tm_mon + 1, t.localTm.tm_year + 1900);

  nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
  nvgFontSize(vg, 32.0f);
  float w1 = nvgTextBounds(vg, 0.0f, 0.0f, wdLabel, nullptr, nullptr);
  nvgFontFaceId(vg, gfx.fonts().orbitronExtra);
  nvgFontSize(vg, 36.8f);
  float w2 = nvgTextBounds(vg, 0.0f, 0.0f, dateNum, nullptr, nullptr);

  float sx = cx - (w1 + 20.0f + w2) * 0.5f;
  nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
  nvgFontSize(vg, 32.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  if (ecoMode) {
    nvgFillColor(vg, theme.primary.toNvg());
    nvgText(vg, sx, dateY, wdLabel, nullptr);
  } else {
    gfx.drawGlowText(vg, sx, dateY, wdLabel, theme.primary, theme.primary.withAlpha(0.55f), 12.0f, {0, 0, 0, 0}, 0.0f);
  }

  nvgFontFaceId(vg, gfx.fonts().orbitronExtra);
  nvgFontSize(vg, 36.8f);
  if (ecoMode) {
    nvgFillColor(vg, nvgRGBA(255, 255, 255, 255));
    nvgText(vg, sx + w1 + 20.0f, dateY, dateNum, nullptr);
  } else {
    gfx.drawGlowText(vg, sx + w1 + 20.0f, dateY, dateNum, {1, 1, 1, 1},
                     theme.secondary.withAlpha(0.6f), 14.0f, {0, 0, 0, 0}, 0.0f);
  }
}

// -----------------------------------------------------------------------------
// 4. ANALOG RETRO SYNTHWAVE
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderAnalog(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                      bool is24Hour, bool showSeconds, bool ecoMode,
                                      const PaletteTheme& theme, float cx, float cy) {
  const float size = 489.6f; // min(68cqh, 82cqw)
  const float scale = size / 372.0f;

  float sec = float(t.localTm.tm_sec) + float(t.millis) / 1000.0f;
  float min = float(t.localTm.tm_min) + sec / 60.0f;
  float hr = float(t.localTm.tm_hour % 12) + min / 60.0f;

  float secAng = (sec * 6.0f) * (kPi / 180.0f);
  float minAng = (min * 6.0f) * (kPi / 180.0f);
  float hrAng = (hr * 30.0f) * (kPi / 180.0f);

  float outerR = 158.0f * scale;

  // Outer dial glow
  if (!ecoMode) {
    NVGpaint outGlow = nvgRadialGradient(vg, cx, cy, outerR * 0.85f, outerR + 46.0f,
                                         theme.primary.withAlpha(0.32f).toNvg(),
                                         theme.primary.withAlpha(0.0f).toNvg());
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, outerR + 46.0f);
    nvgFillPaint(vg, outGlow);
    nvgFill(vg);
  }

  nvgSave(vg);
  nvgTranslate(vg, cx - 170.0f * scale, cy - 170.0f * scale);
  nvgScale(vg, scale, scale);

  // Dial radial background + rim stroke
  NVGpaint dialBg = nvgRadialGradient(vg, 170.0f, 170.0f, 0.0f, 158.0f,
                                      nvgRGBA(11, 21, 68, 224), nvgRGBA(3, 7, 28, 250));
  nvgBeginPath(vg);
  nvgCircle(vg, 170.0f, 170.0f, 158.0f);
  nvgFillPaint(vg, dialBg);
  nvgFill(vg);

  NVGpaint rimGrad = nvgLinearGradient(vg, 12.0f, 12.0f, 328.0f, 328.0f,
                                       theme.primary.toNvg(), theme.accent.toNvg());
  nvgBeginPath(vg);
  nvgCircle(vg, 170.0f, 170.0f, 158.0f);
  nvgStrokeWidth(vg, ecoMode ? 2.5f : 4.0f);
  nvgStrokePaint(vg, rimGrad);
  nvgStroke(vg);

  // Inner circle hairline
  nvgBeginPath(vg);
  nvgCircle(vg, 170.0f, 170.0f, 146.0f);
  nvgStrokeWidth(vg, 1.0f);
  nvgStrokeColor(vg, theme.secondary.withAlpha(0.22f).toNvg());
  nvgStroke(vg);

  // 60 dial ticks
  for (int i = 0; i < 60; ++i) {
    bool isHour = (i % 5 == 0);
    float ang = (float(i) * 6.0f * kPi) / 180.0f;
    float rOuter = 144.0f;
    float rInner = isHour ? 125.0f : 136.0f;
    nvgBeginPath(vg);
    nvgMoveTo(vg, 170.0f + rInner * std::sin(ang), 170.0f - rInner * std::cos(ang));
    nvgLineTo(vg, 170.0f + rOuter * std::sin(ang), 170.0f - rOuter * std::cos(ang));
    nvgStrokeWidth(vg, isHour ? 3.4f : 1.4f);
    nvgLineCap(vg, NVG_ROUND);
    nvgStrokeColor(vg, isHour ? theme.primary.withAlpha(0.95f).toNvg()
                              : theme.accent.withAlpha(0.38f).toNvg());
    nvgStroke(vg);
  }

  // 12, 3, 6, 9 numerals
  nvgFontFaceId(vg, gfx.fonts().orbitronBold);
  nvgFontSize(vg, 18.0f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBA(226, 232, 240, 224));
  nvgText(vg, 170.0f, 102.0f, "12", nullptr);
  nvgText(vg, 236.0f, 170.0f, "3", nullptr);
  nvgText(vg, 170.0f, 238.0f, "6", nullptr);
  nvgText(vg, 104.0f, 170.0f, "9", nullptr);

  // Recessed Day-Date Complication Window at (170, 208)
  nvgBeginPath(vg);
  nvgRoundedRect(vg, 106.0f, 193.0f, 128.0f, 26.0f, 6.0f);
  nvgFillColor(vg, nvgRGBA(3, 7, 28, 255));
  nvgFill(vg);
  nvgStrokeWidth(vg, 1.2f);
  nvgStrokeColor(vg, theme.primary.withAlpha(0.55f).toNvg());
  nvgStroke(vg);

  nvgBeginPath(vg);
  nvgMoveTo(vg, 148.0f, 193.0f);
  nvgLineTo(vg, 148.0f, 219.0f);
  nvgStrokeWidth(vg, 1.0f);
  nvgStrokeColor(vg, theme.primary.withAlpha(0.30f).toNvg());
  nvgStroke(vg);

  int wday = std::max(0, std::min(6, t.localTm.tm_wday));
  nvgFontFaceId(vg, gfx.fonts().orbitronBold);
  nvgFontSize(vg, 11.5f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, theme.primary.toNvg());
  nvgText(vg, 127.0f, 206.5f, kShortVnDays[wday], nullptr);

  char ddStr[48];
  std::snprintf(ddStr, sizeof(ddStr), "%02d-%02d-%04d",
                t.localTm.tm_mday, t.localTm.tm_mon + 1, t.localTm.tm_year + 1900);
  nvgFontSize(vg, 11.0f);
  nvgFillColor(vg, nvgRGBA(248, 250, 252, 255));
  nvgText(vg, 191.0f, 206.5f, ddStr, nullptr);

  // Digital Sub-Time at (170, 134)
  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  char subTime[16];
  if (is24Hour) {
    std::snprintf(subTime, sizeof(subTime), "%02d:%02d", dh, t.localTm.tm_min);
  } else {
    std::snprintf(subTime, sizeof(subTime), "%02d:%02d %s", dh, t.localTm.tm_min, h24 >= 12 ? "PM" : "AM");
  }
  nvgFontFaceId(vg, gfx.fonts().orbitronBold);
  nvgFontSize(vg, 13.5f);
  nvgTextLetterSpacing(vg, 1.5f);
  nvgFillColor(vg, theme.accent.toNvg());
  nvgText(vg, 170.0f, 130.0f, subTime, nullptr);
  nvgTextLetterSpacing(vg, 0.0f);

  // Hour hand
  nvgSave(vg);
  nvgTranslate(vg, 170.0f, 170.0f);
  nvgRotate(vg, hrAng);
  nvgLineCap(vg, NVG_ROUND);
  nvgBeginPath(vg); nvgMoveTo(vg, 0.0f, 18.0f); nvgLineTo(vg, 0.0f, -80.0f);
  nvgStrokeWidth(vg, 7.5f); nvgStrokeColor(vg, theme.primary.toNvg()); nvgStroke(vg);
  nvgBeginPath(vg); nvgMoveTo(vg, 0.0f, 14.0f); nvgLineTo(vg, 0.0f, -76.0f);
  nvgStrokeWidth(vg, 2.4f); nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 255)); nvgStroke(vg);
  nvgRestore(vg);

  // Minute hand
  nvgSave(vg);
  nvgTranslate(vg, 170.0f, 170.0f);
  nvgRotate(vg, minAng);
  nvgLineCap(vg, NVG_ROUND);
  nvgBeginPath(vg); nvgMoveTo(vg, 0.0f, 22.0f); nvgLineTo(vg, 0.0f, -114.0f);
  nvgStrokeWidth(vg, 5.2f); nvgStrokeColor(vg, theme.secondary.toNvg()); nvgStroke(vg);
  nvgBeginPath(vg); nvgMoveTo(vg, 0.0f, 18.0f); nvgLineTo(vg, 0.0f, -110.0f);
  nvgStrokeWidth(vg, 1.9f); nvgStrokeColor(vg, nvgRGBA(248, 250, 252, 255)); nvgStroke(vg);
  nvgRestore(vg);

  // Sweeping second hand
  if (showSeconds) {
    nvgSave(vg);
    nvgTranslate(vg, 170.0f, 170.0f);
    nvgRotate(vg, secAng);
    nvgLineCap(vg, NVG_ROUND);
    nvgBeginPath(vg); nvgMoveTo(vg, 0.0f, 34.0f); nvgLineTo(vg, 0.0f, -130.0f);
    nvgStrokeWidth(vg, 2.3f); nvgStrokeColor(vg, theme.accent.toNvg()); nvgStroke(vg);
    nvgRestore(vg);
  }

  // Center cap
  nvgBeginPath(vg);
  nvgCircle(vg, 170.0f, 170.0f, 7.5f);
  nvgFillColor(vg, nvgRGBA(255, 255, 255, 255));
  nvgFill(vg);
  nvgStrokeWidth(vg, 3.2f);
  nvgStrokeColor(vg, theme.primary.toNvg());
  nvgStroke(vg);

  nvgRestore(vg);
}

// -----------------------------------------------------------------------------
// 5. 5x7 LED DOT MATRIX ARCADE
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderMatrix(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                      bool is24Hour, bool showSeconds, bool ecoMode,
                                      const PaletteTheme& theme, float cx, float cy) {
  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  const char* ampm = (h24 >= 12) ? "PM" : "AM";
  int hh[2] = {dh / 10, dh % 10};
  int mm[2] = {t.localTm.tm_min / 10, t.localTm.tm_min % 10};
  int ss[2] = {t.localTm.tm_sec / 10, t.localTm.tm_sec % 10};

  const float dotD = 18.0f;
  const float gap = 6.48f;
  const float digW = 5.0f * dotD + 4.0f * gap; // 115.92px
  const float digH = 7.0f * dotD + 6.0f * gap; // 164.88px
  const float colGap = 30.7f;                  // 2.4cqw

  const float secDotD = 10.08f;
  const float secGap = 4.32f;
  const float secDigW = 5.0f * secDotD + 4.0f * secGap; // 67.68px
  const float secDigH = 7.0f * secDotD + 6.0f * secGap; // 96.48px

  const float colonSlotW = 28.0f;
  const float mainW = digW * 4.0f + colGap * 3.0f + colonSlotW;
  const float secSectionW = showSeconds ? (8.0f + 16.0f + secDigW * 2.0f + 12.0f) : 0.0f;
  const float totalW = mainW + secSectionW;

  const float topY = cy - (digH + 54.0f) * 0.5f;
  float curX = cx - totalW * 0.5f;

  auto drawMatrixChar = [&](int digitVal, float x, float y, float d, float g, ColorRGBA col) {
    int idx = std::max(0, std::min(9, digitVal));
    float rad = d * 0.5f;
    for (int r = 0; r < 7; ++r) {
      for (int c = 0; c < 5; ++c) {
        float dcx = x + float(c) * (d + g) + rad;
        float dcy = y + float(r) * (d + g) + rad;
        bool lit = (kMatrixFont[idx][r][c] == '1');
        if (lit) {
          drawNeonDot(vg, dcx, dcy, rad, col, ecoMode, d * 0.48f);
        } else {
          nvgBeginPath(vg);
          nvgCircle(vg, dcx, dcy, rad);
          nvgFillColor(vg, col.withAlpha(0.094f).toNvg());
          nvgFill(vg);
        }
      }
    }
  };

  drawMatrixChar(hh[0], curX, topY, dotD, gap, theme.primary);
  curX += digW + colGap;
  drawMatrixChar(hh[1], curX, topY, dotD, gap, theme.primary);
  curX += digW + colGap;

  // Colon dots
  bool colonLit = ecoMode || (t.localTm.tm_sec % 2 == 0);
  float cOpacity = colonLit ? 1.0f : 0.16f;
  float colDotX = curX + colonSlotW * 0.5f;
  float colSep = 48.0f;
  for (int i = 0; i < 2; ++i) {
    float cdy = topY + digH * 0.5f + (i == 0 ? -colSep * 0.5f : colSep * 0.5f);
    if (colonLit && !ecoMode) {
      drawNeonDot(vg, colDotX, cdy, 9.6f, theme.accent.withAlpha(cOpacity), false, 14.0f);
    } else {
      nvgBeginPath(vg);
      nvgCircle(vg, colDotX, cdy, 9.6f);
      nvgFillColor(vg, theme.accent.withAlpha(cOpacity).toNvg());
      nvgFill(vg);
    }
  }
  curX += colonSlotW + colGap;

  drawMatrixChar(mm[0], curX, topY, dotD, gap, theme.primary);
  curX += digW + colGap;
  drawMatrixChar(mm[1], curX, topY, dotD, gap, theme.primary);
  curX += digW;

  if (showSeconds) {
    float divX = curX + 14.0f;
    nvgBeginPath(vg);
    nvgMoveTo(vg, divX, topY + (digH - secDigH) * 0.5f - 6.0f);
    nvgLineTo(vg, divX, topY + (digH + secDigH) * 0.5f + 6.0f);
    nvgStrokeWidth(vg, 1.0f);
    nvgStrokeColor(vg, nvgRGBA(129, 140, 248, 52));
    nvgStroke(vg);

    float sx = divX + 16.0f;
    float sy = topY + (digH - secDigH) * 0.5f;
    drawMatrixChar(ss[0], sx, sy, secDotD, secGap, theme.accent);
    drawMatrixChar(ss[1], sx + secDigW + 12.0f, sy, secDotD, secGap, theme.accent);
  }

  // Date & AM/PM below
  std::string dateStr = formatDateVietnamese(t.localTm);
  float dateY = topY + digH + 38.0f;
  nvgFontFaceId(vg, gfx.fonts().orbitronBold);
  nvgFontSize(vg, 26.4f);
  float dw = nvgTextBounds(vg, 0.0f, 0.0f, dateStr.c_str(), nullptr, nullptr);
  float amW = (!is24Hour) ? 46.0f : 0.0f;
  float tx = cx - (dw + amW) * 0.5f;
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  if (ecoMode) {
    nvgFillColor(vg, theme.primary.toNvg());
    nvgText(vg, tx, dateY, dateStr.c_str(), nullptr);
  } else {
    gfx.drawGlowText(vg, tx, dateY, dateStr.c_str(), theme.primary,
                     theme.primary.withAlpha(0.8f), 12.0f, {0, 0, 0, 0}, 0.0f);
  }

  if (!is24Hour) {
    nvgFontSize(vg, 18.0f);
    if (ecoMode) {
      nvgFillColor(vg, theme.accent.toNvg());
      nvgText(vg, tx + dw + 12.0f, dateY, ampm, nullptr);
    } else {
      gfx.drawGlowText(vg, tx + dw + 12.0f, dateY, ampm, theme.accent,
                       theme.accent.withAlpha(0.85f), 10.0f, {0, 0, 0, 0}, 0.0f);
    }
  }
}

// -----------------------------------------------------------------------------
// 6. CYBER ORBITAL RADAR RINGS
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderRadar(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                     bool is24Hour, bool showSeconds, bool ecoMode,
                                     const PaletteTheme& theme, float cx, float cy) {
  const float size = 532.8f; // min(74cqh, 86cqw)
  const float scale = size / 392.0f;

  float secFrac = float(t.localTm.tm_sec) / 60.0f;
  float minFrac = (float(t.localTm.tm_min) + secFrac) / 60.0f;
  float hrFrac = (float(t.localTm.tm_hour % 12) + minFrac) / 12.0f;

  nvgSave(vg);
  nvgTranslate(vg, cx - 180.0f * scale, cy - 180.0f * scale);
  nvgScale(vg, scale, scale);

  // Dashed outer track at r=168
  constexpr int kDashSegs = 92;
  for (int i = 0; i < kDashSegs; i += 2) {
    float a0 = (float(i) / float(kDashSegs)) * 2.0f * kPi;
    float a1 = (float(i) + 0.78f) / float(kDashSegs) * 2.0f * kPi;
    nvgBeginPath(vg);
    nvgArc(vg, 180.0f, 180.0f, 168.0f, a0, a1, NVG_CW);
    nvgStrokeWidth(vg, 1.2f);
    nvgStrokeColor(vg, theme.primary.withAlpha(0.18f).toNvg());
    nvgStroke(vg);
  }

  // Base dim rings
  const float ringR[3] = {142.0f, 121.0f, 100.0f};
  for (float r : ringR) {
    nvgBeginPath(vg);
    nvgCircle(vg, 180.0f, 180.0f, r);
    nvgStrokeWidth(vg, 7.0f);
    nvgStrokeColor(vg, nvgRGBA(129, 140, 248, 36));
    nvgStroke(vg);
  }

  const float startA = -kPi * 0.5f;
  drawNeonArcRing(vg, 180.0f, 180.0f, 100.0f, startA, startA + hrFrac * 2.0f * kPi, 7.5f,
                  theme.secondary, ecoMode);
  drawNeonArcRing(vg, 180.0f, 180.0f, 121.0f, startA, startA + minFrac * 2.0f * kPi, 8.0f,
                  theme.primary, ecoMode);
  if (showSeconds) {
    drawNeonArcRing(vg, 180.0f, 180.0f, 142.0f, startA, startA + secFrac * 2.0f * kPi, 6.0f,
                    theme.accent, ecoMode);
  }

  // Orbiting outer date string + opposite satellite dot (1 full rotation every 10s)
  float orbitRot = ecoMode ? 0.0f : std::fmod(float(t.steadyMs) / 10000.0f, 1.0f) * 2.0f * kPi;
  std::string dateRaw = formatDateVietnamese(t.localTm);
  std::string upperDate;
  upperDate.reserve(dateRaw.size() + 6);
  // Keep UTF-8 intact: convert ASCII a-z and basic display text cleanly
  for (size_t i = 0; i < dateRaw.size(); ++i) {
    char c = dateRaw[i];
    if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    upperDate.push_back(c);
  }
  std::string orbitText = "* " + upperDate + " *";

  // Extract UTF-8 codepoints to lay smoothly along circular radius r=168
  std::vector<std::string> glyphs;
  for (size_t i = 0; i < orbitText.size();) {
    unsigned char uc = static_cast<unsigned char>(orbitText[i]);
    size_t len = (uc < 0x80) ? 1 : ((uc & 0xE0) == 0xC0) ? 2 : ((uc & 0xF0) == 0xE0) ? 3 : 4;
    if (i + len > orbitText.size()) len = orbitText.size() - i;
    glyphs.push_back(orbitText.substr(i, len));
    i += len;
  }

  nvgFontFaceId(vg, gfx.fonts().chakraBold);
  nvgFontSize(vg, 14.0f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  float totalArcAngle = float(glyphs.size()) * 0.062f;
  float baseAngle = kPi * 0.5f + orbitRot; // centered at bottom when orbitRot=0 matching startOffset=50%
  for (size_t gi = 0; gi < glyphs.size(); ++gi) {
    float rel = float(gi) - float(glyphs.size() - 1) * 0.5f;
    float ga = baseAngle + rel * (totalArcAngle / std::max<float>(1.0f, float(glyphs.size())));
    float gx = 180.0f + 168.0f * std::cos(ga);
    float gy = 180.0f + 168.0f * std::sin(ga);
    nvgSave(vg);
    nvgTranslate(vg, gx, gy);
    nvgRotate(vg, ga + kPi * 0.5f);
    if (!ecoMode) {
      nvgFontBlur(vg, 2.5f);
      nvgFillColor(vg, theme.primary.withAlpha(0.32f).toNvg());
      nvgText(vg, 0.0f, 0.0f, glyphs[gi].c_str(), nullptr);
    }
    nvgFontBlur(vg, 0.0f);
    nvgFillColor(vg, theme.primary.toNvg());
    nvgText(vg, 0.0f, 0.0f, glyphs[gi].c_str(), nullptr);
    nvgRestore(vg);
  }

  // Opposite satellite dot
  float satA = -kPi * 0.5f + orbitRot;
  drawNeonDot(vg, 180.0f + 168.0f * std::cos(satA), 180.0f + 168.0f * std::sin(satA),
              3.4f, theme.accent, ecoMode, 8.0f);

  nvgRestore(vg);

  // Center Numerals
  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  char hhmm[8];
  std::snprintf(hhmm, sizeof(hhmm), "%02d:%02d", dh, t.localTm.tm_min);
  char ssStr[4];
  std::snprintf(ssStr, sizeof(ssStr), "%02d", t.localTm.tm_sec);

  if (!is24Hour) {
    nvgFontFaceId(vg, gfx.fonts().orbitronBold);
    nvgFontSize(vg, 16.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, theme.primary.toNvg());
    nvgText(vg, cx, cy - 42.0f, h24 >= 12 ? "PM" : "AM", nullptr);
  }

  nvgFontFaceId(vg, gfx.fonts().orbitronExtra);
  nvgFontSize(vg, 73.6f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  float slot = 73.6f * 0.78f;
  float colSlot = 73.6f * 0.34f;
  float wHHMM = slot * 4.0f + colSlot;
  float tx = cx - wHHMM * 0.5f;
  auto drawCenteredChar = [&](const char* s, float px, float py, ColorRGBA c) {
    if (ecoMode) {
      nvgFontBlur(vg, 0.0f);
      nvgFillColor(vg, c.toNvg());
      nvgText(vg, px, py, s, nullptr);
    } else {
      gfx.drawGlowText(vg, px, py, s, c, theme.primary.withAlpha(0.8f), 16.0f, {0, 0, 0, 0}, 0.0f);
    }
  };
  char cb[2] = {0, 0};
  cb[0] = hhmm[0]; drawCenteredChar(cb, tx + slot * 0.5f, cy, {1, 1, 1, 1});
  cb[0] = hhmm[1]; drawCenteredChar(cb, tx + slot * 1.5f, cy, {1, 1, 1, 1});
  drawCenteredChar(":", tx + slot * 2.0f + colSlot * 0.5f, cy - 3.0f, theme.primary);
  cb[0] = hhmm[3]; drawCenteredChar(cb, tx + slot * 2.5f + colSlot, cy, {1, 1, 1, 1});
  cb[0] = hhmm[4]; drawCenteredChar(cb, tx + slot * 3.5f + colSlot, cy, {1, 1, 1, 1});

  if (showSeconds) {
    nvgFontFaceId(vg, gfx.fonts().orbitronBold);
    nvgFontSize(vg, 32.0f);
    float sSlot = 32.0f * 0.78f;
    nvgFillColor(vg, theme.accent.toNvg());
    cb[0] = ssStr[0]; nvgText(vg, cx - sSlot * 0.5f, cy + 44.0f, cb, nullptr);
    cb[0] = ssStr[1]; nvgText(vg, cx + sSlot * 0.5f, cy + 44.0f, cb, nullptr);
  }
}

// -----------------------------------------------------------------------------
// 7. TRANSLUCENT DUAL GLASS WIDGET
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderGlassDual(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                         bool is24Hour, bool showSeconds, bool ecoMode,
                                         const PaletteTheme& theme, float cx, float cy) {
  const float cardW = 920.0f;
  const float cardH = 332.0f;
  const float cardX = cx - cardW * 0.5f;
  const float cardY = cy - cardH * 0.5f;
  const float radius = 34.0f;

  // Frosted panel matching bg-black/[0.04] + crisp rim + upper-left sheen
  gfx.drawFrostedPanel(vg, cardX, cardY, cardW, cardH, radius,
                       {0.0f, 0.0f, 0.0f, 0.04f},
                       {1.0f, 1.0f, 1.0f, 0.20f}, 0.8f, 0.20f,
                       {0, 0, 0, 0}, 0.0f, 0.10f, 0.16f);

  // Subtle top-left bevel sheen
  nvgSave(vg);
  NVGpaint bevel = nvgLinearGradient(vg, cardX, cardY, cardX + cardW * 0.45f, cardY + cardH * 0.55f,
                                     nvgRGBAf(1.0f, 1.0f, 1.0f, 0.06f),
                                     nvgRGBAf(1.0f, 1.0f, 1.0f, 0.0f));
  nvgBeginPath(vg);
  nvgRoundedRect(vg, cardX, cardY, cardW, cardH, radius);
  nvgFillPaint(vg, bevel);
  nvgFill(vg);
  nvgRestore(vg);

  // Left: Digital Time & Unboxed Date
  const float leftX = cardX + 40.0f;
  int wday = std::max(0, std::min(6, t.localTm.tm_wday));
  const char* dayName = kVietnameseDays[wday];

  std::string upperDay = dayName;
  for (size_t i = 0; i < upperDay.size(); ++i) {
    if (upperDay[i] >= 'a' && upperDay[i] <= 'z') upperDay[i] = char(upperDay[i] - 'a' + 'A');
  }

  nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
  nvgFontSize(vg, 12.0f);
  nvgTextLetterSpacing(vg, 2.2f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.80f));
  nvgText(vg, leftX, cardY + 34.0f, upperDay.c_str(), nullptr);
  nvgTextLetterSpacing(vg, 0.0f);

  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  char hhmm[8];
  std::snprintf(hhmm, sizeof(hhmm), "%02d:%02d", dh, t.localTm.tm_min);
  char ssStr[4];
  std::snprintf(ssStr, sizeof(ssStr), "%02d", t.localTm.tm_sec);

  const float digSize = 140.8f;
  const float slot = digSize * 0.64f;
  const float colW = digSize * 0.26f;
  const float baseY = cardY + 168.0f;

  nvgFontFaceId(vg, gfx.fonts().jakartaMedium);
  nvgFontSize(vg, digSize);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);

  auto drawGlassCh = [&](float px, float py, const char* ch, float a = 1.0f) {
    if (!ecoMode) {
      nvgFontBlur(vg, 10.0f);
      nvgFillColor(vg, nvgRGBAf(0.01f, 0.02f, 0.08f, 0.36f * a));
      nvgText(vg, px, py + 4.0f, ch, nullptr);
    }
    nvgFontBlur(vg, 0.0f);
    nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, a));
    nvgText(vg, px, py, ch, nullptr);
  };

  char cb[2] = {0, 0};
  cb[0] = hhmm[0]; drawGlassCh(leftX + slot * 0.5f, baseY, cb);
  cb[0] = hhmm[1]; drawGlassCh(leftX + slot * 1.5f, baseY, cb);
  drawGlassCh(leftX + slot * 2.0f + colW * 0.5f, baseY - 6.0f, ":", 0.90f);
  cb[0] = hhmm[3]; drawGlassCh(leftX + slot * 2.5f + colW, baseY, cb);
  cb[0] = hhmm[4]; drawGlassCh(leftX + slot * 3.5f + colW, baseY, cb);

  float sideX = leftX + slot * 4.0f + colW + 12.0f;
  if (showSeconds) {
    nvgFontFaceId(vg, gfx.fonts().jakartaMedium);
    nvgFontSize(vg, 24.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
    float ssSlot = 24.0f * 0.64f;
    nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.85f));
    cb[0] = ssStr[0]; nvgText(vg, sideX + ssSlot * 0.5f, baseY - 4.0f, cb, nullptr);
    cb[0] = ssStr[1]; nvgText(vg, sideX + ssSlot * 1.5f, baseY - 4.0f, cb, nullptr);
  }
  if (!is24Hour) {
    nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
    nvgFontSize(vg, 18.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    nvgFillColor(vg, theme.primary.toNvg());
    nvgText(vg, sideX, baseY - (showSeconds ? 32.0f : 4.0f), h24 >= 12 ? "PM" : "AM", nullptr);
  }

  // Date details below left digits
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
  nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
  nvgFontSize(vg, 24.0f);
  nvgFillColor(vg, nvgRGBA(255, 255, 255, 255));
  nvgText(vg, leftX, cardY + 190.0f, dayName, nullptr);

  char fullDateOnly[48];
  std::snprintf(fullDateOnly, sizeof(fullDateOnly), "%02d Tháng %02d, %d",
                t.localTm.tm_mday, t.localTm.tm_mon + 1, t.localTm.tm_year + 1900);
  nvgFontFaceId(vg, gfx.fonts().jakartaMedium);
  nvgFontSize(vg, 18.0f);
  nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.85f));
  nvgText(vg, leftX, cardY + 224.0f, fullDateOnly, nullptr);

  int tzHrs = t.gmtoffMinutes / 60;
  char utcBuf[24];
  std::snprintf(utcBuf, sizeof(utcBuf), "UTC%s%d", tzHrs >= 0 ? "+" : "-", std::abs(tzHrs));
  nvgFontSize(vg, 12.0f);
  nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.70f));
  nvgText(vg, leftX, cardY + 252.0f, utcBuf, nullptr);

  // Right: Crystal-Clear Transparent Analog Dial (268x268)
  const float dialSize = 268.0f;
  const float dScale = dialSize / 240.0f;
  const float dialCx = cardX + cardW - 40.0f - dialSize * 0.5f;
  const float dialCy = cy;

  float sec = float(t.localTm.tm_sec) + float(t.millis) / 1000.0f;
  float min = float(t.localTm.tm_min) + sec / 60.0f;
  float hr = float(h24 % 12) + min / 60.0f;

  nvgSave(vg);
  nvgTranslate(vg, dialCx - 120.0f * dScale, dialCy - 120.0f * dScale);
  nvgScale(vg, dScale, dScale);

  nvgBeginPath(vg);
  nvgCircle(vg, 120.0f, 120.0f, 112.0f);
  nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.01f));
  nvgFill(vg);
  nvgStrokeWidth(vg, 0.75f);
  nvgStrokeColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.26f));
  nvgStroke(vg);

  for (int i = 0; i < 60; ++i) {
    bool isHour = (i % 5 == 0);
    float ang = (float(i) * 6.0f * kPi) / 180.0f;
    float rOuter = 104.0f;
    float rInner = isHour ? 90.0f : 98.0f;
    nvgBeginPath(vg);
    nvgMoveTo(vg, 120.0f + rInner * std::sin(ang), 120.0f - rInner * std::cos(ang));
    nvgLineTo(vg, 120.0f + rOuter * std::sin(ang), 120.0f - rOuter * std::cos(ang));
    nvgStrokeWidth(vg, isHour ? 2.4f : 1.0f);
    nvgLineCap(vg, NVG_ROUND);
    nvgStrokeColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, isHour ? 0.95f : 0.42f));
    nvgStroke(vg);
  }

  nvgSave(vg);
  nvgTranslate(vg, 120.0f, 120.0f);
  nvgRotate(vg, (hr * 30.0f) * (kPi / 180.0f));
  nvgLineCap(vg, NVG_ROUND);
  nvgBeginPath(vg); nvgMoveTo(vg, 0.0f, 10.0f); nvgLineTo(vg, 0.0f, -52.0f);
  nvgStrokeWidth(vg, 5.2f); nvgStrokeColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.96f)); nvgStroke(vg);
  nvgRestore(vg);

  nvgSave(vg);
  nvgTranslate(vg, 120.0f, 120.0f);
  nvgRotate(vg, (min * 6.0f) * (kPi / 180.0f));
  nvgLineCap(vg, NVG_ROUND);
  nvgBeginPath(vg); nvgMoveTo(vg, 0.0f, 14.0f); nvgLineTo(vg, 0.0f, -78.0f);
  nvgStrokeWidth(vg, 3.6f); nvgStrokeColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.96f)); nvgStroke(vg);
  nvgRestore(vg);

  if (showSeconds) {
    nvgSave(vg);
    nvgTranslate(vg, 120.0f, 120.0f);
    nvgRotate(vg, (sec * 6.0f) * (kPi / 180.0f));
    nvgLineCap(vg, NVG_ROUND);
    nvgBeginPath(vg); nvgMoveTo(vg, 0.0f, 22.0f); nvgLineTo(vg, 0.0f, -90.0f);
    nvgStrokeWidth(vg, 1.9f); nvgStrokeColor(vg, theme.accent.toNvg()); nvgStroke(vg);
    nvgRestore(vg);
  }

  nvgBeginPath(vg);
  nvgCircle(vg, 120.0f, 120.0f, 5.5f);
  nvgFillColor(vg, theme.accent.toNvg());
  nvgFill(vg);
  nvgStrokeWidth(vg, 1.6f);
  nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 255));
  nvgStroke(vg);

  nvgRestore(vg);
}

// -----------------------------------------------------------------------------
// 8. CRYSTAL TRANSLUCENT GLASS (Sweep Gradient + Hairline Progress)
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderGlassCrystal(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                            bool is24Hour, bool showSeconds, bool ecoMode,
                                            const PaletteTheme& theme, float cx, float cy) {
  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  char hhmm[8], ssStr[4];
  std::snprintf(hhmm, sizeof(hhmm), "%02d:%02d", dh, t.localTm.tm_min);
  std::snprintf(ssStr, sizeof(ssStr), "%02d", t.localTm.tm_sec);

  const float digSize = 232.0f; // clamp(5rem, min(20cqw, 34cqh), 14.5rem)
  const float slot = digSize * 0.64f;
  const float colW = digSize * 0.26f;
  const float mainW = slot * 4.0f + colW;
  const float secSize = 67.2f;
  const float secSlot = secSize * 0.64f;
  const bool hasSide = showSeconds || !is24Hour;
  const float sideW = hasSide ? (16.0f + (showSeconds ? secSlot * 2.0f : 56.0f)) : 0.0f;
  const float contentW = std::max(416.0f, mainW + sideW);
  const float cardW = contentW + 112.0f;
  const float cardH = 380.0f;
  const float cardX = cx - cardW * 0.5f;
  const float cardY = cy - cardH * 0.5f;
  const float radius = 34.0f;

  gfx.drawFrostedPanel(vg, cardX, cardY, cardW, cardH, radius,
                       {0.0f, 0.0f, 0.0f, 0.04f},
                       {1.0f, 1.0f, 1.0f, 0.20f}, 0.8f, 0.20f,
                       {0, 0, 0, 0}, 0.0f, 0.08f, 0.16f);

  // Subtle upper-rim optical glass reflection
  nvgSave(vg);
  NVGpaint bevel = nvgLinearGradient(vg, cardX, cardY, cardX + cardW * 0.44f, cardY + cardH * 0.44f,
                                     nvgRGBAf(1.0f, 1.0f, 1.0f, 0.06f),
                                     nvgRGBAf(1.0f, 1.0f, 1.0f, 0.0f));
  nvgBeginPath(vg);
  nvgRoundedRect(vg, cardX, cardY, cardW, cardH, radius);
  nvgFillPaint(vg, bevel);
  nvgFill(vg);
  nvgRestore(vg);

  int wday = std::max(0, std::min(6, t.localTm.tm_wday));
  std::string upperDay = kVietnameseDays[wday];
  for (size_t i = 0; i < upperDay.size(); ++i) {
    if (upperDay[i] >= 'a' && upperDay[i] <= 'z') upperDay[i] = char(upperDay[i] - 'a' + 'A');
  }

  nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
  nvgFontSize(vg, 14.0f);
  nvgTextLetterSpacing(vg, 3.2f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.90f));
  nvgText(vg, cx, cardY + 34.0f, upperDay.c_str(), nullptr);
  nvgTextLetterSpacing(vg, 0.0f);

  float sweepFrac = showSeconds
                        ? clamp01((float(t.localTm.tm_sec) + float(t.millis) / 1000.0f) / 60.0f)
                        : 1.0f;

  const float fullDigitSpanW = mainW + sideW;
  const float digStartX = cx - fullDigitSpanW * 0.5f;
  const float baseY = cardY + 234.0f;

  // Multi-stop smooth horizontal sweep gradient via fine scissor strips across digits
  constexpr int kSweepSlices = 96;
  float sliceW = fullDigitSpanW / float(kSweepSlices);
  float midStop = sweepFrac * 0.55f;
  float featherEnd = std::min(1.0f, sweepFrac + 0.10f);

  auto sweepColorAt = [&](float u) -> ColorRGBA {
    ColorRGBA whiteStop = {1.0f, 1.0f, 1.0f, 0.95f};
    ColorRGBA dimStop = {1.0f, 1.0f, 1.0f, 0.52f};
    if (u <= sweepFrac) {
      if (midStop > 0.002f && u <= midStop) {
        return lerpColor(whiteStop, theme.primary, clamp01(u / midStop));
      }
      return lerpColor(theme.primary, theme.accent,
                       clamp01((u - midStop) / std::max(0.002f, sweepFrac - midStop)));
    } else if (u <= featherEnd) {
      return lerpColor(theme.accent, dimStop,
                       clamp01((u - sweepFrac) / std::max(0.002f, featherEnd - sweepFrac)));
    }
    return dimStop;
  };

  for (int si = 0; si < kSweepSlices; ++si) {
    float sx = digStartX + float(si) * sliceW;
    float u = (float(si) + 0.5f) / float(kSweepSlices);
    ColorRGBA col = sweepColorAt(u);

    nvgSave(vg);
    nvgIntersectScissor(vg, sx - 0.5f, cardY + 52.0f, sliceW + 1.0f, 250.0f);

    nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
    nvgFontSize(vg, digSize);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
    nvgFillColor(vg, col.toNvg());
    char cb[2] = {0, 0};
    cb[0] = hhmm[0]; nvgText(vg, digStartX + slot * 0.5f, baseY, cb, nullptr);
    cb[0] = hhmm[1]; nvgText(vg, digStartX + slot * 1.5f, baseY, cb, nullptr);
    nvgText(vg, digStartX + slot * 2.0f + colW * 0.5f, baseY - 12.0f, ":", nullptr);
    cb[0] = hhmm[3]; nvgText(vg, digStartX + slot * 2.5f + colW, baseY, cb, nullptr);
    cb[0] = hhmm[4]; nvgText(vg, digStartX + slot * 3.5f + colW, baseY, cb, nullptr);

    if (showSeconds) {
      nvgFontSize(vg, secSize);
      float sxPos = digStartX + mainW + 16.0f;
      cb[0] = ssStr[0]; nvgText(vg, sxPos + secSlot * 0.5f, baseY - 8.0f, cb, nullptr);
      cb[0] = ssStr[1]; nvgText(vg, sxPos + secSlot * 1.5f, baseY - 8.0f, cb, nullptr);
    }

    nvgRestore(vg);
  }

  if (!is24Hour) {
    nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
    nvgFontSize(vg, 24.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    nvgFillColor(vg, theme.primary.toNvg());
    nvgText(vg, digStartX + mainW + 16.0f, baseY - (showSeconds ? 76.0f : 12.0f),
            h24 >= 12 ? "PM" : "AM", nullptr);
  }

  // Translucent Seconds Progress Hairline (416px x 2.5px)
  const float barW = 416.0f;
  const float barX = cx - barW * 0.5f;
  const float barY = cardY + 286.0f;
  nvgBeginPath(vg);
  nvgRoundedRect(vg, barX, barY, barW, 2.5f, 1.25f);
  nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.25f));
  nvgFill(vg);

  float fillW = std::max(3.0f, barW * sweepFrac);
  NVGpaint barGrad = nvgLinearGradient(vg, barX, barY, barX + fillW, barY,
                                       theme.primary.toNvg(), theme.accent.toNvg());
  nvgBeginPath(vg);
  nvgRoundedRect(vg, barX, barY, fillW, 2.5f, 1.25f);
  nvgFillPaint(vg, barGrad);
  nvgFill(vg);

  // Bottom Date
  char fullDateOnly[48];
  std::snprintf(fullDateOnly, sizeof(fullDateOnly), "%02d Tháng %02d, %d",
                t.localTm.tm_mday, t.localTm.tm_mon + 1, t.localTm.tm_year + 1900);
  nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
  nvgFontSize(vg, 20.0f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.90f));
  nvgText(vg, cx, cardY + 314.0f, fullDateOnly, nullptr);
}

// -----------------------------------------------------------------------------
// 9. FALLING LUMINOUS MULTI-COLOR LIGHT BARS
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderFallingBars(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                           bool is24Hour, bool showSeconds, bool ecoMode,
                                           const PaletteTheme& theme, float cx, float cy) {
  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  const char* ampm = (h24 >= 12) ? "PM" : "AM";
  char digits[6] = {
      char('0' + dh / 10), char('0' + dh % 10),
      char('0' + t.localTm.tm_min / 10), char('0' + t.localTm.tm_min % 10),
      char('0' + t.localTm.tm_sec / 10), char('0' + t.localTm.tm_sec % 10),
  };
  for (int i = 0; i < 6; ++i) {
    fallingSlots_[i].update(digits[i], t.steadyMs);
  }

  const float lgW = 156.8f; // 9.8rem
  const float lgH = 243.2f; // 15.2rem
  const float gap = 18.0f;  // 1.4cqw
  const float colonColW = 30.0f;
  const float smW = 76.8f;  // 4.8rem
  const float smH = 120.0f; // 7.5rem
  const float smGap = 9.6f;

  const bool hasSide = showSeconds || !is24Hour;
  const float sideW = hasSide ? (14.0f + (showSeconds ? smW * 2.0f + smGap : 52.0f)) : 0.0f;
  const float totalW = lgW * 4.0f + gap * 2.0f + colonColW + gap * 2.0f + sideW;
  const float topY = cy - (lgH + 54.0f) * 0.5f;

  ColorRGBA pool[11];
  pool[0] = theme.primary;
  pool[1] = theme.accent;
  pool[2] = theme.secondary;
  for (int k = 0; k < 8; ++k) pool[3 + k] = hexColor(kFallingHexPool[k]);

  auto drawBarsForChar = [&](char c, int slotOffset, float x, float y, float w, float h,
                             float yOffsetBase, float alphaScale, float scaleYMul,
                             int dirPhase, float elapsedSec) {
    int ci = segCharIndex(c);
    if (ci < 0 || ci > 9) return;

    int litCount = 0;
    for (int i = 0; i < 21; ++i) {
      if (kSegmentMap[ci][kFallingBars[i].segIdx]) litCount++;
    }

    int litIdx = 0;
    for (int i = 0; i < 21; ++i) {
      const auto& b = kFallingBars[i];
      if (!kSegmentMap[ci][b.segIdx]) continue;

      const ColorRGBA& c1 = pool[(litIdx + slotOffset * 2 + b.subIdx) % 11];
      const ColorRGBA& c2 = pool[(litIdx + slotOffset * 2 + b.subIdx + 3) % 11];

      float bx = x + b.leftPct * w;
      float bw = b.widthPct * w;
      float bh = b.heightPct * h;
      float barY = y + b.topPct * h;
      float barAlpha = 0.94f * alphaScale;
      float syMul = scaleYMul;

      if (dirPhase != 0 && !ecoMode) {
        if (dirPhase > 0) {
          // Enter
          float fallInDist = 90.0f + float((litIdx * 19) % 75);
          float delay = float(litIdx % 7) * 0.024f + float(b.subIdx) * 0.015f;
          float p = clamp01((elapsedSec - delay) / 0.46f);
          float ep = easeOutExpoish(p);
          barY -= fallInDist * (1.0f - ep);
          barAlpha = 0.94f * ep;
          syMul = 1.0f + (1.0f - ep) * (b.horiz ? 0.45f : 0.25f);
        } else {
          // Exit
          float fallOutDist = 95.0f + float((litIdx * 23) % 85);
          float delay = float((litCount - 1 - litIdx) % 6) * 0.018f;
          float p = clamp01((elapsedSec - delay) / 0.38f);
          float ep = easeInQuad(p);
          barY += fallOutDist * ep;
          barAlpha = 0.94f * (1.0f - ep);
          syMul = 1.0f + ep * (b.horiz ? 0.55f : 0.30f);
        }
      } else {
        barY += yOffsetBase;
      }

      if (barAlpha > 0.01f) {
        float effH = bh * syMul;
        float effY = barY + (bh - effH) * 0.5f;
        float rad = std::min(bw, effH) * 0.5f;
        if (!ecoMode) {
          gfx.drawNeonGlowBox(vg, bx, effY, bw, effH, rad, c1.withAlpha(barAlpha), 14.0f, 0.55f);
        }
        NVGpaint bg = b.horiz
                          ? nvgLinearGradient(vg, bx, effY, bx + bw, effY,
                                              c1.withAlpha(barAlpha).toNvg(), c2.withAlpha(barAlpha).toNvg())
                          : nvgLinearGradient(vg, bx, effY, bx, effY + effH,
                                              c1.withAlpha(barAlpha).toNvg(), c2.withAlpha(barAlpha).toNvg());
        nvgBeginPath(vg);
        nvgRoundedRect(vg, bx, effY, bw, effH, rad);
        nvgFillPaint(vg, bg);
        nvgFill(vg);
      }

      litIdx++;
    }
  };

  auto drawSlot = [&](int slotIdx, float x, float y, float w, float h) {
    const auto& sl = fallingSlots_[slotIdx];
    float elapsedSec = float(t.steadyMs - sl.changedAtMs) / 1000.0f;
    float maxAnimSec = ecoMode ? 0.14f : 0.62f;
    if (sl.curr != sl.prev && elapsedSec < maxAnimSec) {
      if (ecoMode) {
        drawBarsForChar(sl.curr, slotIdx, x, y, w, h, 0.0f, clamp01(elapsedSec / 0.14f), 1.0f, 0, elapsedSec);
      } else {
        drawBarsForChar(sl.prev, slotIdx, x, y, w, h, 0.0f, 1.0f, 1.0f, -1, elapsedSec);
        drawBarsForChar(sl.curr, slotIdx, x, y, w, h, 0.0f, 1.0f, 1.0f, 1, elapsedSec);
      }
    } else {
      drawBarsForChar(sl.curr, slotIdx, x, y, w, h, 0.0f, 1.0f, 1.0f, 0, elapsedSec);
    }
  };

  float x = cx - totalW * 0.5f;
  drawSlot(0, x, topY, lgW, lgH);
  x += lgW + gap;
  drawSlot(1, x, topY, lgW, lgH);
  x += lgW + gap;

  // Colon bars
  bool colonLit = ecoMode || (t.localTm.tm_sec % 2 == 0);
  float cOp = colonLit ? 0.95f : 0.20f;
  float cbW = 17.3f, cbH = 16.5f;
  float cbx = x + (colonColW - cbW) * 0.5f;
  for (int i = 0; i < 2; ++i) {
    float cby = topY + lgH * 0.5f + (i == 0 ? -24.0f - cbH * 0.5f : 24.0f - cbH * 0.5f);
    if (colonLit && !ecoMode) {
      gfx.drawNeonGlowBox(vg, cbx, cby, cbW, cbH, cbW * 0.5f,
                          (i == 0 ? theme.primary : theme.accent).withAlpha(cOp), 14.0f, 0.6f);
    }
    NVGpaint cg = nvgLinearGradient(
        vg, cbx, cby, cbx, cby + cbH,
        (i == 0 ? theme.primary : theme.accent).withAlpha(cOp).toNvg(),
        (i == 0 ? theme.accent : theme.secondary).withAlpha(cOp).toNvg());
    nvgBeginPath(vg);
    nvgRoundedRect(vg, cbx, cby, cbW, cbH, cbW * 0.5f);
    nvgFillPaint(vg, cg);
    nvgFill(vg);
  }
  x += colonColW + gap;

  drawSlot(2, x, topY, lgW, lgH);
  x += lgW + gap;
  drawSlot(3, x, topY, lgW, lgH);
  x += lgW;

  if (hasSide) {
    float sx = x + 14.0f;
    float sTop = topY + lgH - smH - 4.0f;
    if (showSeconds) {
      drawSlot(4, sx, sTop, smW, smH);
      drawSlot(5, sx + smW + smGap, sTop, smW, smH);
    }
    if (!is24Hour) {
      nvgFontFaceId(vg, gfx.fonts().orbitronBold);
      nvgFontSize(vg, 26.4f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
      float ay = showSeconds ? (sTop - 12.0f) : (topY + lgH - 8.0f);
      if (ecoMode) {
        nvgFillColor(vg, theme.secondary.toNvg());
        nvgText(vg, sx, ay, ampm, nullptr);
      } else {
        gfx.drawGlowText(vg, sx, ay, ampm, theme.secondary, theme.secondary.withAlpha(0.75f), 10.0f, {0, 0, 0, 0}, 0.0f);
      }
    }
  }

  // Date string below
  std::string dateStr = formatDateVietnamese(t.localTm);
  float dateY = topY + lgH + 34.0f;
  nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
  nvgFontSize(vg, 27.2f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  if (ecoMode) {
    nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, 0.90f));
    nvgText(vg, cx, dateY, dateStr.c_str(), nullptr);
  } else {
    gfx.drawGlowText(vg, cx, dateY, dateStr.c_str(), {1, 1, 1, 0.90f},
                     theme.primary.withAlpha(0.67f), 12.0f, {0, 0, 0, 0}, 0.0f);
  }
}

// -----------------------------------------------------------------------------
// 10. MINIMALIST GIANT HORIZON (Dual-Tone Gradient)
// -----------------------------------------------------------------------------
void ClockFacesRenderer::renderMinimal(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                                       bool is24Hour, bool showSeconds, bool ecoMode,
                                       const PaletteTheme& theme, float cx, float cy) {
  int h24 = t.localTm.tm_hour;
  int dh = is24Hour ? h24 : (h24 % 12 ? h24 % 12 : 12);
  char digits[4] = {
      char('0' + dh / 10), char('0' + dh % 10),
      char('0' + t.localTm.tm_min / 10), char('0' + t.localTm.tm_min % 10),
  };
  for (int i = 0; i < 4; ++i) {
    minimalSlots_[i].update(digits[i], t.steadyMs);
  }
  char ssStr[4];
  std::snprintf(ssStr, sizeof(ssStr), "%02d", t.localTm.tm_sec);

  const float mainSize = 240.0f; // 15rem
  const float slot = mainSize * 0.68f; // 163.2px
  const float colW = mainSize * 0.28f; // 67.2px
  const float mainW = slot * 4.0f + colW;
  const float secSize = 48.0f;
  const float secSlot = secSize * 0.66f;
  const bool hasSide = showSeconds || !is24Hour;
  const float sideW = hasSide ? (16.0f + std::max(52.0f, showSeconds ? secSlot * 2.0f : 52.0f)) : 0.0f;
  const float totalW = mainW + sideW;

  const float baseY = cy + mainSize * 0.30f;
  const float topBound = baseY - mainSize * 0.80f;
  const float startX = cx - totalW * 0.5f;

  const ColorRGBA hourTop = hexColor("#61daff");
  const ColorRGBA hourBot = hexColor("#5b7bff");
  const ColorRGBA minTop = hexColor("#ffba69");
  const ColorRGBA minBot = hexColor("#ff6b8b");

  const float animDur = ecoMode ? 120.0f : 240.0f;
  auto drawMinSlot = [&](int idx, float px, ColorRGBA cTop, ColorRGBA cBot) {
    const auto& sl = minimalSlots_[idx];
    float p = clamp01(float(t.steadyMs - sl.changedAtMs) / animDur);
    nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
    nvgFontSize(vg, mainSize);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);

    if (p < 0.999f && sl.curr != sl.prev) {
      float ep = easeOutExpoish(p);
      char sb[2] = {0, 0};
      sb[0] = sl.prev;
      drawVerticalGradientChar(vg, px, baseY - (ecoMode ? 0.0f : 18.0f * ep),
                               topBound - 32.0f, mainSize * 1.18f, sb,
                               cTop.withAlpha(1.0f - ep), cBot.withAlpha(1.0f - ep));
      sb[0] = sl.curr;
      drawVerticalGradientChar(vg, px, baseY + (ecoMode ? 0.0f : 18.0f * (1.0f - ep)),
                               topBound - 32.0f, mainSize * 1.18f, sb,
                               cTop.withAlpha(ep), cBot.withAlpha(ep));
    } else {
      char sb[2] = {sl.curr, '\0'};
      drawVerticalGradientChar(vg, px, baseY, topBound - 32.0f, mainSize * 1.18f, sb, cTop, cBot);
    }
  };

  drawMinSlot(0, startX + slot * 0.5f, hourTop, hourBot);
  drawMinSlot(1, startX + slot * 1.5f, hourTop, hourBot);

  // Dual soft grey colon dots (#9ca3af)
  float dotX = startX + slot * 2.0f + colW * 0.5f;
  float dotR = mainSize * 0.06f; // 14.4px
  float dotSep = mainSize * 0.13f;
  float midDigitY = baseY - mainSize * 0.36f;
  ColorRGBA greyDot = hexColor("#9ca3af");
  nvgBeginPath(vg);
  nvgCircle(vg, dotX, midDigitY - dotSep, dotR);
  nvgCircle(vg, dotX, midDigitY + dotSep, dotR);
  nvgFillColor(vg, greyDot.toNvg());
  nvgFill(vg);

  float mStart = startX + slot * 2.0f + colW;
  drawMinSlot(2, mStart + slot * 0.5f, minTop, minBot);
  drawMinSlot(3, mStart + slot * 1.5f, minTop, minBot);

  if (hasSide) {
    float sx = startX + mainW + 14.0f;
    if (!is24Hour) {
      nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
      nvgFontSize(vg, 28.8f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      nvgFillColor(vg, hexColor("#f3cf68").toNvg());
      nvgText(vg, sx, topBound + 12.0f, h24 >= 12 ? "PM" : "AM", nullptr);
    }
    if (showSeconds) {
      nvgFontFaceId(vg, gfx.fonts().jakartaSemi);
      nvgFontSize(vg, secSize);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
      nvgFillColor(vg, hexColor("#2dd4bf").toNvg());
      char cb[2] = {0, 0};
      cb[0] = ssStr[0]; nvgText(vg, sx + secSlot * 0.5f, baseY - 12.0f, cb, nullptr);
      cb[0] = ssStr[1]; nvgText(vg, sx + secSlot * 1.5f, baseY - 12.0f, cb, nullptr);
    }
  }

  // Bottom Date (#b86ef5)
  std::string dateStr = formatDateVietnamese(t.localTm);
  nvgFontFaceId(vg, gfx.fonts().jakartaMedium);
  nvgFontSize(vg, 32.0f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
  ColorRGBA dateCol = hexColor("#b86ef5");
  if (ecoMode) {
    nvgFillColor(vg, dateCol.toNvg());
    nvgText(vg, cx, baseY + 26.0f, dateStr.c_str(), nullptr);
  } else {
    gfx.drawGlowText(vg, cx, baseY + 26.0f, dateStr.c_str(), dateCol,
                     {0.01f, 0.02f, 0.08f, 0.45f}, 10.0f, {0, 0, 0, 0}, 0.0f);
  }
}

} // namespace neon85
