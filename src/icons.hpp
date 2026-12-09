#pragma once

#include "nanovg.h"
#include "types.hpp"

namespace neon85 {

enum class IconId {
  Clock = 0,
  Calendar,
  Timer,
  Hourglass,
  AlarmClock,
  Globe,
  Sun,
  Moon,
  CloudSun,
  Cloud,
  CloudRain,
  CloudLightning,
  Snowflake,
  CloudFog,
  Wind,
  Droplets,
  Thermometer,
  MapPin,
  Navigation,
  Search,
  Plus,
  Trash,
  Refresh,
  CloseX,
  Check,
  VolumeOn,
  VolumeOff,
  Sliders,
  Leaf,
  Sparkles,
  Layers,
  Palette,
  BatteryFull,
  BatteryMedium,
  BatteryLow,
  BatteryCharging,
  ChevronLeft,
  ChevronRight,
  ChevronUp,
  ChevronDown,
  Play,
  Pause,
  Flag,
  RotateCcw,
  BellRing,
  BellOff,
  Power,
  Gamepad,
  HelpCircle,
  Info,
  TvCrt
};

void drawIcon(NVGcontext* vg, IconId id, float cx, float cy, float size, ColorRGBA color,
              float strokeScale = 1.0f);

} // namespace neon85
