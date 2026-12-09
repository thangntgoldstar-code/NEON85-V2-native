#pragma once

#include "gl_effects.hpp"
#include "nanovg.h"
#include "types.hpp"
#include <vector>

namespace neon85 {

class BackdropRenderer {
 public:
  void init();
  void render(NVGcontext* vg, GlEffects& fx, BackdropStyle targetStyle,
              const PaletteTheme& theme, bool ecoMode, bool minimalMode,
              float transitionSec, float dtSec);

 private:
  struct WarpStar { float x, y, z; int role; };
  struct Meteor { float x, y, vx, vy, life, maxLife, len; int role; };
  struct MatrixDrop { float y, speed; bool accent; };
  struct BubbleOrb { float x, y, vx, vy, rNorm, phase, pulseSpeed, alpha; int idxA, idxB; };
  struct CityWindow { float wx, wy, ww, wh, alpha, twinkleDur, twinkleDelay; bool warm, anim; };
  struct CityBuilding { float x, w, h; int roof; std::vector<CityWindow> windows; };

  void renderStyle(NVGcontext* vg, GlEffects& fx, BackdropStyle style,
                   const PaletteTheme& theme, bool ecoMode, float opacity);

  void drawSkyGradient(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawStarsAndMeteors(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);

  void drawGridBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawWarpBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawWaveBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawRainBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawAuroraBackdrop(NVGcontext* vg, GlEffects& fx, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawFluidBackdrop(NVGcontext* vg, GlEffects& fx, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawRibbonBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawBubblesBackdrop(NVGcontext* vg, GlEffects& fx, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawMatrixBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawHighwayBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawTunnelBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawFirefliesBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawPrismBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);
  void drawVoidBackdrop(NVGcontext* vg, const PaletteTheme& t, bool ecoMode, float opacity);

  bool initialized_ = false;
  double animTime_ = 0.0;
  float lastDt_ = 0.016f;
  uint32_t rng_ = 0x9E3779B9u;

  BackdropStyle activeStyle_ = BackdropStyle::Grid;
  BackdropStyle prevStyle_ = BackdropStyle::Grid;
  float fadeElapsed_ = 1.0f;
  float fadeDuration_ = 0.95f;

  // Persistent backdrop simulation states
  std::vector<WarpStar> warpStars_;
  std::vector<Meteor> meteors_;
  int nextMeteorFrames_ = 90;
  float wavePhase_ = 0.0f;
  std::vector<MatrixDrop> matrixDrops_;
  int matrixFrameCount_ = 0;
  float tunnelProgress_ = 0.0f;
  float highwayFlyZ_ = 0.0f;
  float gridScrollT_ = 0.0f;
  float auroraTime_ = 0.0f;
  float fluidTime_ = 0.0f;
  float ribbonTime_ = 0.0f;
  float bubblesTime_ = 0.0f;
  float firefliesTime_ = 0.0f;
  float prismTime_ = 0.0f;
  float voidTime_ = 0.0f;

  std::vector<BubbleOrb> bgOrbs_;
  std::vector<BubbleOrb> fgBubbles_;
  std::vector<CityBuilding> cityBuildings_;

  float rand01();
};

} // namespace neon85
