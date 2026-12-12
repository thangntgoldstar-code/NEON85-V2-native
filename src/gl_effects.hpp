#pragma once

#include <GLES2/gl2.h>
#include <string>
#include "nanovg.h"
#include "types.hpp"

struct NVGLUframebuffer;

namespace neon85 {

struct FontSet {
  int orbitronBold = -1;
  int orbitronExtra = -1;
  int chakraMedium = -1;
  int chakraSemi = -1;
  int chakraBold = -1;
  int monoSemi = -1;
  int jakartaMedium = -1;
  int jakartaSemi = -1;
};

class GlEffects {
 public:
  bool init(NVGcontext* vg, const std::string& appDir);
  void shutdown();

  // Pass 1: Render backdrop scene into sceneFbo (1280x720)
  void beginSceneCapture();
  void endSceneCapture(NVGcontext* vg);

  // Generates light separable Gaussian blur into blurFboB (subtle frosted glass UI blur)
  void updateBlurTexture(int blurRadiusPasses = 1);

  // Draws the captured sceneFbo fullscreen to default framebuffer (0)
  void bindSceneForUiOverlay();
  void blitSceneToScreen(int vx = 0, int vy = 0, int vw = SCREEN_W, int vh = SCREEN_H);

  // Soft-blur utility for fluid / bubbles backdrop layers (Gaussian multi-pass)
  void beginAuxBlurCapture();
  void endAuxBlurCaptureAndDraw(NVGcontext* vg, int passes, float alpha = 1.0f);

  // Seamless stripe-free mask capture + GLES2 shader compositing helpers (for text reflections & sweeps)
  void beginMaskCapture(NVGcontext* vg);
  void endMaskVertFade(NVGcontext* vg, float reflTop, float reflH,
                       float aTop, float aMid, float aBot, float midFrac,
                       float containerAlpha, int activeSaves);
  void endMaskHorizSweep(NVGcontext* vg, float startX, float spanW, float sweepFrac,
                         ColorRGBA colPrimary, ColorRGBA colAccent,
                         float containerAlpha, int activeSaves);

  // Final pass: full-screen CRT scanline & elliptical vignette over everything
  void drawCrtScanlinesOverlay(int vx = 0, int vy = 0, int vw = SCREEN_W, int vh = SCREEN_H);

  // Glassmorphism & neon UI helpers using live blurred backdrop
  void drawFrostedPanel(NVGcontext* vg, float x, float y, float w, float h, float radius,
                        ColorRGBA tintColor, ColorRGBA borderColor, float borderWidth = 1.0f,
                        float topSheenAlpha = 0.09f, ColorRGBA shadowGlow = {0, 0, 0, 0},
                        float shadowSpread = 0.0f, float shadowAlpha = 0.14f,
                        float blurOpacity = 0.94f);

  void drawNeonGlowBox(NVGcontext* vg, float x, float y, float w, float h, float radius,
                       ColorRGBA glowColor, float spread, float baseAlpha);

  void drawFocusOutline(NVGcontext* vg, float x, float y, float w, float h, float radius,
                        float alpha = 0.88f, ColorRGBA col = {1.0f, 1.0f, 1.0f, 1.0f});

  void drawGradientButton(NVGcontext* vg, float x, float y, float w, float h, float radius,
                          ColorRGBA startCol, ColorRGBA endCol, ColorRGBA borderCol,
                          float borderWidth, ColorRGBA glowCol, float glowSpread);

  // Text helpers with soft neon glow halos
  void drawGlowText(NVGcontext* vg, float x, float y, const char* text,
                    ColorRGBA textCol, ColorRGBA glowCol1, float blur1,
                    ColorRGBA glowCol2, float blur2);

  const FontSet& fonts() const { return fonts_; }
  int blurImageHandle() const;

 private:
  bool compileShaders();
  void drawTexturedQuad(GLuint prog, GLuint tex, float uStepX, float uStepY,
                        float keepAlpha, float flipY, float alpha);
  void drawMaskCompositeQuad(GLuint prog, GLuint tex);
  void restoreUiFrameAfterMask(NVGcontext* vg, float containerAlpha, int activeSaves);

  NVGcontext* vg_ = nullptr;
  NVGLUframebuffer* sceneFb_ = nullptr;
  NVGLUframebuffer* blurFbA_ = nullptr;
  NVGLUframebuffer* blurFbB_ = nullptr;
  NVGLUframebuffer* auxFb_ = nullptr;
  NVGLUframebuffer* maskFb_ = nullptr;

  float maskXform_[6] = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};

  GLuint quadVbo_ = 0;
  GLuint progBlit_ = 0;
  GLuint progBlur_ = 0;
  GLuint progCrt_ = 0;
  GLuint progVertFade_ = 0;
  GLuint progHorizSweep_ = 0;

  FontSet fonts_{};
};

} // namespace neon85
