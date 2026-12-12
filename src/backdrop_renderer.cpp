#include "backdrop_renderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace neon85 {

namespace {
constexpr float kPi = 3.14159265358979323846f;

ColorRGBA mixC(ColorRGBA a, ColorRGBA b, float t) {
  return lerpColor(a, b, t);
}
} // namespace

float BackdropRenderer::rand01() {
  rng_ = rng_ * 1664525u + 1013904223u;
  return float((rng_ >> 8) & 0xFFFFFF) / float(0x1000000);
}

void BackdropRenderer::init() {
  if (initialized_) return;
  initialized_ = true;

  warpStars_.resize(160);
  for (int i = 0; i < 160; ++i) {
    warpStars_[i] = {
        (rand01() - 0.5f) * 1600.0f,
        (rand01() - 0.5f) * 900.0f,
        rand01() * 1200.0f + 80.0f,
        i % 3,
    };
  }

  const int cols = int(std::ceil(float(SCREEN_W) / 26.0f));
  matrixDrops_.resize(cols);
  for (int i = 0; i < cols; ++i) {
    matrixDrops_[i] = {
        float((i * 7) % int(SCREEN_H / 26)),
        0.14f + float((i * 13) % 7) * 0.03f,
        (i % 4) == 0,
    };
  }

  bgOrbs_.resize(4);
  for (int i = 0; i < 4; ++i) {
    bgOrbs_[i] = {
        std::fmod(i * 0.6180339f + 0.14f, 1.0f),
        std::fmod(i * 0.381966f + 0.22f, 1.0f),
        (i % 2 == 0 ? 1.0f : -1.0f) * (0.008f + float(i % 3) * 0.003f),
        -(0.009f + float(i % 4) * 0.003f),
        0.10f + float(i % 3) * 0.03f,
        i * 1.4f,
        0.55f,
        0.16f,
        i % 6,
        (i + 2) % 6,
    };
  }

  fgBubbles_.resize(28);
  for (int i = 0; i < 28; ++i) {
    bool large = (i % 5 == 0);
    bool medium = (!large && i % 2 == 0);
    float rNorm = large ? (0.072f + float(i % 4) * 0.02f)
                        : (medium ? (0.036f + float(i % 5) * 0.011f)
                                  : (0.014f + float(i % 4) * 0.006f));
    float alpha = large ? 0.32f : (medium ? 0.42f : 0.54f);
    fgBubbles_[i] = {
        std::fmod(i * 0.6180339f + 0.07f, 1.0f),
        std::fmod(i * 0.381966f + 0.11f, 1.0f),
        (i % 2 == 0 ? 1.0f : -1.0f) * (0.012f + float(i % 5) * 0.004f),
        -(0.014f + float(i % 6) * 0.0045f),
        rNorm,
        i * 1.13f,
        0.55f + float(i % 4) * 0.18f,
        alpha,
        i % 6,
        (i + 2) % 6,
    };
  }

  struct RawSpec { float x, w, h; int roof; };
  static const RawSpec kSpecs[25] = {
      {-10, 58, 42, 0},   {42, 62, 78, 0},    {96, 54, 112, 2},   {142, 72, 94, 0},
      {208, 56, 138, 2},  {256, 76, 82, 0},   {324, 52, 64, 0},   {370, 64, 46, 0},
      {428, 58, 58, 0},   {482, 72, 38, 0},   {548, 60, 52, 0},   {602, 74, 34, 0},
      {670, 62, 48, 0},   {726, 68, 40, 0},   {788, 56, 60, 0},   {838, 66, 44, 0},
      {898, 58, 70, 0},   {950, 70, 96, 0},   {1012, 62, 122, 2}, {1066, 78, 86, 0},
      {1138, 58, 158, 1}, {1190, 74, 104, 0}, {1258, 66, 116, 2}, {1318, 62, 74, 0},
      {1372, 76, 92, 0},
  };
  cityBuildings_.clear();
  for (int bIdx = 0; bIdx < 25; ++bIdx) {
    CityBuilding b;
    b.x = kSpecs[bIdx].x;
    b.w = kSpecs[bIdx].w;
    b.h = kSpecs[bIdx].h;
    b.roof = kSpecs[bIdx].roof;
    int colsW = std::max(2, int(std::floor((b.w - 14.0f) / 8.0f)));
    int rowsW = std::max(2, int(std::floor((b.h - 16.0f) / 9.0f)));
    float baseTop = 200.0f - b.h + 10.0f;
    for (int r = 0; r < rowsW; ++r) {
      float floorSeed = float((bIdx * 17 + r * 29) % 19) / 19.0f;
      if (floorSeed < 0.36f) continue;
      for (int c = 0; c < colsW; ++c) {
        float hash = float((bIdx * 43 + r * 23 + c * 31) % 29) / 29.0f;
        if (hash < 0.66f) continue;
        int tSeed = (bIdx * 11 + r * 7 + c * 13) % 10;
        CityWindow w;
        w.wx = b.x + 7.0f + c * 8.0f;
        w.wy = baseTop + r * 9.0f;
        w.ww = 3.5f;
        w.wh = 3.5f;
        w.warm = (hash < 0.88f);
        w.alpha = 0.55f + (hash - 0.66f) * 1.3f;
        w.twinkleDur = 2.1f + tSeed * 0.35f;
        w.twinkleDelay = tSeed * 0.43f;
        w.anim = (b.windows.size() % 4 == 0);
        b.windows.push_back(w);
      }
    }
    cityBuildings_.push_back(b);
  }
}

void BackdropRenderer::render(NVGcontext* vg, GlEffects& fx, BackdropStyle targetStyle,
                              const PaletteTheme& theme, bool ecoMode, bool minimalMode,
                              float transitionSec, float dtSec) {
  init();
  lastDt_ = std::min(0.05f, std::max(0.001f, dtSec));
  if (!ecoMode) animTime_ += lastDt_;

  BackdropStyle effective = (minimalMode && targetStyle == BackdropStyle::Grid)
                                ? BackdropStyle::Void
                                : targetStyle;

  if (effective != activeStyle_) {
    prevStyle_ = activeStyle_;
    activeStyle_ = effective;
    fadeDuration_ = std::max(0.15f, transitionSec);
    fadeElapsed_ = 0.0f;
  }

  if (fadeElapsed_ < fadeDuration_) {
    fadeElapsed_ = std::min(fadeDuration_, fadeElapsed_ + lastDt_);
  }
  float fadeT = (fadeDuration_ > 0.0f) ? (fadeElapsed_ / fadeDuration_) : 1.0f;
  float smoothT = 0.5f - 0.5f * std::cos(kPi * fadeT);

  // Dark base canvas
  nvgBeginPath(vg);
  nvgRect(vg, 0, 0, float(SCREEN_W), float(SCREEN_H));
  nvgFillColor(vg, nvgRGBA(3, 7, 28, 255));
  nvgFill(vg);

  float ecoMasterOpacity = ecoMode ? 0.72f : 1.0f;

  auto isFullBleed = [](BackdropStyle s) {
    return s == BackdropStyle::Fluid || s == BackdropStyle::Ribbon || s == BackdropStyle::Bubbles;
  };

  if (!isFullBleed(activeStyle_)) {
    drawSkyGradient(vg, theme, ecoMode, ecoMasterOpacity);
    if (activeStyle_ != BackdropStyle::Warp && activeStyle_ != BackdropStyle::Void &&
        activeStyle_ != BackdropStyle::Matrix && activeStyle_ != BackdropStyle::Tunnel &&
        activeStyle_ != BackdropStyle::Prism) {
      drawStarsAndMeteors(vg, theme, ecoMode, ecoMasterOpacity);
    }
  }

  if (fadeT < 1.0f && prevStyle_ != activeStyle_) {
    renderStyle(vg, fx, prevStyle_, theme, ecoMode, (1.0f - smoothT) * ecoMasterOpacity);
    renderStyle(vg, fx, activeStyle_, theme, ecoMode, smoothT * ecoMasterOpacity);
  } else {
    renderStyle(vg, fx, activeStyle_, theme, ecoMode, ecoMasterOpacity);
  }
}

void BackdropRenderer::drawSkyGradient(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  float rMax = std::max(w, h) * 0.85f;

  nvgSave(vg);
  nvgTranslate(vg, w * 0.5f, h * 0.62f);
  nvgScale(vg, 1.2f, 0.78f);

  // Fill deep skyTop outer region
  nvgBeginPath(vg);
  nvgRect(vg, -w, -h, w * 2.0f, h * 2.0f);
  nvgFillColor(vg, t.skyTop.toNvg(opacity));
  nvgFill(vg);

  // Mid layer
  NVGpaint midGrad = nvgRadialGradient(vg, 0, 0, 0, rMax,
                                       t.skyMid.toNvg(opacity), t.skyTop.toNvg(0.0f));
  nvgBeginPath(vg);
  nvgRect(vg, -w, -h, w * 2.0f, h * 2.0f);
  nvgFillPaint(vg, midGrad);
  nvgFill(vg);

  // Horizon core glow
  NVGpaint horGrad = nvgRadialGradient(vg, 0, 0, 0, rMax * 0.48f,
                                       t.skyHorizon.toNvg(opacity), t.skyMid.toNvg(0.0f));
  nvgBeginPath(vg);
  nvgRect(vg, -w, -h, w * 2.0f, h * 2.0f);
  nvgFillPaint(vg, horGrad);
  nvgFill(vg);
  nvgRestore(vg);

  // Ambient central atmospheric glow
  nvgSave(vg);
  nvgTranslate(vg, w * 0.5f, h * 0.44f);
  nvgScale(vg, 1.15f, 0.72f);
  float glowR = w * 0.44f;
  if (ecoMode) {
    NVGpaint g = nvgRadialGradient(vg, 0, 0, 0, glowR * 0.7f,
                                   nvgRGBAf(168 / 255.f, 85 / 255.f, 247 / 255.f, 0.12f * opacity),
                                   nvgRGBAf(15 / 255.f, 23 / 255.f, 42 / 255.f, 0.0f));
    nvgBeginPath(vg);
    nvgRect(vg, -w, -h, w * 2.0f, h * 2.0f);
    nvgFillPaint(vg, g);
    nvgFill(vg);
  } else {
    NVGpaint g2 = nvgRadialGradient(vg, 0, 0, 0, glowR * 0.75f,
                                    t.secondary.toNvg(0.14f * opacity),
                                    nvgRGBAf(3 / 255.f, 7 / 255.f, 28 / 255.f, 0.0f));
    nvgBeginPath(vg);
    nvgRect(vg, -w, -h, w * 2.0f, h * 2.0f);
    nvgFillPaint(vg, g2);
    nvgFill(vg);

    NVGpaint g1 = nvgRadialGradient(vg, 0, 0, 0, glowR * 0.45f,
                                    t.primary.toNvg(0.20f * opacity),
                                    t.secondary.toNvg(0.0f));
    nvgBeginPath(vg);
    nvgRect(vg, -w, -h, w * 2.0f, h * 2.0f);
    nvgFillPaint(vg, g1);
    nvgFill(vg);
  }
  nvgRestore(vg);
}

void BackdropRenderer::drawStarsAndMeteors(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float areaH = float(SCREEN_H) * 0.68f;
  for (int i = 0; i < 60; ++i) {
    float seedA = float((i * 73 + 19) % 97) / 97.0f;
    float seedB = float((i * 41 + 11) % 89) / 89.0f;
    float sx = (seedA * 0.98f + 0.01f) * float(SCREEN_W);
    float sy = (seedB * 0.62f + 0.02f) * areaH;
    float sz = (i % 6 == 0) ? 2.5f : 1.5f;
    float baseOp = 0.28f + float(i % 4) * 0.18f;
    float pulse = 1.0f;
    if (!ecoMode && (i % 3 == 0)) {
      float delay = std::fmod(i * 0.4f, 4.0f);
      pulse = 0.55f + 0.45f * std::sin((float(animTime_) + delay) * (2.0f * kPi / 4.5f));
    }
    float alpha = (ecoMode ? baseOp * 0.4f : baseOp * pulse) * opacity;
    nvgBeginPath(vg);
    nvgCircle(vg, sx, sy, sz * 0.5f);
    nvgFillColor(vg, nvgRGBAf(224 / 255.f, 231 / 255.f, 1.0f, alpha));
    nvgFill(vg);
  }

  if (ecoMode) return;

  --nextMeteorFrames_;
  if (nextMeteorFrames_ <= 0) {
    bool fromLeft = rand01() > 0.35f;
    float startX = fromLeft ? float(SCREEN_W) * (0.1f + rand01() * 0.5f)
                            : float(SCREEN_W) * (0.45f + rand01() * 0.45f);
    float startY = float(SCREEN_H) * (0.04f + rand01() * 0.24f);
    float speed = 7.0f + rand01() * 4.5f;
    float angle = fromLeft ? (kPi * 0.18f + rand01() * 0.14f)
                           : (kPi * 0.82f - rand01() * 0.14f);
    meteors_.push_back({
        startX, startY,
        std::cos(angle) * speed, std::sin(angle) * speed,
        0.0f, 34.0f + rand01() * 20.0f,
        75.0f + rand01() * 55.0f,
        (rand01() > 0.45f) ? 1 : 0,
    });
    nextMeteorFrames_ = 190 + int(rand01() * 240.0f);
  }

  float frameScale = lastDt_ * 60.0f;
  for (int i = int(meteors_.size()) - 1; i >= 0; --i) {
    Meteor& m = meteors_[i];
    m.x += m.vx * frameScale;
    m.y += m.vy * frameScale;
    m.life += frameScale;

    float progress = m.life / m.maxLife;
    float alpha = (progress < 0.2f ? (progress / 0.2f) : std::max(0.0f, 1.0f - (progress - 0.2f) / 0.8f));
    float mag = std::hypot(m.vx, m.vy);
    if (mag < 0.001f) mag = 1.0f;
    float tx = m.x - (m.vx / mag) * m.len;
    float ty = m.y - (m.vy / mag) * m.len;

    ColorRGBA tailCol = (m.role == 1) ? t.accent : t.primary;
    float mx = tx + (m.x - tx) * 0.65f;
    float my = ty + (m.y - ty) * 0.65f;

    nvgLineCap(vg, NVG_ROUND);
    nvgStrokeWidth(vg, 2.0f);
    NVGpaint g1 = nvgLinearGradient(vg, tx, ty, mx, my,
                                    nvgRGBAf(1.0f, 1.0f, 1.0f, 0.0f),
                                    tailCol.toNvg(alpha * 0.85f * opacity));
    nvgBeginPath(vg);
    nvgMoveTo(vg, tx, ty);
    nvgLineTo(vg, mx, my);
    nvgStrokePaint(vg, g1);
    nvgStroke(vg);

    NVGpaint g2 = nvgLinearGradient(vg, mx, my, m.x, m.y,
                                    tailCol.toNvg(alpha * 0.85f * opacity),
                                    nvgRGBAf(1.0f, 1.0f, 1.0f, alpha * 0.85f * opacity));
    nvgBeginPath(vg);
    nvgMoveTo(vg, mx, my);
    nvgLineTo(vg, m.x, m.y);
    nvgStrokePaint(vg, g2);
    nvgStroke(vg);

    nvgBeginPath(vg);
    nvgCircle(vg, m.x, m.y, 1.8f);
    nvgFillColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, alpha * 0.85f * opacity));
    nvgFill(vg);

    if (m.life >= m.maxLife) {
      meteors_.erase(meteors_.begin() + i);
    }
  }
}

void BackdropRenderer::renderStyle(NVGcontext* vg, GlEffects& fx, BackdropStyle style,
                                   const PaletteTheme& theme, bool ecoMode, float opacity) {
  if (opacity <= 0.002f) return;
  switch (style) {
    case BackdropStyle::Grid:      drawGridBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Warp:      drawWarpBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Wave:      drawWaveBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Rain:      drawRainBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Aurora:    drawAuroraBackdrop(vg, fx, theme, ecoMode, opacity); break;
    case BackdropStyle::Fluid:     drawFluidBackdrop(vg, fx, theme, ecoMode, opacity); break;
    case BackdropStyle::Ribbon:    drawRibbonBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Bubbles:   drawBubblesBackdrop(vg, fx, theme, ecoMode, opacity); break;
    case BackdropStyle::Matrix:    drawMatrixBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Highway:   drawHighwayBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Tunnel:    drawTunnelBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Fireflies: drawFirefliesBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Prism:     drawPrismBackdrop(vg, theme, ecoMode, opacity); break;
    case BackdropStyle::Void:
    default:                       drawVoidBackdrop(vg, theme, ecoMode, opacity); break;
  }
}

void BackdropRenderer::drawGridBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  const float w = float(SCREEN_W);
  const float h = float(SCREEN_H);
  const float horizonY = h * 0.78f;

  // 1. Striped 80s Sunset Orb positioned flush down to horizonY (w=400, h=195 on 1280px screen)
  const float sunW = 400.0f;
  const float sunH = 195.0f;
  const float sunLeft = (w - sunW) * 0.5f;
  const float sunTop = horizonY - sunH;
  const float sunOp = (ecoMode ? 0.16f : 0.34f) * opacity;

  nvgSave(vg);
  nvgIntersectScissor(vg, sunLeft, sunTop, sunW, sunH);
  ColorRGBA yellowCol = hexColor("#fde047", sunOp);
  ColorRGBA midCol = t.primary.withAlpha(sunOp);
  ColorRGBA botCol = t.secondary.withAlpha(sunOp);
  float cx = w * 0.5f;
  float cy = horizonY; // top half of full 400x390 ellipse
  float rx = sunW * 0.5f;
  float ry = sunH;

  // Render crisp 11px solid / 5px gap sunset scan stripes inside ellipse
  for (float y = sunTop; y < horizonY; y += 16.0f) {
    float bandTop = y;
    float bandBot = std::min(horizonY, y + 11.0f);
    if (bandBot <= bandTop) continue;
    float yMid = (bandTop + bandBot) * 0.5f;
    float frac = (yMid - sunTop) / (sunH * 2.0f);
    ColorRGBA bandCol = (frac < 0.48f) ? mixC(yellowCol, midCol, frac / 0.48f)
                                       : mixC(midCol, botCol, (frac - 0.48f) / 0.52f);
    // Horizontal span of ellipse at yMid
    float dy = (cy - yMid) / ry;
    if (dy >= 1.0f || dy <= -1.0f) continue;
    float dx = rx * std::sqrt(std::max(0.0f, 1.0f - dy * dy));
    nvgBeginPath(vg);
    nvgRect(vg, cx - dx, bandTop, dx * 2.0f, bandBot - bandTop);
    nvgFillColor(vg, bandCol.toNvg());
    nvgFill(vg);
  }
  nvgRestore(vg);

  // 2. Mountain silhouette sitting on horizonY (h-16 = 64px on desktop, viewBox 1440x120)
  const float mtH = 64.0f;
  const float mtTop = horizonY - mtH;
  static const float kPts[16][2] = {
      {0, 120}, {0, 96}, {95, 58}, {180, 88}, {290, 34}, {390, 82}, {495, 46}, {615, 92},
      {720, 40}, {835, 88}, {955, 30}, {1080, 86}, {1190, 48}, {1310, 84}, {1440, 52}, {1440, 120},
  };
  nvgBeginPath(vg);
  nvgMoveTo(vg, kPts[0][0] * w / 1440.0f, mtTop + kPts[0][1] * mtH / 120.0f);
  for (int i = 1; i < 16; ++i) {
    nvgLineTo(vg, kPts[i][0] * w / 1440.0f, mtTop + kPts[i][1] * mtH / 120.0f);
  }
  nvgClosePath(vg);
  nvgFillColor(vg, nvgRGBAf(5 / 255.f, 10 / 255.f, 36 / 255.f, 0.95f * opacity));
  nvgFill(vg);

  // 3. Ground Plane + Exact Perspective 72deg Synthwave Grid
  const float groundH = h - horizonY;
  NVGpaint gTop = nvgLinearGradient(vg, 0, horizonY, 0, horizonY + groundH * 0.55f,
                                    nvgRGBAf(11 / 255.f, 16 / 255.f, 52 / 255.f, 0.94f * opacity),
                                    nvgRGBAf(5 / 255.f, 9 / 255.f, 32 / 255.f, 0.98f * opacity));
  nvgBeginPath(vg);
  nvgRect(vg, 0, horizonY, w, groundH * 0.55f);
  nvgFillPaint(vg, gTop);
  nvgFill(vg);

  NVGpaint gBot = nvgLinearGradient(vg, 0, horizonY + groundH * 0.55f, 0, h,
                                    nvgRGBAf(5 / 255.f, 9 / 255.f, 32 / 255.f, 0.98f * opacity),
                                    nvgRGBAf(2 / 255.f, 5 / 255.f, 21 / 255.f, 1.0f * opacity));
  nvgBeginPath(vg);
  nvgRect(vg, 0, horizonY + groundH * 0.55f, w, groundH * 0.46f);
  nvgFillPaint(vg, gBot);
  nvgFill(vg);

  if (!ecoMode) {
    gridScrollT_ = std::fmod(gridScrollT_ + lastDt_ / 1.65f, 1.0f);
  }

  // True perspective(340px) rotateX(72deg) projection from horizonY downward
  const float dPersp = 340.0f;
  const float cos72 = std::cos(72.0f * kPi / 180.0f);
  const float sin72 = std::sin(72.0f * kPi / 180.0f);
  auto projectPlane = [&](float wx, float wy, float& sx, float& sy) {
    float z = wy * sin72;
    float denom = std::max(6.0f, dPersp - z);
    float persp = dPersp / denom;
    sx = w * 0.5f + wx * persp;
    sy = horizonY + wy * cos72 * persp;
  };

  ColorRGBA lineCol = ecoMode ? ColorRGBA{192 / 255.f, 132 / 255.f, 252 / 255.f, 0.16f}
                              : t.gridColor;
  float gridAlphaMul = (ecoMode ? 0.45f : 1.0f) * opacity;

  nvgSave(vg);
  nvgIntersectScissor(vg, 0, horizonY, w, groundH);
  nvgStrokeWidth(vg, 1.3f);

  // Horizontal scrolling lines (36px spacing on local plane)
  const float yPlaneMax = 290.0f;
  for (int row = -1; row <= 10; ++row) {
    float wy = (float(row) + gridScrollT_) * 36.0f;
    if (wy < 0.0f || wy > yPlaneMax) continue;
    float sxL, syL, sxR, syR;
    projectPlane(-w * 1.1f, wy, sxL, syL);
    projectPlane(w * 1.1f, wy, sxR, syR);
    if (syL > h + 4.0f) continue;
    float maskAlpha = std::max(0.14f, 0.92f - 0.78f * ((syL - horizonY) / groundH));
    nvgBeginPath(vg);
    nvgMoveTo(vg, sxL, syL);
    nvgLineTo(vg, sxR, syR);
    nvgStrokeColor(vg, nvgRGBAf(lineCol.r, lineCol.g, lineCol.b, lineCol.a * maskAlpha * gridAlphaMul));
    nvgStroke(vg);
  }

  // Diverging longitudinal lines (56px spacing across center)
  for (int col = -24; col <= 24; ++col) {
    float wx = float(col) * 56.0f;
    float sx0, sy0, sx1, sy1;
    projectPlane(wx, 0.0f, sx0, sy0);
    projectPlane(wx, yPlaneMax, sx1, sy1);
    NVGpaint lg = nvgLinearGradient(
        vg, sx0, sy0, sx1, sy1,
        nvgRGBAf(lineCol.r, lineCol.g, lineCol.b, lineCol.a * 0.92f * gridAlphaMul),
        nvgRGBAf(lineCol.r, lineCol.g, lineCol.b, lineCol.a * 0.14f * gridAlphaMul));
    nvgBeginPath(vg);
    nvgMoveTo(vg, sx0, sy0);
    nvgLineTo(vg, sx1, sy1);
    nvgStrokePaint(vg, lg);
    nvgStroke(vg);
  }
  nvgRestore(vg);

  // 4. Primary wash right below horizon line (h=80px)
  NVGpaint horizonWash = nvgLinearGradient(vg, 0, horizonY, 0, horizonY + 80.0f,
                                           t.primary.toNvg(0.12f * opacity),
                                           t.primary.toNvg(0.0f));
  nvgBeginPath(vg);
  nvgRect(vg, 0, horizonY, w, 80.0f);
  nvgFillPaint(vg, horizonWash);
  nvgFill(vg);

  // 5. Glowing 2px Horizon Line + soft glow
  if (!ecoMode) {
    NVGpaint glowHalo = nvgLinearGradient(vg, 0, horizonY - 12.0f, 0, horizonY + 12.0f,
                                          nvgRGBAf(0, 0, 0, 0), t.primary.toNvg(0.35f * opacity));
    nvgBeginPath(vg);
    nvgRect(vg, w * 0.15f, horizonY - 10.0f, w * 0.7f, 10.0f);
    nvgFillPaint(vg, glowHalo);
    nvgFill(vg);
  }
  nvgStrokeWidth(vg, 2.0f);
  NVGpaint hL = nvgLinearGradient(vg, 0, horizonY, w * 0.5f, horizonY,
                                  t.accent.toNvg(0.0f), t.primary.toNvg(0.95f * opacity));
  nvgBeginPath(vg);
  nvgMoveTo(vg, 0, horizonY);
  nvgLineTo(vg, w * 0.5f, horizonY);
  nvgStrokePaint(vg, hL);
  nvgStroke(vg);
  NVGpaint hR = nvgLinearGradient(vg, w * 0.5f, horizonY, w, horizonY,
                                  t.primary.toNvg(0.95f * opacity), t.accent.toNvg(0.0f));
  nvgBeginPath(vg);
  nvgMoveTo(vg, w * 0.5f, horizonY);
  nvgLineTo(vg, w, horizonY);
  nvgStrokePaint(vg, hR);
  nvgStroke(vg);
}

void BackdropRenderer::drawWarpBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  float cx = w * 0.5f;
  float cy = h * 0.48f;
  float fScale = lastDt_ * 60.0f;

  nvgLineCap(vg, NVG_ROUND);
  for (auto& s : warpStars_) {
    if (!ecoMode) {
      s.z -= 5.5f * fScale;
      if (s.z <= 12.0f) {
        s.x = (rand01() - 0.5f) * 1600.0f;
        s.y = (rand01() - 0.5f) * 900.0f;
        s.z = 1200.0f;
      }
    }
    float k = 420.0f / s.z;
    float px = cx + s.x * k;
    float py = cy + s.y * k;
    float prevK = 420.0f / (s.z + (ecoMode ? 4.0f : 28.0f));
    float pxPrev = cx + s.x * prevK;
    float pyPrev = cy + s.y * prevK;
    if (px < -20 || px > w + 20 || py < -20 || py > h + 20) continue;

    float alpha = std::min(1.0f, std::max(0.15f, 1.0f - s.z / 1200.0f));
    ColorRGBA col = (s.role == 0) ? t.primary : (s.role == 1 ? t.accent : hexColor("#e0e7ff"));
    float finalA = (ecoMode ? alpha * 0.45f : alpha * 0.85f) * opacity;
    nvgBeginPath(vg);
    nvgMoveTo(vg, pxPrev, pyPrev);
    nvgLineTo(vg, px, py);
    nvgStrokeWidth(vg, std::max(1.0f, (1.0f - s.z / 1200.0f) * 2.6f));
    nvgStrokeColor(vg, col.toNvg(finalA));
    nvgStroke(vg);
  }
}

void BackdropRenderer::drawWaveBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  struct WaveSpec { float amp, freq, speed, offset; int role; float alpha, yFactor; };
  static const WaveSpec kWaves[4] = {
      {34.0f, 0.0052f, 0.022f, 0.0f, 0, 0.75f, 0.68f},
      {24.0f, 0.0074f, 0.017f, 1.8f, 1, 0.60f, 0.72f},
      {18.0f, 0.0095f, 0.028f, 3.4f, 2, 0.52f, 0.76f},
      {42.0f, 0.0036f, 0.012f, 5.1f, 0, 0.28f, 0.80f},
  };
  for (const auto& wv : kWaves) {
    ColorRGBA col = (wv.role == 0) ? t.primary : (wv.role == 1 ? t.secondary : t.accent);
    float baseY = h * wv.yFactor;
    nvgBeginPath(vg);
    for (float x = 0; x <= w; x += 8.0f) {
      float env = std::sin((x / w) * kPi);
      float y = baseY + std::sin(x * wv.freq + wavePhase_ * (wv.speed * 40.0f) + wv.offset) *
                            wv.amp * (0.45f + env * 0.85f);
      if (x == 0) nvgMoveTo(vg, x, y);
      else nvgLineTo(vg, x, y);
    }
    if (!ecoMode) {
      nvgStrokeWidth(vg, 7.5f);
      nvgStrokeColor(vg, col.toNvg(wv.alpha * 0.20f * opacity));
      nvgStroke(vg);
    }
    nvgStrokeWidth(vg, 2.2f);
    nvgStrokeColor(vg, col.toNvg((ecoMode ? wv.alpha * 0.45f : wv.alpha) * opacity));
    nvgStroke(vg);

    nvgLineTo(vg, w, h);
    nvgLineTo(vg, 0, h);
    nvgClosePath(vg);
    nvgFillColor(vg, col.toNvg((ecoMode ? 0.02f : 0.055f) * opacity));
    nvgFill(vg);
  }
  if (!ecoMode) {
    wavePhase_ += 0.025f * (lastDt_ * 60.0f);
  }
}

void BackdropRenderer::drawRainBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);

  // 1. Cyber Rain Fall Streaks (34 drops)
  if (!ecoMode) {
    for (int i = 0; i < 34; ++i) {
      float leftFrac = float((i * 27 + 5) % 98 + 1) * 0.01f;
      float heightPx = 22.0f + float(i % 5) * 14.0f;
      float dur = 1.8f + float(i % 6) * 0.4f;
      float delay = float(i) * 0.33f;
      float phase = std::fmod(float(animTime_) + delay, dur) / dur;
      float yStart = (-0.25f + phase * 0.97f) * h;
      float dropAlpha = (phase < 0.15f) ? (phase / 0.15f) * 0.85f
                       : (phase > 0.85f) ? ((1.0f - phase) / 0.15f) * 0.70f
                                         : 0.78f;
      ColorRGBA col = (i % 3 == 0) ? t.accent : t.primary;
      NVGpaint g = nvgLinearGradient(vg, leftFrac * w, yStart, leftFrac * w, yStart + heightPx,
                                     col.toNvg(0.0f), col.toNvg(dropAlpha * 0.75f * opacity));
      nvgBeginPath(vg);
      nvgRoundedRect(vg, leftFrac * w, yStart, 1.5f, heightPx, 0.75f);
      nvgFillPaint(vg, g);
      nvgFill(vg);
    }
  }

  // 2. City glow halos behind skyline (bottom 16% -> top of street)
  float streetY = h * 0.84f;
  float skyH = h * 0.25f;
  float skyTopY = streetY - skyH;

  auto drawCityGlow = [&](float cx, float cy, float rx, float ry, ColorRGBA col) {
    nvgSave(vg);
    nvgTranslate(vg, cx, cy);
    nvgScale(vg, rx / ry, 1.0f);
    NVGpaint g = nvgRadialGradient(vg, 0, 0, 0, ry, col.toNvg(), nvgRGBAf(0, 0, 0, 0));
    nvgBeginPath(vg);
    nvgCircle(vg, 0, 0, ry);
    nvgFillPaint(vg, g);
    nvgFill(vg);
    nvgRestore(vg);
  };
  drawCityGlow(w * 0.18f, streetY, w * 0.35f, h * 0.18f, t.secondary.withAlpha(0.18f * opacity));
  drawCityGlow(w * 0.82f, streetY, w * 0.40f, h * 0.18f, t.primary.withAlpha(0.16f * opacity));
  drawCityGlow(w * 0.50f, streetY, w * 0.50f, h * 0.15f, hexColor("#38bdf8", 0.10f * opacity));

  // 3. 25 CyberCitySkyline Buildings & Twinkling Windows (viewBox 1440x200)
  ColorRGBA bFill = hexColor("#091138", opacity);
  ColorRGBA bStroke = {129 / 255.f, 140 / 255.f, 248 / 255.f, 0.22f * opacity};
  float sx = w / 1440.0f;
  float sy = skyH / 200.0f;

  for (const auto& b : cityBuildings_) {
    float topY = 200.0f - b.h;
    if (b.roof == 2) {
      nvgBeginPath(vg);
      nvgRect(vg, (b.x + b.w * 0.22f) * sx, skyTopY + (topY - 12.0f) * sy, b.w * 0.56f * sx, 12.0f * sy);
      nvgFillColor(vg, bFill.toNvg());
      nvgFill(vg);
      nvgStrokeWidth(vg, 0.8f);
      nvgStrokeColor(vg, bStroke.toNvg());
      nvgStroke(vg);
    } else if (b.roof == 1) {
      nvgBeginPath(vg);
      nvgRect(vg, (b.x + b.w * 0.2f) * sx, skyTopY + (topY - 16.0f) * sy, b.w * 0.6f * sx, 16.0f * sy);
      nvgFillColor(vg, bFill.toNvg());
      nvgFill(vg);
      nvgStrokeWidth(vg, 0.8f);
      nvgStrokeColor(vg, bStroke.toNvg());
      nvgStroke(vg);

      nvgBeginPath(vg);
      nvgRect(vg, (b.x + b.w * 0.36f) * sx, skyTopY + (topY - 30.0f) * sy, b.w * 0.28f * sx, 14.0f * sy);
      nvgFillColor(vg, bFill.toNvg());
      nvgFill(vg);
      nvgStrokeColor(vg, bStroke.toNvg());
      nvgStroke(vg);

      nvgBeginPath(vg);
      nvgMoveTo(vg, (b.x + b.w * 0.5f) * sx, skyTopY + (topY - 30.0f) * sy);
      nvgLineTo(vg, (b.x + b.w * 0.5f) * sx, skyTopY + (topY - 50.0f) * sy);
      nvgStrokeWidth(vg, 1.4f);
      nvgStrokeColor(vg, t.primary.toNvg(0.60f * opacity));
      nvgStroke(vg);
    }

    nvgBeginPath(vg);
    nvgRect(vg, b.x * sx, skyTopY + topY * sy, b.w * sx, b.h * sy);
    nvgFillColor(vg, bFill.toNvg());
    nvgFill(vg);
    nvgStrokeWidth(vg, 0.9f);
    nvgStrokeColor(vg, bStroke.toNvg());
    nvgStroke(vg);

    for (const auto& win : b.windows) {
      float pulse = 1.0f;
      if (!ecoMode && win.anim) {
        pulse = 0.55f + 0.45f * std::sin((float(animTime_) + win.twinkleDelay) * (2.0f * kPi / win.twinkleDur));
      }
      ColorRGBA wCol = win.warm ? hexColor("#fde68a") : hexColor("#bae6fd");
      float wa = (ecoMode ? win.alpha * 0.4f : win.alpha * pulse) * opacity;
      nvgBeginPath(vg);
      nvgRoundedRect(vg, win.wx * sx, skyTopY + win.wy * sy, win.ww * sx, win.wh * sy, 0.6f);
      nvgFillColor(vg, wCol.toNvg(wa));
      nvgFill(vg);
    }
  }

  // 4. Wet Neon Street (bottom 16%)
  float streetH = h - streetY;
  NVGpaint stGrad = nvgLinearGradient(vg, 0, streetY, 0, h,
                                      hexColor("#070d2e", opacity).toNvg(),
                                      hexColor("#03071c", opacity).toNvg());
  nvgBeginPath(vg);
  nvgRect(vg, 0, streetY, w, streetH);
  nvgFillPaint(vg, stGrad);
  nvgFill(vg);

  nvgBeginPath(vg);
  nvgMoveTo(vg, 0, streetY);
  nvgLineTo(vg, w, streetY);
  nvgStrokeWidth(vg, 1.0f);
  nvgStrokeColor(vg, t.primary.toNvg(0.20f * opacity));
  nvgStroke(vg);

  for (float y = streetY + 5.0f; y < h; y += 8.0f) {
    nvgBeginPath(vg);
    nvgRect(vg, 0, y, w, 2.0f);
    nvgFillColor(vg, t.accent.toNvg(0.036f * opacity));
    nvgFill(vg);
  }
}

void BackdropRenderer::drawAuroraBackdrop(NVGcontext* vg, GlEffects& fx, const PaletteTheme& t,
                                          bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  if (!ecoMode) auroraTime_ += 0.014f * (lastDt_ * 60.0f);

  struct Curtain { float baseY, amp, freq, speed, height; int rA, rB; float alpha; };
  static const Curtain kCurtains[3] = {
      {0.48f, 44.0f, 0.0040f,  0.62f, 0.42f, 2, 1, 0.30f},
      {0.56f, 36.0f, 0.0052f, -0.48f, 0.38f, 0, 2, 0.24f},
      {0.41f, 48.0f, 0.0031f,  0.35f, 0.34f, 1, 0, 0.192f},
  };
  auto pickRole = [&](int r) { return (r == 0) ? t.primary : (r == 1 ? t.secondary : t.accent); };

  // Soft Blurred Northern Lights Curtains rendered into auxFb -> Gaussian blurred
  fx.endSceneCapture(vg);
  fx.beginAuxBlurCapture();
  nvgBeginFrame(vg, float(SCREEN_W), float(SCREEN_H), 1.0f);
  nvgGlobalCompositeOperation(vg, NVG_LIGHTER);
  for (int cIdx = 0; cIdx < 3; ++cIdx) {
    const auto& c = kCurtains[cIdx];
    ColorRGBA colA = pickRole(c.rA);
    ColorRGBA colB = pickRole(c.rB);
    float step = 9.0f;
    for (float x = -step; x <= w + step; x += step) {
      float wave1 = std::sin(x * c.freq + auroraTime_ * c.speed + cIdx * 1.9f);
      float wave2 = std::cos(x * c.freq * 1.65f - auroraTime_ * c.speed * 0.65f + float(cIdx));
      float bottomY = h * c.baseY + (wave1 * 0.65f + wave2 * 0.35f) * c.amp;
      float striation = 0.48f + 0.52f * std::pow(0.5f + 0.5f * std::sin(x * 0.085f - auroraTime_ * 1.9f + cIdx * 2.1f), 1.4f);
      float shimmer = 0.52f + 0.48f * std::sin(x * 0.017f - auroraTime_ * 1.4f + cIdx * 2.4f) *
                               std::cos(x * 0.009f + auroraTime_ * 0.9f);
      float colH = h * c.height * (0.68f + shimmer * 0.42f);
      float topY = std::max(4.0f, bottomY - colH);
      float a = std::min(0.95f,
                         (ecoMode ? 0.48f : 1.0f) * c.alpha * 1.24f *
                             (0.35f + striation * 0.65f) * (0.65f + shimmer * 0.45f));

      float midY = bottomY - colH * 0.45f;
      NVGpaint g1 = nvgLinearGradient(vg, x, bottomY, x, midY,
                                      colA.toNvg(0.0f), colA.toNvg(a));
      nvgBeginPath(vg);
      nvgRect(vg, x, midY, step - 1.0f, bottomY - midY);
      nvgFillPaint(vg, g1);
      nvgFill(vg);

      NVGpaint g2 = nvgLinearGradient(vg, x, midY, x, topY,
                                      colB.toNvg(a), colB.toNvg(0.0f));
      nvgBeginPath(vg);
      nvgRect(vg, x, topY, step - 1.0f, midY - topY);
      nvgFillPaint(vg, g2);
      nvgFill(vg);
    }
  }
  fx.endAuxBlurCaptureAndDraw(vg, 1, std::min(1.0f, 0.98f * opacity));

  // Resume scene rendering in NanoVG
  nvgBeginFrame(vg, float(SCREEN_W), float(SCREEN_H), 1.0f);

  // Crisp 18 sharp vertical aurora shimmer rays
  nvgSave(vg);
  nvgGlobalCompositeOperation(vg, NVG_LIGHTER);
  for (int idx = 0; idx < 18; ++idx) {
    int cIdx = idx % 3;
    const auto& cur = kCurtains[cIdx];
    float xNorm = std::fmod(idx * 0.6180339f + 0.07f, 0.92f) + 0.04f;
    float phase = idx * 1.37f;
    float pulseSpeed = 0.32f + float(idx % 5) * 0.09f;
    float driftSpeed = (idx % 2 == 0 ? 1.0f : -1.0f) * (0.005f + float(idx % 4) * 0.002f);
    float rayW = 1.4f + float(idx % 3) * 0.9f;
    float hScale = 0.72f + float(idx % 4) * 0.11f;
    float pulse = std::pow(std::max(0.0f, std::sin(auroraTime_ * pulseSpeed + phase)), 5.0f);
    if (pulse < 0.04f) continue;

    float rx = std::fmod(std::fmod(xNorm + auroraTime_ * driftSpeed, 1.0f) + 1.0f, 1.0f) * w;
    float wave1 = std::sin(rx * cur.freq + auroraTime_ * cur.speed + cIdx * 1.9f);
    float wave2 = std::cos(rx * cur.freq * 1.65f - auroraTime_ * cur.speed * 0.65f + float(cIdx));
    float bottomY = h * cur.baseY + (wave1 * 0.65f + wave2 * 0.35f) * cur.amp;
    float colH = h * cur.height * hScale;
    float topY = std::max(4.0f, bottomY - colH);
    float ra = std::min(0.95f, (ecoMode ? 0.12f : 0.49f) * pulse * opacity);

    float midY = bottomY - colH * 0.55f;
    ColorRGBA colA = pickRole(cur.rA);
    ColorRGBA colB = pickRole(cur.rB);
    NVGpaint gBot = nvgLinearGradient(vg, rx, bottomY, rx, midY,
                                      colA.toNvg(0.0f), hexColor("#e0f2fe", ra).toNvg());
    nvgBeginPath(vg);
    nvgRect(vg, rx - rayW * 0.5f, midY, rayW, bottomY - midY);
    nvgFillPaint(vg, gBot);
    nvgFill(vg);

    NVGpaint gTop = nvgLinearGradient(vg, rx, midY, rx, topY,
                                      hexColor("#e0f2fe", ra).toNvg(), colB.toNvg(0.0f));
    nvgBeginPath(vg);
    nvgRect(vg, rx - rayW * 0.5f, topY, rayW, midY - topY);
    nvgFillPaint(vg, gTop);
    nvgFill(vg);
  }
  nvgRestore(vg);

  // Rippling Polar Lake (bottom 16%)
  float lakeY = h * 0.84f;
  float lakeH = h - lakeY;
  NVGpaint lGrad = nvgLinearGradient(vg, 0, lakeY, 0, h,
                                     nvgRGBAf(7 / 255.f, 17 / 255.f, 58 / 255.f, 0.52f * opacity),
                                     hexColor("#020515", opacity).toNvg());
  nvgBeginPath(vg);
  nvgRect(vg, 0, lakeY, w, lakeH);
  nvgFillPaint(vg, lGrad);
  nvgFill(vg);

  const int rows = 14;
  for (int r = 0; r < rows; ++r) {
    float yNorm = float(r) / float(rows);
    float ry = lakeY + yNorm * lakeH;
    float rowH = std::max(1.5f, lakeH / float(rows) - 1.0f);
    float rippleWave = std::sin(auroraTime_ * 1.9f + r * 0.95f);
    float segW = 48.0f;

    for (float x = 0; x < w; x += segW) {
      float shimmerX = std::sin(x * 0.011f + auroraTime_ * 0.85f + r * 0.6f) * 0.5f + 0.5f;
      ColorRGBA segCol = ((r + int(x / segW)) % 2 == 0) ? t.accent : t.primary;
      float fade = (1.0f - yNorm * 0.72f) * (ecoMode ? 0.042f : 0.114f) * (0.4f + shimmerX * 0.7f) * opacity;
      float xOff = rippleWave * (4.0f + yNorm * 8.0f);
      nvgBeginPath(vg);
      nvgRect(vg, x + xOff, ry, segW * 0.68f, rowH * 0.55f);
      nvgFillColor(vg, segCol.toNvg(fade));
      nvgFill(vg);
    }

    nvgBeginPath(vg);
    for (float x = 0; x <= w; x += 28.0f) {
      float wy = ry + std::sin(x * 0.018f + auroraTime_ * 1.6f + r * 1.4f) * (1.2f + yNorm * 1.6f);
      if (x == 0) nvgMoveTo(vg, x, wy);
      else nvgLineTo(vg, x, wy);
    }
    nvgStrokeWidth(vg, 1.0f);
    nvgStrokeColor(vg, nvgRGBAf(191 / 255.f, 219 / 255.f, 254 / 255.f,
                                (1.0f - yNorm * 0.65f) * (ecoMode ? 0.14f : 0.28f) * 0.12f * opacity));
    nvgStroke(vg);
  }

  // Arctic Mountain Ridge (bottom 16%, height 11% = 79.2px, viewBox 1440x120)
  float mtH = h * 0.11f;
  float mtTop = lakeY - mtH;
  static const float kArcticPts[14][2] = {
      {0, 120}, {0, 90}, {130, 52}, {240, 86}, {375, 36}, {510, 84}, {640, 56},
      {770, 92}, {910, 42}, {1065, 86}, {1200, 44}, {1335, 82}, {1440, 58}, {1440, 120},
  };
  nvgBeginPath(vg);
  nvgMoveTo(vg, kArcticPts[0][0] * w / 1440.0f, mtTop + kArcticPts[0][1] * mtH / 120.0f);
  for (int i = 1; i < 14; ++i) {
    nvgLineTo(vg, kArcticPts[i][0] * w / 1440.0f, mtTop + kArcticPts[i][1] * mtH / 120.0f);
  }
  nvgClosePath(vg);
  nvgFillColor(vg, nvgRGBAf(5 / 255.f, 11 / 255.f, 41 / 255.f, 0.95f * opacity));
  nvgFill(vg);

  // Delicate Horizon Line
  NVGpaint hlL = nvgLinearGradient(vg, w * 0.05f, lakeY, w * 0.5f, lakeY,
                                   t.accent.toNvg(0.0f), t.accent.toNvg(0.33f * opacity));
  nvgBeginPath(vg);
  nvgRect(vg, w * 0.05f, lakeY, w * 0.45f, 1.0f);
  nvgFillPaint(vg, hlL);
  nvgFill(vg);
  NVGpaint hlR = nvgLinearGradient(vg, w * 0.5f, lakeY, w * 0.95f, lakeY,
                                   t.accent.toNvg(0.33f * opacity), t.accent.toNvg(0.0f));
  nvgBeginPath(vg);
  nvgRect(vg, w * 0.5f, lakeY, w * 0.45f, 1.0f);
  nvgFillPaint(vg, hlR);
  nvgFill(vg);
}

void BackdropRenderer::drawFluidBackdrop(NVGcontext* vg, GlEffects& fx, const PaletteTheme& t,
                                         bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  float maxDim = std::max(w, h);
  if (!ecoMode) fluidTime_ += lastDt_ * 0.45f;

  ColorRGBA tones[9] = {
      mixC(t.primary, t.skyHorizon, 0.56f),     // 0 deepPrimary
      mixC(t.secondary, t.skyMid, 0.60f),       // 1 deepSecondary
      mixC(t.accent, t.skyTop, 0.54f),          // 2 deepAccent
      mixC(t.skyTop, t.skyMid, 0.30f),          // 3 richShadow
      mixC(t.skyHorizon, t.skyTop, 0.42f),      // 4 deepVioletPocket
      mixC(t.primary, t.secondary, 0.35f),      // 5 vibrantWarm
      t.primary,                                // 6 primary
      t.secondary,                              // 7 secondary
      t.accent,                                 // 8 accent
  };

  struct CloudSpec { float bx, by, r, sx, sy, sr, p; int cA, cB; float sc, alpha; };
  static const CloudSpec kClouds[8] = {
      {0.22f, 0.30f, 0.64f, 0.92f, 0.78f, 0.75f, 0.4f, 0, 1, 0.85f, 0.94f},
      {0.78f, 0.70f, 0.66f, 0.84f, 0.96f, 0.82f, 2.1f, 2, 3, 0.92f, 0.92f},
      {0.16f, 0.74f, 0.54f, 1.08f, 0.88f, 0.94f, 1.3f, 6, 5, 1.05f, 0.78f},
      {0.82f, 0.24f, 0.55f, 0.98f, 1.12f, 0.88f, 3.4f, 8, 7, 1.12f, 0.76f},
      {0.48f, 0.22f, 0.52f, 1.04f, 1.16f, 0.90f, 5.5f, 3, 4, 0.88f, 0.84f},
      {0.54f, 0.56f, 0.48f, 1.18f, 0.92f, 1.02f, 4.8f, 7, 6, 0.96f, 0.72f},
      {0.72f, 0.80f, 0.54f, 0.95f, 1.06f, 0.86f, 0.9f, 1, 2, 1.08f, 0.86f},
      {0.28f, 0.48f, 0.44f, 1.12f, 0.94f, 0.96f, 2.8f, 0, 3, 1.02f, 0.74f},
  };

  // Capture base + 8 moving fluid color clouds into auxFb and apply soft multi-pass Gaussian blur
  fx.endSceneCapture(vg);
  fx.beginAuxBlurCapture();
  nvgBeginFrame(vg, w, h, 1.0f);

  float angle = fluidTime_ * 0.42f;
  float gx = w * 0.5f + std::cos(angle) * w * 0.55f;
  float gy = h * 0.5f + std::sin(angle) * h * 0.55f;
  float shiftA = 0.5f + 0.5f * std::sin(fluidTime_ * 0.9f);
  float shiftB = 0.5f + 0.5f * std::cos(fluidTime_ * 0.78f);

  ColorRGBA gStart = mixC(tones[0], tones[2], shiftA);
  ColorRGBA gMid = mixC(tones[1], t.skyHorizon, shiftB);
  ColorRGBA gEnd = mixC(tones[3], tones[0], shiftA);

  NVGpaint base1 = nvgLinearGradient(vg, w - gx, h - gy, w * 0.5f, h * 0.5f, gStart.toNvg(), gMid.toNvg());
  nvgBeginPath(vg);
  nvgRect(vg, 0, 0, w, h);
  nvgFillPaint(vg, base1);
  nvgFill(vg);

  NVGpaint base2 = nvgLinearGradient(vg, w * 0.5f, h * 0.5f, gx, gy, gMid.toNvg(0.0f), gEnd.toNvg());
  nvgBeginPath(vg);
  nvgRect(vg, 0, 0, w, h);
  nvgFillPaint(vg, base2);
  nvgFill(vg);

  for (const auto& b : kClouds) {
    float cx = (b.bx + std::sin(fluidTime_ * b.sx + b.p) * 0.28f) * w;
    float cy = (b.by + std::cos(fluidTime_ * b.sy + b.p * 1.3f) * 0.26f) * h;
    float radius = maxDim * b.r * (0.82f + 0.22f * std::sin(fluidTime_ * b.sr + b.p));
    float mix = 0.5f + 0.5f * std::sin(fluidTime_ * b.sc + b.p * 1.6f);
    ColorRGBA mixed = mixC(tones[b.cA], tones[b.cB], mix);
    float coreA = (ecoMode ? 0.65f : 1.0f) * b.alpha;

    NVGpaint cg = nvgRadialGradient(vg, cx, cy, 0.0f, radius,
                                    mixed.toNvg(coreA), mixed.toNvg(0.0f));
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, radius);
    nvgFillPaint(vg, cg);
    nvgFill(vg);
  }
  fx.endAuxBlurCaptureAndDraw(vg, 3, opacity);
  nvgBeginFrame(vg, w, h, 1.0f);
}

void BackdropRenderer::drawRibbonBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  if (!ecoMode) ribbonTime_ += lastDt_ * 0.95f;

  ColorRGBA rgbCoral = hexColor("#ff8a5c");
  ColorRGBA rgbCyan = hexColor("#38d6ff");
  ColorRGBA rgbMagenta = hexColor("#ec48b9");
  ColorRGBA strandCols[6] = {rgbCyan, t.accent, t.secondary, rgbMagenta, t.primary, rgbCoral};

  ColorRGBA bg0 = mixC(t.skyTop, {4 / 255.f, 9 / 255.f, 32 / 255.f, 1.0f}, 0.5f);
  ColorRGBA bg1 = mixC(t.skyMid, {8 / 255.f, 17 / 255.f, 56 / 255.f, 1.0f}, 0.45f);
  NVGpaint bg = nvgLinearGradient(vg, 0, 0, w, h, bg0.toNvg(opacity), bg1.toNvg(opacity));
  nvgBeginPath(vg);
  nvgRect(vg, 0, 0, w, h);
  nvgFillPaint(vg, bg);
  nvgFill(vg);

  nvgSave(vg);
  nvgGlobalCompositeOperation(vg, NVG_LIGHTER);
  auto drawAmbientOrb = [&](float gx, float gy, ColorRGBA c, float radFrac) {
    float r = std::max(w, h) * radFrac;
    ColorRGBA mixed = mixC(c, t.secondary, 0.35f);
    NVGpaint rg = nvgRadialGradient(vg, gx * w, gy * h, 0, r,
                                    mixed.toNvg((ecoMode ? 0.10f : 0.22f) * opacity),
                                    nvgRGBAf(0, 0, 0, 0));
    nvgBeginPath(vg);
    nvgCircle(vg, gx * w, gy * h, r);
    nvgFillPaint(vg, rg);
    nvgFill(vg);
  };
  drawAmbientOrb(0.24f + std::sin(ribbonTime_ * 0.35f) * 0.10f,
                 0.36f + std::cos(ribbonTime_ * 0.28f) * 0.08f, t.primary, 0.48f);
  drawAmbientOrb(0.76f + std::cos(ribbonTime_ * 0.30f) * 0.10f,
                 0.54f + std::sin(ribbonTime_ * 0.34f) * 0.09f, t.accent, 0.52f);

  const int band1Count = 24;
  const float xStep = 14.0f;
  for (int s = 0; s < band1Count; ++s) {
    float ratio = float(s) / float(band1Count - 1);
    float colorFloat = std::fmod(ratio * 5.0f + ribbonTime_ * 0.22f, 5.0f);
    int idx0 = int(std::floor(colorFloat));
    float frac = colorFloat - float(idx0);
    ColorRGBA c1 = strandCols[idx0 % 6];
    ColorRGBA c2 = strandCols[(idx0 + 1) % 6];
    ColorRGBA c3 = strandCols[(idx0 + 2) % 6];
    float alpha = (ecoMode ? 0.22f : 0.42f) * (0.52f + std::sin(ratio * kPi) * 0.68f) * opacity;

    NVGpaint lg = nvgLinearGradient(vg, 0, h * 0.2f, w, h * 0.8f,
                                    mixC(c1, c2, frac).toNvg(alpha),
                                    mixC(c3, c1, frac).toNvg(alpha));
    nvgStrokeWidth(vg, (s == int(band1Count * 0.5f)) ? 1.8f : 1.05f);
    nvgBeginPath(vg);
    for (float x = 0; x <= w; x += xStep) {
      float nx = x / w;
      float phaseShift = ratio * 2.15f;
      float arch = std::sin(nx * kPi * 1.45f - ribbonTime_ * 0.62f + phaseShift) * (88.0f + ratio * 46.0f);
      float curl = std::cos(nx * kPi * 3.1f + ribbonTime_ * 0.84f - ratio * 2.8f) *
                   (32.0f + std::sin(ribbonTime_ * 0.5f + nx * 4.0f) * 16.0f);
      float spread = (ratio - 0.5f) * (95.0f + std::sin(nx * 5.2f + ribbonTime_ * 0.7f) * 58.0f);
      float y = h * (0.64f - nx * 0.24f) + arch + curl + spread;
      if (x == 0) nvgMoveTo(vg, x, y);
      else nvgLineTo(vg, x, y);
    }
    nvgStrokePaint(vg, lg);
    nvgStroke(vg);

    if (!ecoMode && (s % 3 == 1)) {
      ColorRGBA dotCol = mixC(c2, {1, 1, 1, 1}, 0.45f).withAlpha(0.52f * opacity);
      nvgFillColor(vg, dotCol.toNvg());
      for (float x = 10.0f; x <= w; x += 22.0f) {
        float nx = x / w;
        float phaseShift = ratio * 2.15f;
        float arch = std::sin(nx * kPi * 1.45f - ribbonTime_ * 0.62f + phaseShift) * (88.0f + ratio * 46.0f);
        float curl = std::cos(nx * kPi * 3.1f + ribbonTime_ * 0.84f - ratio * 2.8f) *
                     (32.0f + std::sin(ribbonTime_ * 0.5f + nx * 4.0f) * 16.0f);
        float spread = (ratio - 0.5f) * (95.0f + std::sin(nx * 5.2f + ribbonTime_ * 0.7f) * 58.0f);
        float y = h * (0.64f - nx * 0.24f) + arch + curl + spread;
        float dotR = 1.05f + 0.65f * std::sin(nx * 10.0f - ribbonTime_ * 2.0f + float(s));
        if (dotR > 0.7f) {
          nvgBeginPath(vg);
          nvgCircle(vg, x, y, dotR);
          nvgFill(vg);
        }
      }
    }
  }

  const int band2Count = 18;
  for (int s = 0; s < band2Count; ++s) {
    float ratio = float(s) / float(band2Count - 1);
    ColorRGBA c1 = strandCols[(s + 2) % 6];
    ColorRGBA c2 = strandCols[(s + 4) % 6];
    float alpha = (ecoMode ? 0.18f : 0.34f) * (0.45f + std::sin(ratio * kPi) * 0.65f) * opacity;
    NVGpaint lg = nvgLinearGradient(vg, w, h * 0.15f, 0, h * 0.85f,
                                    mixC(c1, c2, 0.35f).toNvg(alpha),
                                    mixC(c1, rgbCoral, 0.45f).toNvg(alpha));
    nvgStrokeWidth(vg, 1.0f);
    nvgBeginPath(vg);
    for (float x = 0; x <= w; x += xStep) {
      float nx = x / w;
      float phaseShift = ratio * 2.5f;
      float arch = std::cos(nx * kPi * 1.7f + ribbonTime_ * 0.54f - phaseShift) * (76.0f + ratio * 38.0f);
      float curl = std::sin(nx * kPi * 2.9f - ribbonTime_ * 0.72f + ratio * 3.1f) * 28.0f;
      float spread = (ratio - 0.5f) * (84.0f + std::cos(nx * 4.4f - ribbonTime_ * 0.6f) * 44.0f);
      float y = h * (0.34f + nx * 0.34f) + arch + curl + spread;
      if (x == 0) nvgMoveTo(vg, x, y);
      else nvgLineTo(vg, x, y);
    }
    nvgStrokePaint(vg, lg);
    nvgStroke(vg);
  }
  nvgRestore(vg);
}

void BackdropRenderer::drawBubblesBackdrop(NVGcontext* vg, GlEffects& fx, const PaletteTheme& t,
                                           bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  float fMin = std::min(w, h);
  if (!ecoMode) bubblesTime_ += lastDt_;

  ColorRGBA deepA = mixC(t.primary, t.skyHorizon, 0.52f);
  ColorRGBA deepB = mixC(t.secondary, t.skyMid, 0.54f);
  ColorRGBA deepC = mixC(t.accent, t.skyTop, 0.48f);

  ColorRGBA bubblePalette[6] = {
      t.accent, t.primary, t.secondary,
      {56 / 255.f, 224 / 255.f, 240 / 255.f, 1.0f},
      {168 / 255.f, 130 / 255.f, 255 / 255.f, 1.0f},
      {255 / 255.f, 132 / 255.f, 184 / 255.f, 1.0f},
  };

  // Blurred deep ambient gradient & background depth orbs via auxFb
  fx.endSceneCapture(vg);
  fx.beginAuxBlurCapture();
  nvgBeginFrame(vg, w, h, 1.0f);

  float shiftX = std::sin(bubblesTime_ * 0.36f) * w * 0.14f;
  float shiftY = std::cos(bubblesTime_ * 0.28f) * h * 0.14f;
  float mix1 = 0.5f + 0.5f * std::sin(bubblesTime_ * 0.45f);
  float mix2 = 0.5f + 0.5f * std::cos(bubblesTime_ * 0.38f);
  ColorRGBA bg0 = mixC(deepA, deepC, mix1);
  ColorRGBA bg1 = mixC(deepB, t.skyMid, mix2);
  NVGpaint bgG = nvgLinearGradient(vg, shiftX, shiftY, w - shiftX, h - shiftY,
                                   bg0.toNvg(), bg1.toNvg());
  nvgBeginPath(vg);
  nvgRect(vg, 0, 0, w, h);
  nvgFillPaint(vg, bgG);
  nvgFill(vg);

  auto drawBlob = [&](float bx, float by, ColorRGBA c, float radFrac) {
    float r = std::max(w, h) * radFrac;
    NVGpaint g = nvgRadialGradient(vg, bx * w, by * h, 0, r,
                                   mixC(c, t.primary, 0.35f).toNvg(ecoMode ? 0.18f : 0.32f),
                                   nvgRGBAf(0, 0, 0, 0));
    nvgBeginPath(vg);
    nvgCircle(vg, bx * w, by * h, r);
    nvgFillPaint(vg, g);
    nvgFill(vg);
  };
  drawBlob(0.2f + std::sin(bubblesTime_ * 0.32f) * 0.12f,
           0.72f + std::cos(bubblesTime_ * 0.25f) * 0.1f, t.accent, 0.52f);
  drawBlob(0.82f + std::cos(bubblesTime_ * 0.29f) * 0.1f,
           0.28f + std::sin(bubblesTime_ * 0.34f) * 0.1f, t.secondary, 0.54f);

  nvgGlobalCompositeOperation(vg, NVG_LIGHTER);
  for (auto& o : bgOrbs_) {
    if (!ecoMode) {
      o.x += o.vx * lastDt_;
      o.y += o.vy * lastDt_;
      if (o.y < -0.25f) o.y = 1.25f;
      if (o.x < -0.25f) o.x = 1.25f;
      if (o.x > 1.25f) o.x = -0.25f;
    }
    float ox = o.x * w, oy = o.y * h, orad = fMin * o.rNorm;
    ColorRGBA col = mixC(bubblePalette[o.idxA], bubblePalette[o.idxB],
                         0.5f + 0.5f * std::sin(bubblesTime_ * 0.35f + o.phase));
    NVGpaint og = nvgRadialGradient(vg, ox, oy, 0, orad,
                                    mixC(col, {1, 1, 1, 1}, 0.16f).toNvg(o.alpha * (ecoMode ? 0.5f : 1.0f)),
                                    nvgRGBAf(0, 0, 0, 0));
    nvgBeginPath(vg);
    nvgCircle(vg, ox, oy, orad);
    nvgFillPaint(vg, og);
    nvgFill(vg);
  }
  fx.endAuxBlurCaptureAndDraw(vg, 2, opacity);

  // Foreground optical bokeh bubbles + 48 sparkles in crisp native resolution
  nvgBeginFrame(vg, w, h, 1.0f);
  nvgSave(vg);
  nvgGlobalCompositeOperation(vg, NVG_LIGHTER);
  for (auto& b : fgBubbles_) {
    if (!ecoMode) {
      b.x += b.vx * lastDt_ + std::sin(bubblesTime_ * 0.7f + b.phase) * 0.004f * lastDt_;
      b.y += b.vy * lastDt_;
      if (b.y < -0.22f) b.y = 1.22f;
      if (b.x < -0.22f) b.x = 1.22f;
      if (b.x > 1.22f) b.x = -0.22f;
    }
    float cx = b.x * w;
    float cy = b.y * h;
    float r = fMin * b.rNorm * (0.94f + 0.08f * std::sin(bubblesTime_ * b.pulseSpeed + b.phase));
    ColorRGBA colA = bubblePalette[b.idxA];
    ColorRGBA colB = bubblePalette[b.idxB];
    float cmix = 0.5f + 0.5f * std::sin(bubblesTime_ * 0.45f + b.phase);
    ColorRGBA coreColor = mixC(colA, colB, cmix);
    float fade = (ecoMode ? 0.55f : 1.0f) * b.alpha *
                 (0.84f + 0.16f * std::sin(bubblesTime_ * b.pulseSpeed + b.phase)) * opacity;

    // Luminous inner body + defined soft optical bokeh rim
    NVGpaint bodyG = nvgRadialGradient(
        vg, cx - r * 0.18f, cy - r * 0.18f, r * 0.04f, r * 0.92f,
        mixC(coreColor, {1, 1, 1, 1}, 0.22f).toNvg(fade * 0.42f),
        mixC(coreColor, colB, 0.34f).toNvg(0.0f));
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, r);
    nvgFillPaint(vg, bodyG);
    nvgFill(vg);

    NVGpaint rimG = nvgRadialGradient(
        vg, cx, cy, r * 0.58f, r * 0.96f,
        mixC(coreColor, {1, 1, 1, 1}, 0.30f).toNvg(fade * 0.46f),
        nvgRGBAf(0, 0, 0, 0));
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, r);
    nvgFillPaint(vg, rimG);
    nvgFill(vg);
  }

  if (!ecoMode) {
    for (int i = 0; i < 48; ++i) {
      float spX = std::fmod(i * 0.754877f + 0.19f, 1.0f);
      float spY = std::fmod(i * 0.56984f + 0.05f, 1.0f);
      float spR = 1.0f + float(i % 3) * 0.65f;
      float spPhase = float(i) * 0.9f;
      float spSpeed = 0.8f + float(i % 5) * 0.25f;
      float sx = std::fmod(spX + std::sin(bubblesTime_ * 0.2f + spPhase) * 0.03f + 1.0f, 1.0f) * w;
      float sy = std::fmod(spY - bubblesTime_ * 0.012f + 10.0f, 1.0f) * h;
      float twinkle = 0.18f + 0.64f * std::pow(0.5f + 0.5f * std::sin(bubblesTime_ * spSpeed + spPhase), 2.0f);
      nvgBeginPath(vg);
      nvgCircle(vg, sx, sy, spR);
      nvgFillColor(vg, nvgRGBAf(224 / 255.f, 242 / 255.f, 254 / 255.f, twinkle * opacity));
      nvgFill(vg);
    }
  }
  nvgRestore(vg);
}

void BackdropRenderer::drawMatrixBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  static const char* kGlyphs[16] = {"0","1","8","5","N","E","O","N","X","5","5","<",">","+","*","#"};
  const float colSize = 26.0f;
  const float h = float(SCREEN_H);
  float fScale = lastDt_ * 60.0f;

  nvgFontFace(vg, "mono-semi");
  nvgFontSize(vg, 14.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);

  if (!ecoMode) ++matrixFrameCount_;

  for (size_t cIdx = 0; cIdx < matrixDrops_.size(); ++cIdx) {
    auto& d = matrixDrops_[cIdx];
    if (!ecoMode) {
      d.y += d.speed * fScale;
      if (d.y * colSize > h + 220.0f) d.y = -4.0f;
    }
    float x = float(cIdx) * colSize + 8.0f;
    if (ecoMode) {
      for (int k = 0; k < 6; ++k) {
        float y = std::fmod((d.y - float(k)) * colSize, h);
        if (y < 0) continue;
        ColorRGBA col = d.accent ? t.accent : t.primary;
        float alpha = std::max(0.06f, (0.42f - k * 0.06f) * 0.5f) * opacity;
        nvgFillColor(vg, col.toNvg(alpha));
        nvgText(vg, x, y, kGlyphs[(cIdx + k) % 16], nullptr);
      }
    } else {
      for (int trail = 0; trail < 9; ++trail) {
        float py = (d.y - float(trail)) * colSize;
        if (py < 0 || py > h) continue;
        float fade = std::max(0.0f, 1.0f - float(trail) / 9.0f);
        ColorRGBA col = (trail == 0) ? hexColor("#e0e7ff") : (d.accent ? t.accent : t.primary);
        float alpha = (trail == 0 ? 0.65f : fade * 0.36f) * opacity;
        nvgFillColor(vg, col.toNvg(alpha));
        nvgText(vg, x, py, kGlyphs[(cIdx * 3 + trail + (matrixFrameCount_ / 14)) % 16], nullptr);
      }
    }
  }
}

void BackdropRenderer::drawHighwayBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  float horizonY = h * 0.54f;
  float vanishX = w * 0.5f;
  float groundH = h - horizonY;
  const int zHorizon = 24;
  float roadHalfBottom = w * 0.36f;
  float roadHalfTop = roadHalfBottom / float(zHorizon);

  // 1. Distant Mountain Silhouette on horizon
  static const float kHwyMt[12][2] = {
      {0, 0}, {0.10f, -26}, {0.22f, -8}, {0.35f, -34}, {0.45f, -11}, {0.56f, -12},
      {0.68f, -32}, {0.82f, -10}, {0.93f, -28}, {1.0f, -6}, {1.0f, 0}, {0, 0},
  };
  nvgBeginPath(vg);
  nvgMoveTo(vg, 0, horizonY);
  for (int i = 1; i < 11; ++i) {
    nvgLineTo(vg, kHwyMt[i][0] * w, horizonY + kHwyMt[i][1]);
  }
  nvgClosePath(vg);
  nvgFillColor(vg, hexColor("#050a24", opacity).toNvg());
  nvgFill(vg);

  // 2. Ground Gradient
  NVGpaint gGrad = nvgLinearGradient(vg, 0, horizonY, 0, h,
                                     hexColor("#070e33", opacity).toNvg(),
                                     hexColor("#020413", opacity).toNvg());
  nvgBeginPath(vg);
  nvgRect(vg, 0, horizonY, w, groundH);
  nvgFillPaint(vg, gGrad);
  nvgFill(vg);

  // 3. Roadside Grid Lines
  int baseGridZ = int(std::floor(highwayFlyZ_));
  nvgStrokeWidth(vg, 1.0f);
  for (int i = 0; i <= zHorizon; ++i) {
    float zDist = float(baseGridZ + i + 1) - highwayFlyZ_;
    if (zDist < 1.0f) continue;
    float persp = 1.0f / zDist;
    float y = horizonY + groundH * persp;
    float a = std::min(0.24f, persp * 0.38f * (ecoMode ? 0.45f : 1.0f)) * opacity;
    nvgBeginPath(vg);
    nvgMoveTo(vg, 0, y);
    nvgLineTo(vg, w, y);
    nvgStrokeColor(vg, t.secondary.toNvg(a));
    nvgStroke(vg);
  }

  // 4. Highway Trapezoid
  NVGpaint roadGrad = nvgLinearGradient(vg, 0, horizonY, 0, h,
                                        hexColor("#09113a", opacity).toNvg(),
                                        hexColor("#03061a", opacity).toNvg());
  nvgBeginPath(vg);
  nvgMoveTo(vg, vanishX - roadHalfTop, horizonY);
  nvgLineTo(vg, vanishX + roadHalfTop, horizonY);
  nvgLineTo(vg, vanishX + roadHalfBottom, h);
  nvgLineTo(vg, vanishX - roadHalfBottom, h);
  nvgClosePath(vg);
  nvgFillPaint(vg, roadGrad);
  nvgFill(vg);

  // Asphalt sheen
  NVGpaint shL = nvgLinearGradient(vg, vanishX - roadHalfBottom * 0.45f, h, vanishX, h,
                                   t.primary.toNvg(0.0f), t.primary.toNvg(0.14f * opacity));
  nvgBeginPath(vg);
  nvgMoveTo(vg, vanishX - roadHalfTop, horizonY);
  nvgLineTo(vg, vanishX, horizonY);
  nvgLineTo(vg, vanishX, h);
  nvgLineTo(vg, vanishX - roadHalfBottom, h);
  nvgClosePath(vg);
  nvgFillPaint(vg, shL);
  nvgFill(vg);
  NVGpaint shR = nvgLinearGradient(vg, vanishX, h, vanishX + roadHalfBottom * 0.45f, h,
                                   t.primary.toNvg(0.14f * opacity), t.primary.toNvg(0.0f));
  nvgBeginPath(vg);
  nvgMoveTo(vg, vanishX, horizonY);
  nvgLineTo(vg, vanishX + roadHalfTop, horizonY);
  nvgLineTo(vg, vanishX + roadHalfBottom, h);
  nvgLineTo(vg, vanishX, h);
  nvgClosePath(vg);
  nvgFillPaint(vg, shR);
  nvgFill(vg);

  // Road shoulders
  nvgBeginPath(vg);
  nvgMoveTo(vg, vanishX - roadHalfTop, horizonY);
  nvgLineTo(vg, vanishX - roadHalfBottom, h);
  nvgMoveTo(vg, vanishX + roadHalfTop, horizonY);
  nvgLineTo(vg, vanishX + roadHalfBottom, h);
  if (!ecoMode) {
    nvgStrokeWidth(vg, 8.0f);
    nvgStrokeColor(vg, t.primary.toNvg(0.22f * opacity));
    nvgStroke(vg);
  }
  nvgStrokeWidth(vg, 2.6f);
  nvgStrokeColor(vg, t.primary.toNvg((ecoMode ? 0.55f : 0.92f) * opacity));
  nvgStroke(vg);

  // Inner guide lines
  nvgBeginPath(vg);
  nvgMoveTo(vg, vanishX - roadHalfTop * 0.82f, horizonY);
  nvgLineTo(vg, vanishX - roadHalfBottom * 0.82f, h);
  nvgMoveTo(vg, vanishX + roadHalfTop * 0.82f, horizonY);
  nvgLineTo(vg, vanishX + roadHalfBottom * 0.82f, h);
  nvgStrokeWidth(vg, 1.2f);
  nvgStrokeColor(vg, t.accent.toNvg((ecoMode ? 0.30f : 0.58f) * opacity));
  nvgStroke(vg);

  // Center dashes
  for (int i = zHorizon; i >= 0; --i) {
    int worldDashIdx = baseGridZ + i + 1;
    if (worldDashIdx % 2 != 0) continue;
    float zCenter = float(worldDashIdx) - highwayFlyZ_;
    float zNear = std::max(0.45f, zCenter - 0.55f);
    float zFar = std::min(float(zHorizon), zCenter + 0.55f);
    if (zFar <= 0.55f || zNear >= float(zHorizon)) continue;
    float pNear = 1.0f / zNear;
    float pFar = 1.0f / zFar;
    float y1 = horizonY + groundH * pFar;
    float y2 = horizonY + groundH * pNear;
    float w1 = std::max(1.5f, 11.0f * pFar);
    float w2 = std::max(2.0f, 11.0f * pNear);
    float a = std::min(0.95f, (0.20f + pNear * 0.85f) * (ecoMode ? 0.5f : 1.0f)) * opacity;
    nvgBeginPath(vg);
    nvgMoveTo(vg, vanishX - w1, y1);
    nvgLineTo(vg, vanishX + w1, y1);
    nvgLineTo(vg, vanishX + w2, y2);
    nvgLineTo(vg, vanishX - w2, y2);
    nvgClosePath(vg);
    nvgFillColor(vg, t.accent.toNvg(a));
    nvgFill(vg);
  }

  // Horizon glow line
  nvgStrokeWidth(vg, 2.0f);
  NVGpaint hlL = nvgLinearGradient(vg, 0, horizonY, w * 0.5f, horizonY,
                                   t.accent.toNvg(0.0f), t.primary.toNvg((ecoMode ? 0.45f : 0.88f) * opacity));
  nvgBeginPath(vg);
  nvgMoveTo(vg, 0, horizonY);
  nvgLineTo(vg, w * 0.5f, horizonY);
  nvgStrokePaint(vg, hlL);
  nvgStroke(vg);
  NVGpaint hlR = nvgLinearGradient(vg, w * 0.5f, horizonY, w, horizonY,
                                   t.primary.toNvg((ecoMode ? 0.45f : 0.88f) * opacity), t.accent.toNvg(0.0f));
  nvgBeginPath(vg);
  nvgMoveTo(vg, w * 0.5f, horizonY);
  nvgLineTo(vg, w, horizonY);
  nvgStrokePaint(vg, hlR);
  nvgStroke(vg);

  // Roadside varied cyber trees & glowing streetlamps back-to-front
  int baseRow = int(std::floor(highwayFlyZ_));
  for (int i = zHorizon - 1; i >= -2; --i) {
    int worldZ = baseRow + i + 1;
    float zDist = float(worldZ) - highwayFlyZ_;
    if (zDist < 0.22f || zDist > float(zHorizon)) continue;
    float persp = 1.0f / zDist;
    float groundY = horizonY + groundH * persp;
    float scale = persp * 1.18f;
    float alpha = std::min(1.0f, std::pow(std::min(1.0f, persp * 2.6f), 0.72f)) * opacity;

    if (((worldZ % 11 + 11) % 11 == 2) || ((worldZ % 11 + 11) % 11 == 7)) {
      int side = (worldZ % 2 == 0) ? -1 : 1;
      float lateralMult = 1.44f + float((std::abs(worldZ * 7) % 5)) * 0.11f;
      float tx = vanishX + float(side) * roadHalfBottom * lateralMult * persp;
      if (tx > -220.0f && tx < w + 220.0f) {
        int variant = std::abs(worldZ) % 4;
        float heightVar = 0.85f + (float(std::abs(worldZ * 13) % 7) / 6.0f) * 0.35f;
        float treeH = 118.0f * scale * heightVar;
        float ta = alpha * (ecoMode ? 0.5f : 0.86f);
        if (variant == 0) {
          float lean = float(side) * 14.0f * scale;
          float topX = tx + lean;
          float topY = groundY - treeH * 0.85f;
          nvgBeginPath(vg);
          nvgMoveTo(vg, tx, groundY);
          nvgQuadTo(vg, tx + lean * 0.35f, groundY - treeH * 0.45f, topX, topY);
          nvgStrokeWidth(vg, std::max(1.5f, 4.0f * scale));
          nvgStrokeColor(vg, t.secondary.toNvg(ta));
          nvgStroke(vg);

          static const float kFrond[5] = {-2.6f, -1.95f, -1.2f, -0.5f, 0.15f};
          nvgStrokeWidth(vg, std::max(1.1f, 2.0f * scale));
          nvgStrokeColor(vg, t.primary.toNvg(ta));
          for (int fi = 0; fi < 5; ++fi) {
            float ang = kFrond[fi];
            float len = (28.0f + (fi % 2) * 8.0f) * scale;
            nvgBeginPath(vg);
            nvgMoveTo(vg, topX, topY);
            nvgQuadTo(vg, topX + std::cos(ang) * len * 0.55f, topY + std::sin(ang) * len * 0.55f - 8.0f * scale,
                      topX + std::cos(ang) * len, topY + std::sin(ang) * len + 10.0f * scale);
            nvgStroke(vg);
          }
        } else if (variant == 1) {
          float topX = tx + float(side) * 3.0f * scale;
          nvgBeginPath(vg);
          nvgMoveTo(vg, tx, groundY);
          nvgLineTo(vg, topX, groundY - treeH * 0.35f);
          nvgStrokeWidth(vg, std::max(1.2f, 3.0f * scale));
          nvgStrokeColor(vg, t.secondary.toNvg(ta));
          nvgStroke(vg);

          nvgBeginPath(vg);
          nvgMoveTo(vg, topX, groundY - treeH);
          nvgBezierTo(vg, topX - 18 * scale, groundY - treeH * 0.65f,
                      topX - 15 * scale, groundY - treeH * 0.25f, topX, groundY - treeH * 0.22f);
          nvgBezierTo(vg, topX + 15 * scale, groundY - treeH * 0.25f,
                      topX + 18 * scale, groundY - treeH * 0.65f, topX, groundY - treeH);
          nvgFillColor(vg, hexColor("#050b29", ta).toNvg());
          nvgFill(vg);
          nvgStrokeWidth(vg, std::max(1.0f, 1.7f * scale));
          nvgStrokeColor(vg, t.accent.toNvg(ta));
          nvgStroke(vg);
        } else if (variant == 2) {
          float forkY = groundY - treeH * 0.48f;
          nvgBeginPath(vg);
          nvgMoveTo(vg, tx, groundY);
          nvgLineTo(vg, tx + side * 4.0f * scale, forkY);
          nvgLineTo(vg, tx - 14.0f * scale, forkY - treeH * 0.22f);
          nvgMoveTo(vg, tx + side * 4.0f * scale, forkY);
          nvgLineTo(vg, tx + 16.0f * scale, forkY - treeH * 0.18f);
          nvgStrokeWidth(vg, std::max(1.4f, 3.6f * scale));
          nvgStrokeColor(vg, t.secondary.toNvg(ta));
          nvgStroke(vg);

          struct Puff { float dx, dy, rx, ry; int col; };
          Puff puffs[3] = {
              {-14 * scale, forkY - treeH * 0.26f, 20 * scale, 12 * scale, 1},
              {15 * scale, forkY - treeH * 0.22f, 18 * scale, 11 * scale, 1},
              {2 * scale, forkY - treeH * 0.34f, 24 * scale, 14 * scale, 0},
          };
          for (const auto& pf : puffs) {
            nvgBeginPath(vg);
            nvgEllipse(vg, tx + pf.dx, pf.dy, std::max(2.0f, pf.rx), std::max(2.0f, pf.ry));
            nvgFillColor(vg, hexColor("#050b29", ta).toNvg());
            nvgFill(vg);
            nvgStrokeWidth(vg, std::max(1.0f, 1.5f * scale));
            nvgStrokeColor(vg, (pf.col == 0 ? t.primary : t.accent).toNvg(ta));
            nvgStroke(vg);
          }
        } else {
          float trunkTopY = groundY - treeH * 0.72f;
          nvgBeginPath(vg);
          nvgMoveTo(vg, tx, groundY);
          nvgLineTo(vg, tx - side * 5.0f * scale, trunkTopY);
          nvgStrokeWidth(vg, std::max(1.3f, 3.4f * scale));
          nvgStrokeColor(vg, t.secondary.toNvg(ta));
          nvgStroke(vg);

          auto drawPad = [&](float dx, float cy, float r, ColorRGBA col) {
            nvgBeginPath(vg);
            nvgEllipse(vg, tx + dx, cy, std::max(2.0f, r * 1.15f), std::max(2.0f, r * 0.7f));
            nvgFillColor(vg, hexColor("#050b29", ta).toNvg());
            nvgFill(vg);
            nvgStrokeWidth(vg, std::max(1.0f, 1.6f * scale));
            nvgStrokeColor(vg, col.toNvg(ta));
            nvgStroke(vg);
          };
          drawPad(-side * 12.0f * scale, groundY - treeH * 0.56f, 16.0f * scale, t.accent);
          drawPad(side * 8.0f * scale, groundY - treeH * 0.76f, 21.0f * scale, t.primary);
        }
      }
    }

    if ((worldZ % 4 + 4) % 4 == 0) {
      float lampWorldX = roadHalfBottom * 1.12f;
      for (int side : {-1, 1}) {
        float lx = vanishX + float(side) * lampWorldX * persp;
        if (lx < -160.0f || lx > w + 160.0f) continue;
        float poleH = 128.0f * scale;
        float armLen = 26.0f * scale * float(-side);
        float topY = groundY - poleH;
        float headX = lx + armLen;
        float headY = topY + 3.0f * scale;
        float la = alpha * (ecoMode ? 0.55f : 0.92f);

        nvgBeginPath(vg);
        nvgMoveTo(vg, lx, groundY);
        nvgLineTo(vg, lx, topY + 12.0f * scale);
        nvgQuadTo(vg, lx, topY, headX, headY);
        nvgStrokeWidth(vg, std::max(1.2f, 2.8f * scale));
        nvgStrokeColor(vg, nvgRGBAf(148 / 255.f, 163 / 255.f, 214 / 255.f, 0.72f * la));
        nvgStroke(vg);

        if (!ecoMode && scale > 0.26f) {
          NVGpaint cone = nvgRadialGradient(vg, headX, headY, 2.0f * scale, poleH * 0.9f,
                                            t.accent.toNvg(0.22f * la), nvgRGBAf(0, 0, 0, 0));
          nvgBeginPath(vg);
          nvgMoveTo(vg, headX - 4.0f * scale, headY);
          nvgLineTo(vg, headX + 4.0f * scale, headY);
          nvgLineTo(vg, headX + 38.0f * scale, groundY);
          nvgLineTo(vg, headX - 38.0f * scale, groundY);
          nvgClosePath(vg);
          nvgFillPaint(vg, cone);
          nvgFill(vg);
        }
        if (!ecoMode) {
          nvgBeginPath(vg);
          nvgEllipse(vg, headX, headY, std::max(4.0f, 12.0f * scale), std::max(2.5f, 5.5f * scale));
          nvgFillColor(vg, t.accent.toNvg(0.33f * la));
          nvgFill(vg);
        }
        nvgBeginPath(vg);
        nvgEllipse(vg, headX, headY, std::max(2.0f, 6.5f * scale), std::max(1.2f, 2.8f * scale));
        nvgFillColor(vg, hexColor("#e0f2fe", la).toNvg());
        nvgFill(vg);
      }
    }
  }

  if (!ecoMode) highwayFlyZ_ += 0.068f * (lastDt_ * 60.0f);
}

void BackdropRenderer::drawTunnelBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  float cx = w * 0.5f;
  float cy = h * 0.48f;
  float maxR = std::hypot(w, h) * 0.65f;
  const int sides = 8;
  const int ringCount = 12;

  nvgStrokeWidth(vg, 1.0f);
  nvgStrokeColor(vg, t.secondary.toNvg((ecoMode ? 0.10f : 0.18f) * opacity));
  for (int s = 0; s < sides; ++s) {
    float ang = (float(s) / sides) * 2.0f * kPi + kPi / 8.0f;
    nvgBeginPath(vg);
    nvgMoveTo(vg, cx + std::cos(ang) * 18.0f, cy + std::sin(ang) * 18.0f);
    nvgLineTo(vg, cx + std::cos(ang) * maxR, cy + std::sin(ang) * maxR);
    nvgStroke(vg);
  }

  for (int i = 0; i < ringCount; ++i) {
    float tf = std::fmod(float(i) / ringCount + tunnelProgress_, 1.0f);
    float depth = std::pow(tf, 2.35f);
    float r = 18.0f + depth * maxR;
    nvgBeginPath(vg);
    for (int s = 0; s <= sides; ++s) {
      float ang = (float(s) / sides) * 2.0f * kPi + kPi / 8.0f;
      float px = cx + std::cos(ang) * r;
      float py = cy + std::sin(ang) * r * 0.72f;
      if (s == 0) nvgMoveTo(vg, px, py);
      else nvgLineTo(vg, px, py);
    }
    ColorRGBA col = (i % 2 == 0) ? t.primary : t.accent;
    float a = std::min(0.65f, depth * (ecoMode ? 0.35f : 0.78f)) * opacity;
    nvgStrokeWidth(vg, 1.0f + depth * 2.2f);
    nvgStrokeColor(vg, col.toNvg(a));
    nvgStroke(vg);
  }
  if (!ecoMode) {
    tunnelProgress_ = std::fmod(tunnelProgress_ + 0.0028f * (lastDt_ * 60.0f), 1.0f);
  }
}

void BackdropRenderer::drawFirefliesBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  if (!ecoMode) firefliesTime_ += 0.018f * (lastDt_ * 60.0f);

  // Soft forest mist bottom 30%
  NVGpaint mist = nvgLinearGradient(vg, 0, h * 0.70f, 0, h,
                                    nvgRGBAf(3 / 255.f, 7 / 255.f, 28 / 255.f, 0.0f),
                                    nvgRGBAf(2 / 255.f, 6 / 255.f, 22 / 255.f, 0.92f * opacity));
  nvgBeginPath(vg);
  nvgRect(vg, 0, h * 0.70f, w, h * 0.30f);
  nvgFillPaint(vg, mist);
  nvgFill(vg);

  // Dark meadow ridge bottom 14%
  nvgBeginPath(vg);
  nvgMoveTo(vg, 0, h);
  nvgLineTo(vg, 0, h * 0.88f);
  for (float x = 0; x <= w; x += 36.0f) {
    float y = h * 0.88f - std::sin(x * 0.007f) * 14.0f - std::cos(x * 0.019f) * 8.0f - std::sin(x * 0.043f) * 4.0f;
    nvgLineTo(vg, x, y);
  }
  nvgLineTo(vg, w, h);
  nvgClosePath(vg);
  nvgFillColor(vg, hexColor("#040a21", opacity).toNvg());
  nvgFill(vg);

  // 48 fireflies
  for (int idx = 0; idx < 48; ++idx) {
    float bx = std::fmod(idx * 0.6180339f + 0.13f, 0.94f) + 0.03f;
    float by = 0.2f + std::fmod(idx * 0.381966f + 0.09f, 0.74f);
    float speedX = 0.18f + float(idx % 5) * 0.05f;
    float speedY = 0.15f + float(idx % 4) * 0.05f;
    float ampX = 0.018f + float(idx % 4) * 0.009f;
    float ampY = 0.016f + float(idx % 3) * 0.010f;
    float blinkSpeed = 0.58f + float(idx % 7) * 0.14f;
    float blinkPhase = idx * 0.95f;
    float radius = 2.0f + float(idx % 4) * 0.85f;

    ColorRGBA color = (idx % 5 == 0) ? t.accent
                    : (idx % 7 == 0) ? t.primary
                    : (idx % 2 == 0) ? hexColor("#fde047")
                                     : hexColor("#bef264");

    float cx = (bx + std::sin(firefliesTime_ * speedX + idx * 1.7f) * ampX) * w;
    float cy = (by + std::cos(firefliesTime_ * speedY + idx * 2.3f) * ampY) * h;
    float rawGlow = ecoMode ? 0.52f
                            : (0.12f + 0.88f * std::pow(0.5f + 0.5f * std::sin(firefliesTime_ * blinkSpeed + blinkPhase), 2.2f));
    float zoneScale = (std::fabs(bx - 0.5f) < 0.25f && std::fabs(by - 0.46f) < 0.19f) ? 0.5f : 1.0f;

    float glowR = radius * (4.1f + rawGlow * 2.5f);
    float gAlpha = (ecoMode ? 0.25f : 0.51f) * rawGlow * zoneScale * opacity;
    NVGpaint g = nvgRadialGradient(vg, cx, cy, 0.6f, glowR, color.toNvg(gAlpha), nvgRGBAf(0, 0, 0, 0));
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, glowR);
    nvgFillPaint(vg, g);
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, radius * 0.64f);
    nvgFillColor(vg, color.toNvg((ecoMode ? 0.33f : 0.64f) * rawGlow * zoneScale * opacity));
    nvgFill(vg);

    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, radius * 0.28f);
    nvgFillColor(vg, hexColor("#fef9c3", (ecoMode ? 0.21f : 0.43f) * rawGlow * zoneScale * opacity).toNvg());
    nvgFill(vg);
  }
}

void BackdropRenderer::drawPrismBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  float reach = std::hypot(w, h) * 1.45f;
  if (!ecoMode) prismTime_ += lastDt_;

  struct Beam { float ox, oy, baseAngle, sway, speed, width; int rA, rB; float alpha, phase; };
  static const Beam kBeams[6] = {
      {0.14f, -0.18f, 0.96f, 0.08f, 0.28f, 170, 0, 2, 0.15f, 0.2f},
      {0.28f, -0.22f, 1.06f, 0.07f, 0.22f, 220, 2, 1, 0.13f, 1.4f},
      {0.44f, -0.20f, 1.18f, 0.09f, 0.31f, 150, 1, 0, 0.12f, 2.6f},
      {0.78f, -0.18f, 2.12f, 0.08f, 0.24f, 195, 2, 0, 0.14f, 3.9f},
      {0.90f, -0.16f, 2.24f, 0.07f, 0.27f, 155, 0, 1, 0.12f, 5.1f},
      {0.58f, -0.24f, 1.48f, 0.06f, 0.19f, 240, 1, 2, 0.10f, 0.9f},
  };
  auto resolveRole = [&](int r) { return (r == 0) ? t.primary : (r == 1 ? t.secondary : t.accent); };

  nvgSave(vg);
  nvgGlobalCompositeOperation(vg, NVG_LIGHTER);
  for (const auto& b : kBeams) {
    float angle = b.baseAngle + std::sin(prismTime_ * b.speed + b.phase) * b.sway;
    float breathe = 0.72f + 0.28f * std::sin(prismTime_ * (b.speed * 1.6f) + b.phase * 1.3f);
    float sx = b.ox * w, sy = b.oy * h;
    float dx = std::cos(angle), dy = std::sin(angle);
    float nx = -dy, ny = dx;
    float hw0 = b.width * 0.22f, hw1 = b.width * 1.35f;
    float ex = sx + dx * reach, ey = sy + dy * reach;
    float ba = (ecoMode ? 0.45f : 1.0f) * b.alpha * 0.72f * breathe * opacity;
    ColorRGBA cA = resolveRole(b.rA);
    ColorRGBA cB = resolveRole(b.rB);
    ColorRGBA cCenter = lerpColor(lerpColor(cA, cB, 0.5f), {1.0f, 1.0f, 1.0f, 1.0f}, 0.18f);

    // Split lateral gradient left->center (colorA->luminous core) and center->right (luminous core->colorB)
    NVGpaint gL = nvgLinearGradient(vg, sx + nx * hw1 * 0.55f, sy + ny * hw1 * 0.55f, sx, sy,
                                    cA.toNvg(0.0f), cCenter.toNvg(ba));
    nvgBeginPath(vg);
    nvgMoveTo(vg, sx + nx * hw0, sy + ny * hw0);
    nvgLineTo(vg, ex + nx * hw1, ey + ny * hw1);
    nvgLineTo(vg, ex, ey);
    nvgLineTo(vg, sx, sy);
    nvgClosePath(vg);
    nvgFillPaint(vg, gL);
    nvgFill(vg);

    NVGpaint gR = nvgLinearGradient(vg, sx, sy, sx - nx * hw1 * 0.55f, sy - ny * hw1 * 0.55f,
                                    cCenter.toNvg(ba), cB.toNvg(0.0f));
    nvgBeginPath(vg);
    nvgMoveTo(vg, sx, sy);
    nvgLineTo(vg, ex, ey);
    nvgLineTo(vg, ex - nx * hw1, ey - ny * hw1);
    nvgLineTo(vg, sx - nx * hw0, sy - ny * hw0);
    nvgClosePath(vg);
    nvgFillPaint(vg, gR);
    nvgFill(vg);
  }
  nvgRestore(vg);

  // 24 Floating Crystalline Facets
  for (int idx = 0; idx < 24; ++idx) {
    float bx = std::fmod(idx * 0.6180339f + 0.08f, 0.92f) + 0.04f;
    float by = std::fmod(idx * 0.381966f + 0.12f, 0.84f) + 0.08f;
    int sides = (idx % 3 == 0) ? 4 : (idx % 3 == 1 ? 6 : 3);
    float size = 16.0f + float(idx % 5) * 11.0f;
    float rot = std::fmod(idx * 0.7f, 2.0f * kPi);
    float rotSpeed = (idx % 2 == 0 ? 1.0f : -1.0f) * (0.12f + float(idx % 4) * 0.05f);
    float driftX = 0.015f + float(idx % 3) * 0.008f;
    float driftY = 0.018f + float(idx % 4) * 0.007f;
    float phase = idx * 1.15f;
    ColorRGBA fColor = resolveRole(idx % 3);
    float baseA = 0.14f + float(idx % 4) * 0.045f;

    float cx = (bx + std::sin(prismTime_ * 0.26f + phase) * driftX) * w;
    float cy = (by + std::cos(prismTime_ * 0.22f + phase * 1.2f) * driftY) * h;
    float ang = rot + prismTime_ * rotSpeed;
    float shimmer = 0.65f + 0.35f * std::sin(prismTime_ * 0.8f + phase);
    float fa = (ecoMode ? 0.45f : 1.0f) * baseA * shimmer * opacity;

    nvgSave(vg);
    nvgTranslate(vg, cx, cy);
    nvgRotate(vg, ang);
    nvgBeginPath(vg);
    for (int i = 0; i < sides; ++i) {
      float a = (float(i) / sides) * 2.0f * kPi;
      float px = std::cos(a) * size;
      float py = std::sin(a) * size * (sides == 4 ? 1.32f : 1.0f);
      if (i == 0) nvgMoveTo(vg, px, py);
      else nvgLineTo(vg, px, py);
    }
    nvgClosePath(vg);
    NVGpaint fg = nvgLinearGradient(vg, -size, -size, size, size,
                                    fColor.toNvg(0.27f * fa), nvgRGBAf(1, 1, 1, 0.04f * fa));
    nvgFillPaint(vg, fg);
    nvgFill(vg);

    nvgStrokeWidth(vg, 1.2f);
    nvgStrokeColor(vg, fColor.toNvg((ecoMode ? 0.35f : 0.65f) * baseA * shimmer * opacity));
    nvgStroke(vg);

    nvgBeginPath(vg);
    nvgMoveTo(vg, 0, -size * (sides == 4 ? 1.32f : 1.0f));
    nvgLineTo(vg, 0, size * (sides == 4 ? 1.32f : 1.0f));
    nvgStrokeWidth(vg, 0.8f);
    nvgStrokeColor(vg, nvgRGBAf(1, 1, 1, 0.35f * fa));
    nvgStroke(vg);
    nvgRestore(vg);
  }
}

void BackdropRenderer::drawVoidBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity) {
  float w = float(SCREEN_W);
  float h = float(SCREEN_H);
  float maxDim = std::max(w, h);
  if (!ecoMode) voidTime_ += 0.015f * (lastDt_ * 60.0f);

  struct Patch { float bx, by, r, sx, sy, sr, sa, p, baseA; int role; };
  static const Patch kPatches[6] = {
      {0.28f, 0.34f, 0.34f, 0.11f, 0.08f, 0.14f, 0.17f, 0.4f, 0.14f, 0},
      {0.72f, 0.62f, 0.38f, 0.09f, 0.12f, 0.11f, 0.15f, 2.1f, 0.12f, 2},
      {0.50f, 0.48f, 0.42f, 0.07f, 0.09f, 0.13f, 0.12f, 4.3f, 0.11f, 1},
      {0.22f, 0.68f, 0.36f, 0.10f, 0.07f, 0.15f, 0.16f, 1.5f, 0.42f, 3},
      {0.76f, 0.28f, 0.34f, 0.08f, 0.11f, 0.12f, 0.14f, 3.6f, 0.38f, 4},
      {0.52f, 0.20f, 0.28f, 0.12f, 0.09f, 0.16f, 0.19f, 5.2f, 0.09f, 2},
  };
  for (const auto& pt : kPatches) {
    ColorRGBA col = (pt.role == 0) ? t.primary
                  : (pt.role == 1) ? t.secondary
                  : (pt.role == 2) ? t.accent
                  : (pt.role == 3) ? hexColor("#01030e")
                                   : hexColor("#010310");
    float cx = (pt.bx + std::sin(voidTime_ * pt.sx + pt.p) * 0.09f) * w;
    float cy = (pt.by + std::cos(voidTime_ * pt.sy + pt.p * 1.3f) * 0.08f) * h;
    float radius = maxDim * pt.r * (0.84f + 0.24f * std::sin(voidTime_ * pt.sr + pt.p * 0.7f));
    float alphaWave = 0.62f + 0.38f * std::sin(voidTime_ * pt.sa + pt.p * 1.9f);
    float a = pt.baseA * alphaWave * (ecoMode ? 0.5f : 1.0f) * opacity;

    NVGpaint g = nvgRadialGradient(vg, cx, cy, 0, radius, col.toNvg(a), nvgRGBAf(0, 0, 0, 0));
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, radius);
    nvgFillPaint(vg, g);
    nvgFill(vg);
  }

  // Horizon hairline at bottom 22% (opacity-28)
  float lineY = h * 0.78f;
  NVGpaint hL = nvgLinearGradient(vg, 0, lineY, w * 0.5f, lineY,
                                  t.primary.toNvg(0.0f), t.primary.toNvg(0.112f * opacity));
  nvgBeginPath(vg);
  nvgRect(vg, 0, lineY, w * 0.5f, 1.0f);
  nvgFillPaint(vg, hL);
  nvgFill(vg);
  NVGpaint hR = nvgLinearGradient(vg, w * 0.5f, lineY, w, lineY,
                                  t.accent.toNvg(0.112f * opacity), t.accent.toNvg(0.0f));
  nvgBeginPath(vg);
  nvgRect(vg, w * 0.5f, lineY, w * 0.5f, 1.0f);
  nvgFillPaint(vg, hR);
  nvgFill(vg);
}

} // namespace neon85
