#include "icons.hpp"
#include <cmath>

namespace neon85 {

namespace {
constexpr float kPi = 3.14159265358979323846f;
}

void drawIcon(NVGcontext* vg, IconId id, float cx, float cy, float size, ColorRGBA color,
              float strokeScale) {
  nvgSave(vg);
  nvgTranslate(vg, cx, cy);
  float s = size / 24.0f;
  nvgScale(vg, s, s);
  nvgTranslate(vg, -12.0f, -12.0f);

  nvgStrokeColor(vg, color.toNvg());
  nvgFillColor(vg, color.toNvg());
  nvgStrokeWidth(vg, 2.0f * strokeScale);
  nvgLineCap(vg, NVG_ROUND);
  nvgLineJoin(vg, NVG_ROUND);

  auto beginStroke = [&]() { nvgBeginPath(vg); };
  auto finishStroke = [&]() { nvgStroke(vg); };

  switch (id) {
    case IconId::Clock: {
      beginStroke();
      nvgCircle(vg, 12, 12, 10);
      nvgMoveTo(vg, 12, 6);
      nvgLineTo(vg, 12, 12);
      nvgLineTo(vg, 16, 14);
      finishStroke();
      break;
    }
    case IconId::Calendar: {
      beginStroke();
      nvgRoundedRect(vg, 3, 4, 18, 18, 2);
      nvgMoveTo(vg, 16, 2);
      nvgLineTo(vg, 16, 6);
      nvgMoveTo(vg, 8, 2);
      nvgLineTo(vg, 8, 6);
      nvgMoveTo(vg, 3, 10);
      nvgLineTo(vg, 21, 10);
      finishStroke();
      break;
    }
    case IconId::Timer: {
      beginStroke();
      nvgMoveTo(vg, 10, 2);
      nvgLineTo(vg, 14, 2);
      nvgMoveTo(vg, 12, 14);
      nvgLineTo(vg, 15, 11);
      nvgCircle(vg, 12, 14, 8);
      finishStroke();
      break;
    }
    case IconId::Hourglass: {
      beginStroke();
      nvgMoveTo(vg, 5, 22);
      nvgLineTo(vg, 19, 22);
      nvgMoveTo(vg, 5, 2);
      nvgLineTo(vg, 19, 2);
      nvgMoveTo(vg, 17, 22);
      nvgLineTo(vg, 17, 17.8f);
      nvgBezierTo(vg, 17, 16.3f, 15.6f, 14.9f, 12, 12);
      nvgBezierTo(vg, 8.4f, 9.1f, 7, 7.7f, 7, 6.2f);
      nvgLineTo(vg, 7, 2);
      nvgMoveTo(vg, 7, 22);
      nvgLineTo(vg, 7, 17.8f);
      nvgBezierTo(vg, 7, 16.3f, 8.4f, 14.9f, 12, 12);
      nvgBezierTo(vg, 15.6f, 9.1f, 17, 7.7f, 17, 6.2f);
      nvgLineTo(vg, 17, 2);
      finishStroke();
      break;
    }
    case IconId::AlarmClock: {
      beginStroke();
      nvgCircle(vg, 12, 13, 8);
      nvgMoveTo(vg, 12, 9);
      nvgLineTo(vg, 12, 13);
      nvgLineTo(vg, 14, 15);
      nvgMoveTo(vg, 5, 3);
      nvgLineTo(vg, 2, 6);
      nvgMoveTo(vg, 22, 6);
      nvgLineTo(vg, 19, 3);
      nvgMoveTo(vg, 6.38f, 18.7f);
      nvgLineTo(vg, 4, 21);
      nvgMoveTo(vg, 17.64f, 18.67f);
      nvgLineTo(vg, 20, 21);
      finishStroke();
      break;
    }
    case IconId::Globe: {
      beginStroke();
      nvgCircle(vg, 12, 12, 10);
      nvgEllipse(vg, 12, 12, 4.2f, 10.0f);
      nvgMoveTo(vg, 2, 12);
      nvgLineTo(vg, 22, 12);
      finishStroke();
      break;
    }
    case IconId::Sun: {
      beginStroke();
      nvgCircle(vg, 12, 12, 4);
      for (int i = 0; i < 8; ++i) {
        float a = i * (kPi * 0.25f);
        nvgMoveTo(vg, 12 + std::cos(a) * 8.0f, 12 + std::sin(a) * 8.0f);
        nvgLineTo(vg, 12 + std::cos(a) * 10.0f, 12 + std::sin(a) * 10.0f);
      }
      finishStroke();
      break;
    }
    case IconId::Moon: {
      beginStroke();
      nvgMoveTo(vg, 12, 3);
      nvgArcTo(vg, 5, 6, 6, 15, 7);
      nvgBezierTo(vg, 7, 19, 14, 22, 21, 16);
      nvgBezierTo(vg, 13, 18, 9, 12, 12, 3);
      finishStroke();
      break;
    }
    case IconId::CloudSun: {
      beginStroke();
      nvgArc(vg, 10, 10, 3.6f, kPi * 0.85f, kPi * 1.95f, NVG_CW);
      nvgMoveTo(vg, 10, 3);
      nvgLineTo(vg, 10, 4.2f);
      nvgMoveTo(vg, 4.8f, 5.2f);
      nvgLineTo(vg, 5.8f, 6.2f);
      nvgMoveTo(vg, 14.2f, 6.2f);
      nvgLineTo(vg, 15.2f, 5.2f);
      // cloud body
      nvgMoveTo(vg, 17, 20);
      nvgLineTo(vg, 9, 20);
      nvgBezierTo(vg, 5.5f, 20, 4, 15, 7.5f, 13.5f);
      nvgBezierTo(vg, 8.5f, 10, 14.5f, 10, 16, 13.8f);
      nvgBezierTo(vg, 19.8f, 14.2f, 20.2f, 20, 17, 20);
      finishStroke();
      break;
    }
    case IconId::Cloud: {
      beginStroke();
      nvgMoveTo(vg, 17.5f, 19);
      nvgLineTo(vg, 7, 19);
      nvgBezierTo(vg, 3.5f, 19, 2.5f, 13.5f, 6.5f, 12.2f);
      nvgBezierTo(vg, 7.8f, 7.5f, 15.2f, 7.5f, 16.5f, 12.5f);
      nvgBezierTo(vg, 20.5f, 12.8f, 20.8f, 19, 17.5f, 19);
      finishStroke();
      break;
    }
    case IconId::CloudRain: {
      beginStroke();
      nvgMoveTo(vg, 17.5f, 15);
      nvgLineTo(vg, 7, 15);
      nvgBezierTo(vg, 3.5f, 15, 2.5f, 10, 6.5f, 8.8f);
      nvgBezierTo(vg, 7.8f, 4.5f, 15.2f, 4.5f, 16.5f, 9.2f);
      nvgBezierTo(vg, 20.5f, 9.5f, 20.8f, 15, 17.5f, 15);
      nvgMoveTo(vg, 8, 17.5f);
      nvgLineTo(vg, 6.8f, 21);
      nvgMoveTo(vg, 12.5f, 17.5f);
      nvgLineTo(vg, 11.3f, 21);
      nvgMoveTo(vg, 17, 17.5f);
      nvgLineTo(vg, 15.8f, 21);
      finishStroke();
      break;
    }
    case IconId::CloudLightning: {
      beginStroke();
      nvgMoveTo(vg, 6, 15);
      nvgBezierTo(vg, 3.5f, 15, 2.8f, 10, 6.5f, 8.8f);
      nvgBezierTo(vg, 7.8f, 4.5f, 15.2f, 4.5f, 16.5f, 9.2f);
      nvgBezierTo(vg, 20.2f, 9.5f, 20.5f, 15, 17.5f, 15);
      nvgMoveTo(vg, 13, 12);
      nvgLineTo(vg, 9.5f, 17);
      nvgLineTo(vg, 13.5f, 17);
      nvgLineTo(vg, 10.5f, 22);
      finishStroke();
      break;
    }
    case IconId::Snowflake: {
      beginStroke();
      for (int i = 0; i < 3; ++i) {
        float a = i * (kPi / 3.0f);
        float dx = std::cos(a) * 9.0f;
        float dy = std::sin(a) * 9.0f;
        nvgMoveTo(vg, 12 - dx, 12 - dy);
        nvgLineTo(vg, 12 + dx, 12 + dy);
      }
      nvgCircle(vg, 12, 12, 2.2f);
      finishStroke();
      break;
    }
    case IconId::CloudFog: {
      beginStroke();
      nvgMoveTo(vg, 17.5f, 13.5f);
      nvgLineTo(vg, 7, 13.5f);
      nvgBezierTo(vg, 3.5f, 13.5f, 2.5f, 8.8f, 6.5f, 7.6f);
      nvgBezierTo(vg, 7.8f, 3.8f, 15.2f, 3.8f, 16.5f, 8.0f);
      nvgBezierTo(vg, 20.5f, 8.2f, 20.8f, 13.5f, 17.5f, 13.5f);
      nvgMoveTo(vg, 5, 17);
      nvgLineTo(vg, 19, 17);
      nvgMoveTo(vg, 7, 20.5f);
      nvgLineTo(vg, 17, 20.5f);
      finishStroke();
      break;
    }
    case IconId::Wind: {
      beginStroke();
      nvgMoveTo(vg, 3, 8);
      nvgLineTo(vg, 14.5f, 8);
      nvgArc(vg, 14.5f, 6.2f, 1.8f, kPi * 0.5f, -kPi * 0.8f, NVG_CCW);
      nvgMoveTo(vg, 3, 12);
      nvgLineTo(vg, 18.5f, 12);
      nvgArc(vg, 18.5f, 10.0f, 2.0f, kPi * 0.5f, -kPi * 0.8f, NVG_CCW);
      nvgMoveTo(vg, 3, 16);
      nvgLineTo(vg, 13.5f, 16);
      nvgArc(vg, 13.5f, 18.0f, 2.0f, -kPi * 0.5f, kPi * 0.8f, NVG_CW);
      finishStroke();
      break;
    }
    case IconId::Droplets: {
      beginStroke();
      nvgMoveTo(vg, 7, 16.3f);
      nvgBezierTo(vg, 7, 19, 9.2f, 21, 12, 21);
      nvgBezierTo(vg, 14.8f, 21, 17, 19, 17, 16.3f);
      nvgBezierTo(vg, 17, 12.5f, 12, 4, 12, 4);
      nvgBezierTo(vg, 12, 4, 7, 12.5f, 7, 16.3f);
      finishStroke();
      break;
    }
    case IconId::Thermometer: {
      beginStroke();
      nvgRoundedRect(vg, 10, 3, 4, 12, 2);
      nvgCircle(vg, 12, 17.5f, 3.2f);
      finishStroke();
      break;
    }
    case IconId::MapPin: {
      beginStroke();
      nvgMoveTo(vg, 12, 22);
      nvgBezierTo(vg, 18, 16, 20, 12.5f, 20, 10);
      nvgArc(vg, 12, 10, 8, 0, -kPi, NVG_CCW);
      nvgBezierTo(vg, 4, 12.5f, 6, 16, 12, 22);
      nvgCircle(vg, 12, 10, 3);
      finishStroke();
      break;
    }
    case IconId::Navigation: {
      beginStroke();
      nvgMoveTo(vg, 3, 11);
      nvgLineTo(vg, 22, 2);
      nvgLineTo(vg, 13, 21);
      nvgLineTo(vg, 11, 13);
      nvgLineTo(vg, 3, 11);
      finishStroke();
      break;
    }
    case IconId::Search: {
      beginStroke();
      nvgCircle(vg, 11, 11, 7.5f);
      nvgMoveTo(vg, 21, 21);
      nvgLineTo(vg, 16.6f, 16.6f);
      finishStroke();
      break;
    }
    case IconId::Plus: {
      beginStroke();
      nvgMoveTo(vg, 5, 12);
      nvgLineTo(vg, 19, 12);
      nvgMoveTo(vg, 12, 5);
      nvgLineTo(vg, 12, 19);
      finishStroke();
      break;
    }
    case IconId::Trash: {
      beginStroke();
      nvgMoveTo(vg, 3, 6);
      nvgLineTo(vg, 21, 6);
      nvgMoveTo(vg, 8, 6);
      nvgLineTo(vg, 9, 3);
      nvgLineTo(vg, 15, 3);
      nvgLineTo(vg, 16, 6);
      nvgMoveTo(vg, 19, 6);
      nvgLineTo(vg, 18, 20);
      nvgLineTo(vg, 6, 20);
      nvgLineTo(vg, 5, 6);
      nvgMoveTo(vg, 10, 10.5f);
      nvgLineTo(vg, 10, 16.5f);
      nvgMoveTo(vg, 14, 10.5f);
      nvgLineTo(vg, 14, 16.5f);
      finishStroke();
      break;
    }
    case IconId::Refresh: {
      beginStroke();
      nvgArc(vg, 12, 12, 8.5f, -kPi * 0.25f, kPi * 1.4f, NVG_CW);
      nvgMoveTo(vg, 18.5f, 4.5f);
      nvgLineTo(vg, 19.5f, 9.0f);
      nvgLineTo(vg, 15.0f, 8.5f);
      finishStroke();
      break;
    }
    case IconId::CloseX: {
      beginStroke();
      nvgMoveTo(vg, 18, 6);
      nvgLineTo(vg, 6, 18);
      nvgMoveTo(vg, 6, 6);
      nvgLineTo(vg, 18, 18);
      finishStroke();
      break;
    }
    case IconId::Check: {
      beginStroke();
      nvgMoveTo(vg, 4.5f, 12.5f);
      nvgLineTo(vg, 9.5f, 17.5f);
      nvgLineTo(vg, 19.5f, 6.5f);
      finishStroke();
      break;
    }
    case IconId::VolumeOn: {
      beginStroke();
      nvgMoveTo(vg, 11, 5);
      nvgLineTo(vg, 6, 9);
      nvgLineTo(vg, 2, 9);
      nvgLineTo(vg, 2, 15);
      nvgLineTo(vg, 6, 15);
      nvgLineTo(vg, 11, 19);
      nvgClosePath(vg);
      nvgArc(vg, 12.5f, 12, 3.8f, -kPi * 0.32f, kPi * 0.32f, NVG_CW);
      nvgMoveTo(vg, 17.2f, 6.8f);
      nvgArc(vg, 12.5f, 12, 7.2f, -kPi * 0.36f, kPi * 0.36f, NVG_CW);
      finishStroke();
      break;
    }
    case IconId::VolumeOff: {
      beginStroke();
      nvgMoveTo(vg, 11, 5);
      nvgLineTo(vg, 6, 9);
      nvgLineTo(vg, 2, 9);
      nvgLineTo(vg, 2, 15);
      nvgLineTo(vg, 6, 15);
      nvgLineTo(vg, 11, 19);
      nvgClosePath(vg);
      nvgMoveTo(vg, 22, 9);
      nvgLineTo(vg, 16, 15);
      nvgMoveTo(vg, 16, 9);
      nvgLineTo(vg, 22, 15);
      finishStroke();
      break;
    }
    case IconId::Sliders: {
      beginStroke();
      nvgMoveTo(vg, 21, 4); nvgLineTo(vg, 14, 4);
      nvgMoveTo(vg, 10, 4); nvgLineTo(vg, 3, 4);
      nvgMoveTo(vg, 14, 2); nvgLineTo(vg, 14, 6);
      nvgMoveTo(vg, 21, 12); nvgLineTo(vg, 12, 12);
      nvgMoveTo(vg, 8, 12); nvgLineTo(vg, 3, 12);
      nvgMoveTo(vg, 8, 10); nvgLineTo(vg, 8, 14);
      nvgMoveTo(vg, 21, 20); nvgLineTo(vg, 16, 20);
      nvgMoveTo(vg, 12, 20); nvgLineTo(vg, 3, 20);
      nvgMoveTo(vg, 16, 18); nvgLineTo(vg, 16, 22);
      finishStroke();
      break;
    }
    case IconId::Leaf: {
      beginStroke();
      nvgMoveTo(vg, 11, 20);
      nvgArc(vg, 13, 11, 8.5f, kPi * 0.8f, -kPi * 0.1f, NVG_CW);
      nvgBezierTo(vg, 21, 16, 16, 21, 11, 20);
      nvgMoveTo(vg, 4, 21);
      nvgBezierTo(vg, 7, 17, 11, 13, 16, 9);
      finishStroke();
      break;
    }
    case IconId::Sparkles: {
      beginStroke();
      nvgMoveTo(vg, 12, 3);
      nvgLineTo(vg, 14, 9.5f);
      nvgLineTo(vg, 20.5f, 11.5f);
      nvgLineTo(vg, 14, 13.5f);
      nvgLineTo(vg, 12, 20);
      nvgLineTo(vg, 10, 13.5f);
      nvgLineTo(vg, 3.5f, 11.5f);
      nvgLineTo(vg, 10, 9.5f);
      nvgClosePath(vg);
      finishStroke();
      break;
    }
    case IconId::Layers: {
      beginStroke();
      nvgMoveTo(vg, 12, 3);
      nvgLineTo(vg, 21, 7.5f);
      nvgLineTo(vg, 12, 12);
      nvgLineTo(vg, 3, 7.5f);
      nvgClosePath(vg);
      nvgMoveTo(vg, 3, 12.2f);
      nvgLineTo(vg, 12, 16.5f);
      nvgLineTo(vg, 21, 12.2f);
      nvgMoveTo(vg, 3, 16.8f);
      nvgLineTo(vg, 12, 21.0f);
      nvgLineTo(vg, 21, 16.8f);
      finishStroke();
      break;
    }
    case IconId::Palette: {
      beginStroke();
      nvgCircle(vg, 12, 12, 9.5f);
      finishStroke();
      nvgBeginPath(vg);
      nvgCircle(vg, 8.5f, 10, 1.3f);
      nvgCircle(vg, 12, 7.5f, 1.3f);
      nvgCircle(vg, 15.8f, 10, 1.3f);
      nvgCircle(vg, 14.5f, 14.8f, 1.8f);
      nvgFill(vg);
      break;
    }
    case IconId::BatteryFull:
    case IconId::BatteryMedium:
    case IconId::BatteryLow:
    case IconId::BatteryCharging: {
      beginStroke();
      nvgRoundedRect(vg, 2, 7, 16, 10, 2);
      nvgMoveTo(vg, 21, 10.5f);
      nvgLineTo(vg, 21, 13.5f);
      finishStroke();
      if (id == IconId::BatteryFull) {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 4.5f, 9.2f, 11, 5.6f, 0.8f);
        nvgFill(vg);
      } else if (id == IconId::BatteryMedium) {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 4.5f, 9.2f, 6.5f, 5.6f, 0.8f);
        nvgFill(vg);
      } else if (id == IconId::BatteryLow) {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 4.5f, 9.2f, 2.8f, 5.6f, 0.6f);
        nvgFill(vg);
      } else {
        beginStroke();
        nvgMoveTo(vg, 11, 9);
        nvgLineTo(vg, 8.5f, 12.2f);
        nvgLineTo(vg, 11.5f, 12.2f);
        nvgLineTo(vg, 9.5f, 15.2f);
        finishStroke();
      }
      break;
    }
    case IconId::ChevronLeft: {
      beginStroke();
      nvgMoveTo(vg, 15, 6);
      nvgLineTo(vg, 9, 12);
      nvgLineTo(vg, 15, 18);
      finishStroke();
      break;
    }
    case IconId::ChevronRight: {
      beginStroke();
      nvgMoveTo(vg, 9, 6);
      nvgLineTo(vg, 15, 12);
      nvgLineTo(vg, 9, 18);
      finishStroke();
      break;
    }
    case IconId::ChevronUp: {
      beginStroke();
      nvgMoveTo(vg, 6, 15);
      nvgLineTo(vg, 12, 9);
      nvgLineTo(vg, 18, 15);
      finishStroke();
      break;
    }
    case IconId::ChevronDown: {
      beginStroke();
      nvgMoveTo(vg, 6, 9);
      nvgLineTo(vg, 12, 15);
      nvgLineTo(vg, 18, 9);
      finishStroke();
      break;
    }
    case IconId::Play: {
      nvgBeginPath(vg);
      nvgMoveTo(vg, 6, 4);
      nvgLineTo(vg, 19, 12);
      nvgLineTo(vg, 6, 20);
      nvgClosePath(vg);
      nvgStroke(vg);
      break;
    }
    case IconId::Pause: {
      beginStroke();
      nvgRoundedRect(vg, 6, 4, 4, 16, 1);
      nvgRoundedRect(vg, 14, 4, 4, 16, 1);
      finishStroke();
      break;
    }
    case IconId::Flag: {
      beginStroke();
      nvgMoveTo(vg, 5, 21);
      nvgLineTo(vg, 5, 4);
      nvgLineTo(vg, 19, 6);
      nvgLineTo(vg, 17, 13);
      nvgLineTo(vg, 5, 13);
      finishStroke();
      break;
    }
    case IconId::RotateCcw: {
      beginStroke();
      nvgArc(vg, 12, 12, 8.2f, -kPi * 0.72f, kPi * 1.15f, NVG_CW);
      nvgMoveTo(vg, 3.5f, 4.5f);
      nvgLineTo(vg, 3.5f, 9.5f);
      nvgLineTo(vg, 8.5f, 9.5f);
      finishStroke();
      break;
    }
    case IconId::BellRing: {
      beginStroke();
      nvgMoveTo(vg, 10, 20);
      nvgBezierTo(vg, 10.5f, 21.6f, 13.5f, 21.6f, 14, 20);
      nvgMoveTo(vg, 6, 10);
      nvgArc(vg, 12, 10, 6, kPi, 0, NVG_CW);
      nvgLineTo(vg, 19.5f, 17);
      nvgLineTo(vg, 4.5f, 17);
      nvgClosePath(vg);
      finishStroke();
      break;
    }
    case IconId::BellOff: {
      beginStroke();
      nvgMoveTo(vg, 10, 20);
      nvgBezierTo(vg, 10.5f, 21.6f, 13.5f, 21.6f, 14, 20);
      nvgMoveTo(vg, 4.5f, 17);
      nvgLineTo(vg, 17, 17);
      nvgMoveTo(vg, 6.2f, 10);
      nvgLineTo(vg, 4.5f, 17);
      nvgMoveTo(vg, 9, 4.8f);
      nvgArc(vg, 12, 10, 6, -kPi * 0.65f, 0, NVG_CW);
      nvgLineTo(vg, 19, 15.5f);
      nvgMoveTo(vg, 3, 3);
      nvgLineTo(vg, 21, 21);
      finishStroke();
      break;
    }
    case IconId::Power: {
      beginStroke();
      nvgMoveTo(vg, 12, 2.5f);
      nvgLineTo(vg, 12, 12);
      nvgArc(vg, 12, 13, 8, -kPi * 0.28f, kPi * 1.28f, NVG_CW);
      finishStroke();
      break;
    }
    case IconId::Gamepad: {
      beginStroke();
      nvgRoundedRect(vg, 2.5f, 6.5f, 19, 11, 5);
      nvgMoveTo(vg, 6.5f, 12); nvgLineTo(vg, 10.5f, 12);
      nvgMoveTo(vg, 8.5f, 10); nvgLineTo(vg, 8.5f, 14);
      finishStroke();
      nvgBeginPath(vg);
      nvgCircle(vg, 15.2f, 11, 1.0f);
      nvgCircle(vg, 17.5f, 13, 1.0f);
      nvgFill(vg);
      break;
    }
    case IconId::HelpCircle: {
      beginStroke();
      nvgCircle(vg, 12, 12, 10);
      nvgMoveTo(vg, 9.2f, 9.2f);
      nvgArc(vg, 12, 9.2f, 2.8f, kPi, kPi * 0.25f, NVG_CW);
      nvgLineTo(vg, 12, 14.5f);
      finishStroke();
      nvgBeginPath(vg);
      nvgCircle(vg, 12, 17.6f, 0.9f);
      nvgFill(vg);
      break;
    }
    case IconId::Info: {
      beginStroke();
      nvgCircle(vg, 12, 12, 10);
      nvgMoveTo(vg, 12, 16);
      nvgLineTo(vg, 12, 11);
      finishStroke();
      nvgBeginPath(vg);
      nvgCircle(vg, 12, 7.8f, 0.9f);
      nvgFill(vg);
      break;
    }
    case IconId::TvCrt: {
      beginStroke();
      nvgRoundedRect(vg, 2.5f, 5, 19, 14, 2.5f);
      nvgMoveTo(vg, 6, 10); nvgLineTo(vg, 18, 10);
      nvgMoveTo(vg, 6, 14); nvgLineTo(vg, 18, 14);
      finishStroke();
      break;
    }
  }

  nvgRestore(vg);
}

} // namespace neon85
