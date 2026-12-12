#pragma once

#include "gl_effects.hpp"
#include "nanovg.h"
#include "types.hpp"
#include <ctime>

namespace neon85 {

struct ClockTimeInfo {
  struct tm localTm {};
  int millis = 0;
  int gmtoffMinutes = 420; // UTC+7 fallback
  int64_t steadyMs = 0;
};

class ClockFacesRenderer {
 public:
  void render(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
              ClockStyle style, bool is24Hour, bool showSeconds, bool ecoMode,
              const PaletteTheme& theme, float stageTop, float stageBot, float alpha = 1.0f);

 private:
  struct DigitSlotAnim {
    char curr = '0';
    char prev = '0';
    int64_t changedAtMs = -10000;
    bool initialized = false;

    void update(char nextChar, int64_t nowMs) {
      if (!initialized) {
        curr = nextChar;
        prev = nextChar;
        initialized = true;
        return;
      }
      if (nextChar != curr) {
        prev = curr;
        curr = nextChar;
        changedAtMs = nowMs;
      }
    }
  };

  struct FlipAnim {
    std::string curr;
    std::string prev;
    int64_t changedAtMs = -10000;
    bool initialized = false;

    void update(const std::string& nextVal, int64_t nowMs) {
      if (!initialized) {
        curr = nextVal;
        prev = nextVal;
        initialized = true;
        return;
      }
      if (nextVal != curr) {
        prev = curr;
        curr = nextVal;
        changedAtMs = nowMs;
      }
    }
  };

  void renderDigital(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                     bool is24Hour, bool showSeconds, bool ecoMode,
                     const PaletteTheme& theme, float cx, float cy);
  void renderSegment(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                     bool is24Hour, bool showSeconds, bool ecoMode,
                     const PaletteTheme& theme, float cx, float cy);
  void renderFlip(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                  bool is24Hour, bool showSeconds, bool ecoMode,
                  const PaletteTheme& theme, float cx, float cy);
  void renderAnalog(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                    bool is24Hour, bool showSeconds, bool ecoMode,
                    const PaletteTheme& theme, float cx, float cy);
  void renderMatrix(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                    bool is24Hour, bool showSeconds, bool ecoMode,
                    const PaletteTheme& theme, float cx, float cy);
  void renderRadar(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                   bool is24Hour, bool showSeconds, bool ecoMode,
                   const PaletteTheme& theme, float cx, float cy);
  void renderGlassDual(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                       bool is24Hour, bool showSeconds, bool ecoMode,
                       const PaletteTheme& theme, float cx, float cy);
  void renderGlassCrystal(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                          bool is24Hour, bool showSeconds, bool ecoMode,
                          const PaletteTheme& theme, float cx, float cy);
  void renderFallingBars(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                         bool is24Hour, bool showSeconds, bool ecoMode,
                         const PaletteTheme& theme, float cx, float cy);
  void renderMinimal(NVGcontext* vg, GlEffects& gfx, const ClockTimeInfo& t,
                     bool is24Hour, bool showSeconds, bool ecoMode,
                     const PaletteTheme& theme, float cx, float cy);

  DigitSlotAnim digitalSlots_[6]{};
  DigitSlotAnim fallingSlots_[6]{};
  DigitSlotAnim minimalSlots_[4]{};
  FlipAnim flipCards_[3]{};
  float activeRenderAlpha_ = 1.0f;
};

} // namespace neon85
