#include "ui_common.hpp"
#include "icons.hpp"
#include "storage.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace neon85 {

namespace {

enum class NavSec { Hud = 0, Clock, Backdrop, Palette, Toggles, Guide };

struct DrawerNavItem {
  NavSec sec;
  int cols;
  float y = 0.0f;
  float h = 0.0f;
  std::function<void()> onActivate;
};

struct RowItem {
  const char* keys;
  const char* desc;
};

const RowItem kGlobalRows[5] = {
    {"L1 / R1", "Chuyển qua lại 6 chế độ (Đồng hồ, Lịch, Bấm giờ, Đếm lùi, Báo thức, Quốc tế)"},
    {"L2 / R2", "Đổi nhanh Phông nền (L2) và Tông màu neon (R2)"},
    {"START", "Mở / Đóng Menu Cài đặt chính"},
    {"SELECT", "Thoát ứng dụng (hiển thị hộp thoại xác nhận)"},
    {"Analog Trái", "Hoạt động như D-Pad để điều hướng & chỉnh số"},
};

struct GuideSection {
  const char* title;
  int count;
  RowItem items[4];
};

const GuideSection kModeSections[7] = {
    {"Màn hình Đồng hồ", 6 - 2, {
        {"← / →", "Đổi giữa 10 kiểu đồng hồ (tự động hiện thanh chọn rồi ẩn gọn)"},
        {"↑ / ↓", "↑ mở Thời tiết toàn màn hình · ↓ mở nhanh Hướng dẫn & About"},
        {"X / B", "X chuyển nhanh 12H / 24H · B chuyển 3 chế độ thanh điều khiển"},
        {"A / Y", "A bật/tắt Nhạc nền & Âm thanh · Y bật/tắt Tiết kiệm pin (Eco)"},
    }},
    {"Lịch Vạn Niên (Âm · Dương)", 4, {
        {"↑ ↓ ← →", "Di chuyển chọn ngày trên lịch tháng (tự động đổi tháng)"},
        {"X", "Chuyển nhanh sang tháng tiếp theo"},
        {"A hoặc Y", "Quay về ngày Hôm nay"},
        {"B", "Quay lại màn hình Đồng hồ"},
    }},
    {"Bấm giờ (Stopwatch)", 4, {
        {"A", "Bắt đầu / Tạm dừng bấm giờ"},
        {"X", "Ghi vòng (Lap)"},
        {"Y", "Đặt lại về 00:00.00"},
        {"↑ / ↓ · B", "↑/↓ cuộn danh sách vòng · B quay lại màn hình Đồng hồ"},
    }},
    {"Đếm lùi (Timer)", 4, {
        {"↑ / ↓", "Tăng / Giảm 1 phút (khi đang dừng)"},
        {"← / →", "Tăng / Giảm 10 giây (khi đang dừng)"},
        {"A", "Bắt đầu / Tạm dừng / Tắt chuông khi hết giờ"},
        {"X / Y / B", "X chọn chuông · Y đặt lại · B quay lại Đồng hồ"},
    }},
    {"Báo thức (Alarms)", 4, {
        {"↑ / ↓", "Di chuyển giữa các thẻ báo thức"},
        {"← / →", "Chọn nút trên thẻ: Bật-Tắt ↔ Nghe thử ↔ Xóa"},
        {"A", "Thực hiện nút đang chọn trên thẻ báo thức"},
        {"X / B", "X tạo báo thức mới · B quay lại Đồng hồ (hoặc đóng bảng tạo)"},
    }},
    {"Giờ quốc tế & Bản đồ", 4, {
        {"↑ ↓ ← →", "Chọn thẻ thành phố (danh sách) hoặc nhảy theo hướng trên Bản đồ"},
        {"X", "Mở Bản đồ thế giới (hoặc mở Tìm kiếm khi đang ở Bản đồ)"},
        {"A", "Thêm thành phố đang chọn trên bản đồ / tìm kiếm"},
        {"Y / B", "Y xóa thành phố · B quay lại danh sách / Đồng hồ"},
    }},
    {"Menu Cài đặt & Thời tiết", 4, {
        {"D-Pad (↑↓←→)", "Di chuyển ô chọn qua mọi tùy chọn trong menu / danh sách vị trí"},
        {"A", "Chọn / Bật-Tắt mục đang được tô sáng"},
        {"X / Y (Thời tiết)", "X mở danh sách chọn vị trí · Y làm mới dự báo 5 ngày"},
        {"B hoặc START", "Đóng menu / màn hình hiện tại"},
    }},
};

std::vector<DrawerNavItem> buildSettingsNavItems(AppRuntime& app) {
  std::vector<DrawerNavItem> items;
  auto tickAndSave = [&app]() {
    if (app.settings.buttonSound) app.audio.playUiTick();
    persistSettings(app);
  };

  // 0. HUD visibility (3 cols)
  const HudVisibilityMode hms[3] = {HudVisibilityMode::Always, HudVisibilityMode::Auto, HudVisibilityMode::Hidden};
  for (auto hm : hms) {
    items.push_back({NavSec::Hud, 3, 0, 0, [&app, hm, tickAndSave]() {
      app.settings.hudMode = hm;
      if (hm != HudVisibilityMode::Hidden) app.lastNonHiddenHudMode = hm;
      pokeAutoControls(app);
      tickAndSave();
    }});
  }

  // 1. Clock Styles (2 cols)
  for (const auto& cs : getClockStyleOptions()) {
    ClockStyle id = cs.id;
    items.push_back({NavSec::Clock, 2, 0, 0, [&app, id, tickAndSave]() {
      app.settings.clockStyle = id;
      tickAndSave();
    }});
  }

  // 2. Backdrops (2 cols) + Auto Backdrop (1 col)
  for (const auto& bg : getBackdropStyleOptions()) {
    BackdropStyle id = bg.id;
    items.push_back({NavSec::Backdrop, 2, 0, 0, [&app, id, tickAndSave]() {
      app.settings.autoBackdrop = false;
      app.settings.backdropStyle = id;
      app.backdropTransitionSec = 0.95f;
      app.audio.syncAmbientMusic(app.settings.buttonSound, app.settings.backdropStyle);
      tickAndSave();
    }});
  }
  items.push_back({NavSec::Backdrop, 1, 0, 0, [&app, tickAndSave]() {
    app.settings.autoBackdrop = !app.settings.autoBackdrop;
    app.lastAutoBackdropMs = app.steadyMs;
    tickAndSave();
  }});

  // 3. Palettes (2 cols) + Auto Palette (1 col)
  for (const auto& pal : getPaletteThemes()) {
    NeonPalette id = pal.id;
    items.push_back({NavSec::Palette, 2, 0, 0, [&app, id, tickAndSave]() {
      app.settings.autoPalette = false;
      app.settings.palette = id;
      app.paletteTransitionSec = 0.35f;
      tickAndSave();
    }});
  }
  items.push_back({NavSec::Palette, 1, 0, 0, [&app, tickAndSave]() {
    app.settings.autoPalette = !app.settings.autoPalette;
    app.lastAutoPaletteMs = app.steadyMs;
    tickAndSave();
  }});

  // 4. Toggles (6 toggles — NO x55Frame on native X55!)
  items.push_back({NavSec::Toggles, 1, 0, 0, [&app, tickAndSave]() {
    app.settings.is24Hour = !app.settings.is24Hour;
    tickAndSave();
  }});
  items.push_back({NavSec::Toggles, 1, 0, 0, [&app, tickAndSave]() {
    app.settings.showSeconds = !app.settings.showSeconds;
    tickAndSave();
  }});
  items.push_back({NavSec::Toggles, 1, 0, 0, [&app, tickAndSave]() {
    app.settings.ecoMode = !app.settings.ecoMode;
    tickAndSave();
  }});
  items.push_back({NavSec::Toggles, 1, 0, 0, [&app, tickAndSave]() {
    app.settings.scanlines = !app.settings.scanlines;
    tickAndSave();
  }});
  items.push_back({NavSec::Toggles, 1, 0, 0, [&app]() {
    app.settings.buttonSound = !app.settings.buttonSound;
    app.audio.syncAmbientMusic(app.settings.buttonSound, app.settings.backdropStyle);
    if (app.settings.buttonSound) app.audio.playUiTick();
    persistSettings(app);
  }});
  items.push_back({NavSec::Toggles, 1, 0, 0, [&app, tickAndSave]() {
    app.settings.xboxLayout = !app.settings.xboxLayout;
    tickAndSave();
  }});

  // 5. Guide & About
  items.push_back({NavSec::Guide, 1, 0, 0, [&app]() {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.settingsOpen = false;
    app.guideTab = 0;
    app.guideScrollY = 0.0f;
    app.guideOpen = true;
  }});
  items.push_back({NavSec::Guide, 1, 0, 0, [&app]() {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.settingsAboutOpen = true;
  }});

  return items;
}

float drawToggleRow(NVGcontext* vg, GlEffects& gfx, AppRuntime& app,
                    float x, float y, float w, IconId icon, ColorRGBA iconCol,
                    const char* label, const char* desc, bool checked,
                    bool focused, const PaletteTheme& theme, std::function<void()> onClick) {
  const auto& f = gfx.fonts();
  const float h = 62.0f;
  gfx.drawFrostedPanel(vg, x, y, w, h, 12.0f,
                       {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.32f},
                       {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.20f},
                       1.0f, 0.06f);
  if (focused) gfx.drawFocusOutline(vg, x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f, 13.0f, 0.90f);

  drawIcon(vg, icon, x + 22.0f, y + 22.0f, 16.0f, iconCol);

  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 13.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  drawTruncatedText(vg, x + 40.0f, y + 11.0f, w - 108.0f, label);

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 11.0f);
  nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.75f));
  drawTruncatedText(vg, x + 40.0f, y + 32.0f, w - 108.0f, desc);

  // Switch pill
  float swW = 44.0f, swH = 24.0f;
  float swX = x + w - 14.0f - swW;
  float swY = y + (h - swH) * 0.5f;
  nvgBeginPath(vg);
  nvgRoundedRect(vg, swX, swY, swW, swH, swH * 0.5f);
  nvgFillColor(vg, checked ? theme.primary.toNvg(0.80f)
                           : nvgRGBAf(11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.48f));
  nvgFill(vg);
  if (!checked) {
    nvgStrokeWidth(vg, 1.0f);
    nvgStrokeColor(vg, nvgRGBAf(165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.28f));
    nvgStroke(vg);
  }
  nvgBeginPath(vg);
  nvgCircle(vg, checked ? (swX + swW - 12.0f) : (swX + 12.0f), y + h * 0.5f, 9.0f);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgFill(vg);

  pushClick(app, x, y, w, h, std::move(onClick));
  return h;
}

} // namespace

// =============================================================================
// 1. SETTINGS DRAWER + ABOUT SUB-MODAL
// =============================================================================

void renderSettingsDrawer(NVGcontext* vg, GlEffects& gfx, AppRuntime& app) {
  if (app.settingsSlide <= 0.005f) return;
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();

  // Backdrop dim
  nvgBeginPath(vg);
  nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
  nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.38f * app.settingsSlide));
  nvgFill(vg);
  if (app.settingsOpen) {
    pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), [&app]() {
      if (app.settingsAboutOpen) app.settingsAboutOpen = false;
      else app.settingsOpen = false;
    });
  }

  const float panelW = 448.0f;
  const float panelX = float(SCREEN_W) - panelW * app.settingsSlide;
  gfx.drawFrostedPanel(vg, panelX, 0.0f, panelW, float(SCREEN_H), 0.0f,
                       {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.62f},
                       theme.primary.withAlpha(0.35f), 1.0f, 0.08f);
  if (app.settingsOpen) {
    pushClick(app, panelX, 0.0f, panelW, float(SCREEN_H), [&app]() {
      app.settingsDpadActive = false;
    });
  }

  // Fixed Drawer Header
  const float padX = 20.0f;
  const float innerW = panelW - padX * 2.0f;
  const float contentTop = 76.0f;

  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 18.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, panelX + padX, 18.0f, "Menu chính & Tùy chỉnh", nullptr);

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 11.0f);
  nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
  nvgText(vg, panelX + padX, 44.0f, "D-Pad chọn · A xác nhận · B/START đóng", nullptr);

  drawIcon(vg, IconId::CloseX, panelX + panelW - 30.0f, 32.0f, 18.0f, {0.78f, 0.82f, 0.99f, 0.85f});
  if (app.settingsOpen) {
    pushClick(app, panelX + panelW - 48.0f, 14.0f, 36.0f, 36.0f, [&app]() {
      app.settingsOpen = false;
    });
  }

  nvgBeginPath(vg);
  nvgMoveTo(vg, panelX + padX, 66.0f);
  nvgLineTo(vg, panelX + panelW - padX, 66.0f);
  nvgStrokeWidth(vg, 1.0f);
  nvgStrokeColor(vg, nvgRGBAf(165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.20f));
  nvgStroke(vg);

  // Scrollable content area
  auto navItems = buildSettingsNavItems(app);
  int navIdx = 0;

  nvgSave(vg);
  nvgIntersectScissor(vg, panelX, contentTop, panelW, float(SCREEN_H) - contentTop);

  float y = contentTop + 8.0f - app.settingsScrollY;
  float startContentY = y;

  auto registerNavGeom = [&](float itemY, float itemH) -> bool {
    bool isFoc = app.settingsDpadActive && (app.settingsFocusIdx == navIdx);
    if (navIdx < int(navItems.size())) {
      navItems[navIdx].y = itemY + app.settingsScrollY - contentTop;
      navItems[navIdx].h = itemH;
    }
    navIdx++;
    return isFoc;
  };

  auto drawSecHeader = [&](IconId icon, const char* title) {
    drawIcon(vg, icon, panelX + padX + 8.0f, y + 9.0f, 14.5f, theme.primary);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 12.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.82f, 0.86f, 1.0f, 0.86f));
    nvgText(vg, panelX + padX + 24.0f, y + 9.0f, title, nullptr);
    y += 26.0f;
  };

  // --- Section 0: HUD Mode (3 columns) ---
  drawSecHeader(app.settings.hudMode == HudVisibilityMode::Hidden ? IconId::Layers : IconId::Layers,
                "Hiển thị thanh điều khiển");
  {
    struct HmOpt { HudVisibilityMode id; const char* lbl; const char* desc; };
    static const HmOpt kHms[3] = {
        {HudVisibilityMode::Always, "Luôn hiện", "Giữ toàn bộ"},
        {HudVisibilityMode::Auto, "Tự động ẩn", "Ẩn thanh phụ"},
        {HudVisibilityMode::Hidden, "Luôn ẩn", "Trưng bày"},
    };
    float cw = (innerW - 12.0f) / 3.0f, ch = 54.0f;
    for (int i = 0; i < 3; ++i) {
      float cx = panelX + padX + float(i) * (cw + 6.0f);
      bool act = (app.settings.hudMode == kHms[i].id);
      bool foc = registerNavGeom(y, ch);
      auto cb = navItems[navIdx - 1].onActivate;
      drawGlassButton(vg, gfx, cx, y, cw, ch, 11.0f, theme, false, false, act, false, app.settings.ecoMode);
      if (foc) gfx.drawFocusOutline(vg, cx - 1.5f, y - 1.5f, cw + 3.0f, ch + 3.0f, 12.0f, 0.90f);

      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 12.0f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, cx + cw * 0.5f, y + 10.0f, kHms[i].lbl, nullptr);

      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 10.0f);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
      nvgText(vg, cx + cw * 0.5f, y + 30.0f, kHms[i].desc, nullptr);

      if (app.settingsOpen && y + ch > contentTop && y < float(SCREEN_H)) {
        pushClick(app, cx, y, cw, ch, cb);
      }
    }
    y += ch + 20.0f;
  }

  // --- Section 1: Clock Styles (2 columns) ---
  {
    const auto& csOpts = getClockStyleOptions();
    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), "Kiểu hiển thị đồng hồ (%d kiểu)", int(csOpts.size()));
    drawSecHeader(IconId::Clock, hdr);
    float cw = (innerW - 6.0f) * 0.5f, ch = 40.0f;
    for (size_t i = 0; i < csOpts.size(); ++i) {
      int col = int(i) % 2;
      float cx = panelX + padX + float(col) * (cw + 6.0f);
      bool act = (app.settings.clockStyle == csOpts[i].id);
      bool foc = registerNavGeom(y, ch);
      auto cb = navItems[navIdx - 1].onActivate;
      drawGlassButton(vg, gfx, cx, y, cw, ch, 11.0f, theme, false, false, act, false, app.settings.ecoMode);
      if (foc) gfx.drawFocusOutline(vg, cx - 1.5f, y - 1.5f, cw + 3.0f, ch + 3.0f, 12.0f, 0.90f);

      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 12.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, act ? nvgRGB(255, 255, 255) : nvgRGBAf(0.88f, 0.91f, 1.0f, 0.94f));
      drawTruncatedText(vg, cx + 12.0f, y + ch * 0.5f, cw - 20.0f, csOpts[i].label.c_str());

      if (app.settingsOpen && y + ch > contentTop && y < float(SCREEN_H)) {
        pushClick(app, cx, y, cw, ch, cb);
      }
      if (col == 1 || i + 1 == csOpts.size()) y += ch + 6.0f;
    }
    y += 14.0f;
  }

  // --- Section 2: Backdrops (2 cols) + Auto 30s ---
  {
    const auto& bgOpts = getBackdropStyleOptions();
    drawSecHeader(IconId::Layers, "Phông nền & Đồ họa động");
    float cw = (innerW - 6.0f) * 0.5f, ch = 50.0f;
    for (size_t i = 0; i < bgOpts.size(); ++i) {
      int col = int(i) % 2;
      float cx = panelX + padX + float(col) * (cw + 6.0f);
      bool act = (!app.settings.autoBackdrop && app.settings.backdropStyle == bgOpts[i].id);
      bool foc = registerNavGeom(y, ch);
      auto cb = navItems[navIdx - 1].onActivate;
      drawGlassButton(vg, gfx, cx, y, cw, ch, 11.0f, theme, false, false, act, false, app.settings.ecoMode);
      if (foc) gfx.drawFocusOutline(vg, cx - 1.5f, y - 1.5f, cw + 3.0f, ch + 3.0f, 12.0f, 0.90f);

      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 12.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      drawTruncatedText(vg, cx + 12.0f, y + 8.0f, cw - 20.0f, bgOpts[i].label.c_str());

      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 10.0f);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
      drawTruncatedText(vg, cx + 12.0f, y + 27.0f, cw - 20.0f, bgOpts[i].desc.c_str());

      if (app.settingsOpen && y + ch > contentTop && y < float(SCREEN_H)) {
        pushClick(app, cx, y, cw, ch, cb);
      }
      if (col == 1 || i + 1 == bgOpts.size()) y += ch + 6.0f;
    }

    // Auto backdrop full row
    float ah = 42.0f;
    bool focAuto = registerNavGeom(y, ah);
    auto cbAuto = navItems[navIdx - 1].onActivate;
    drawGlassButton(vg, gfx, panelX + padX, y, innerW, ah, 11.0f, theme,
                    false, false, app.settings.autoBackdrop, false, app.settings.ecoMode);
    if (focAuto) gfx.drawFocusOutline(vg, panelX + padX - 1.5f, y - 1.5f, innerW + 3.0f, ah + 3.0f, 12.0f, 0.90f);
    drawIcon(vg, IconId::Refresh, panelX + padX + 20.0f, y + ah * 0.5f, 14.0f, theme.primary);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 12.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, panelX + padX + 34.0f, y + ah * 0.5f, "Tự động chuyển phông nền (30s)", nullptr);
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 10.5f);
    nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
    nvgText(vg, panelX + padX + innerW - 14.0f, y + ah * 0.5f, "Chuyển mượt", nullptr);
    if (app.settingsOpen && y + ah > contentTop && y < float(SCREEN_H)) {
      pushClick(app, panelX + padX, y, innerW, ah, cbAuto);
    }
    y += ah + 20.0f;
  }

  // --- Section 3: Palettes (2 cols) + Auto 10s ---
  {
    const auto& palOpts = getPaletteThemes();
    char hdr[64];
    std::snprintf(hdr, sizeof(hdr), "Phong cách màu sắc (%d tông màu)", int(palOpts.size()));
    drawSecHeader(IconId::Palette, hdr);
    float cw = (innerW - 8.0f) * 0.5f, ch = 42.0f;
    for (size_t i = 0; i < palOpts.size(); ++i) {
      int col = int(i) % 2;
      float cx = panelX + padX + float(col) * (cw + 8.0f);
      bool act = (!app.settings.autoPalette && app.settings.palette == palOpts[i].id);
      bool foc = registerNavGeom(y, ch);
      auto cb = navItems[navIdx - 1].onActivate;
      drawGlassButton(vg, gfx, cx, y, cw, ch, 11.0f, theme, false, false, act, false, app.settings.ecoMode);
      if (foc) gfx.drawFocusOutline(vg, cx - 1.5f, y - 1.5f, cw + 3.0f, ch + 3.0f, 12.0f, 0.90f);

      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 12.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, act ? nvgRGB(255, 255, 255) : nvgRGBAf(0.88f, 0.91f, 1.0f, 0.94f));
      drawTruncatedText(vg, cx + 12.0f, y + ch * 0.5f, cw - 48.0f, palOpts[i].name.c_str());

      nvgBeginPath(vg);
      nvgCircle(vg, cx + cw - 26.0f, y + ch * 0.5f, 5.0f);
      nvgFillColor(vg, palOpts[i].primary.toNvg(1.0f));
      nvgFill(vg);

      nvgBeginPath(vg);
      nvgCircle(vg, cx + cw - 14.0f, y + ch * 0.5f, 5.0f);
      nvgFillColor(vg, palOpts[i].accent.toNvg(1.0f));
      nvgFill(vg);

      if (app.settingsOpen && y + ch > contentTop && y < float(SCREEN_H)) {
        pushClick(app, cx, y, cw, ch, cb);
      }
      if (col == 1 || i + 1 == palOpts.size()) y += ch + 8.0f;
    }

    float ah = 42.0f;
    bool focAuto = registerNavGeom(y, ah);
    auto cbAuto = navItems[navIdx - 1].onActivate;
    drawGlassButton(vg, gfx, panelX + padX, y, innerW, ah, 11.0f, theme,
                    false, false, app.settings.autoPalette, false, app.settings.ecoMode);
    if (focAuto) gfx.drawFocusOutline(vg, panelX + padX - 1.5f, y - 1.5f, innerW + 3.0f, ah + 3.0f, 12.0f, 0.90f);
    drawIcon(vg, IconId::Refresh, panelX + padX + 20.0f, y + ah * 0.5f, 14.0f, theme.primary);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 12.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, panelX + padX + 34.0f, y + ah * 0.5f, "Tự động chuyển màu sắc (10s)", nullptr);

    ColorRGBA dots[3] = {hexColor("#f472b6"), hexColor("#38bdf8"), hexColor("#34d399")};
    for (int d = 0; d < 3; ++d) {
      nvgBeginPath(vg);
      nvgCircle(vg, panelX + padX + innerW - 36.0f + float(d) * 11.0f, y + ah * 0.5f, 4.0f);
      nvgFillColor(vg, dots[d].toNvg(1.0f));
      nvgFill(vg);
    }
    if (app.settingsOpen && y + ah > contentTop && y < float(SCREEN_H)) {
      pushClick(app, panelX + padX, y, innerW, ah, cbAuto);
    }
    y += ah + 20.0f;
  }

  // --- Section 4: Toggles (6 items — NO x55Frame) ---
  {
    struct TogSpec {
      IconId icon; ColorRGBA col; const char* lbl; const char* desc; bool val;
    };
    const TogSpec kTogs[6] = {
        {IconId::Clock, theme.accent, "Định dạng 24 giờ", "Tắt để hiển thị AM / PM (12 giờ)", app.settings.is24Hour},
        {IconId::Sparkles, theme.primary, "Hiển thị giây", "Kim giây quét mượt hoặc số giây", app.settings.showSeconds},
        {IconId::BatteryCharging, hexColor("#6ee7b7"), "Tiết kiệm pin tối ưu (Eco)", "Giảm độ sáng neon và tạm dừng hiệu ứng nền", app.settings.ecoMode},
        {IconId::TvCrt, hexColor("#a5b4fc"), "Vân quét CRT hoài cổ", "Lớp phủ màn hình retro thập niên 80", app.settings.scanlines},
        {IconId::VolumeOn, theme.accent, "Âm thanh phím & Nhạc nền", "Tiếng phím bấm và nhạc nền theo từng phông nền", app.settings.buttonSound},
        {IconId::Gamepad, theme.primary, "Đảo nút tay cầm kiểu Xbox", "Mặc định chuẩn X55 (A phải, B dưới). Bật nếu dùng tay cầm Xbox", app.settings.xboxLayout},
    };
    for (int i = 0; i < 6; ++i) {
      bool foc = registerNavGeom(y, 62.0f);
      auto cb = navItems[navIdx - 1].onActivate;
      float th = drawToggleRow(vg, gfx, app, panelX + padX, y, innerW, kTogs[i].icon, kTogs[i].col,
                               kTogs[i].lbl, kTogs[i].desc, kTogs[i].val, foc, theme, cb);
      y += th + 8.0f;
    }
    y += 6.0f;
  }

  // --- Section 5: Guide & About ---
  nvgBeginPath(vg);
  nvgMoveTo(vg, panelX + padX, y);
  nvgLineTo(vg, panelX + padX + innerW, y);
  nvgStrokeWidth(vg, 1.0f);
  nvgStrokeColor(vg, nvgRGBAf(165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.18f));
  nvgStroke(vg);
  y += 12.0f;

  {
    struct FootBtn { IconId icon; const char* lbl; const char* desc; };
    static const FootBtn kFoot[2] = {
        {IconId::HelpCircle, "Hướng dẫn nút bấm X55", "Xem toàn bộ chức năng D-Pad, XYAB, L1/L2, R1/R2, SELECT & START"},
        {IconId::Info, "Giới thiệu (About)", "Thông tin ứng dụng NEON85 · Đồng hồ & Tiện ích Powkiddy X55"},
    };
    for (int i = 0; i < 2; ++i) {
      float fh = 58.0f;
      bool foc = registerNavGeom(y, fh);
      auto cb = navItems[navIdx - 1].onActivate;
      drawGlassButton(vg, gfx, panelX + padX, y, innerW, fh, 12.0f, theme,
                      false, false, false, false, app.settings.ecoMode);
      if (foc) gfx.drawFocusOutline(vg, panelX + padX - 1.5f, y - 1.5f, innerW + 3.0f, fh + 3.0f, 13.0f, 0.90f);
      drawIcon(vg, kFoot[i].icon, panelX + padX + 22.0f, y + fh * 0.5f, 17.0f, theme.primary);
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 13.5f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, panelX + padX + 40.0f, y + 11.0f, kFoot[i].lbl, nullptr);

      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 10.5f);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.75f));
      drawTruncatedText(vg, panelX + padX + 40.0f, y + 31.0f, innerW - 104.0f, kFoot[i].desc);

      nvgFontSize(vg, 11.0f);
      nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
      nvgText(vg, panelX + padX + innerW - 14.0f, y + fh * 0.5f, "Chi tiết", nullptr);
      if (app.settingsOpen && y + fh > contentTop && y < float(SCREEN_H)) {
        pushClick(app, panelX + padX, y, innerW, fh, cb);
      }
      y += fh + 8.0f;
    }
  }

  float totalContentH = (y - startContentY) + 20.0f;
  float viewportH = float(SCREEN_H) - contentTop;
  app.settingsMaxScrollY = std::max(0.0f, totalContentH - viewportH);
  app.settingsScrollY = std::max(0.0f, std::min(app.settingsMaxScrollY, app.settingsScrollY));

  nvgRestore(vg);

  // About Modal inside Settings
  if (app.settingsOpen && app.settingsAboutOpen) {
    nvgBeginPath(vg);
    nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
    nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.55f));
    nvgFill(vg);
    pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), [&app]() { app.settingsAboutOpen = false; });

    const float mw = 512.0f, mh = 408.0f;
    const float mx = (float(SCREEN_W) - mw) * 0.5f;
    const float my = (float(SCREEN_H) - mh) * 0.5f;
    gfx.drawFrostedPanel(vg, mx, my, mw, mh, 18.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.84f},
                         theme.primary.withAlpha(0.45f), 1.2f, 0.12f);
    pushClick(app, mx, my, mw, mh, []() {});

    gfx.drawFrostedPanel(vg, mx + 22.0f, my + 20.0f, 38.0f, 38.0f, 11.0f,
                         theme.primary.withAlpha(0.16f), theme.primary.withAlpha(0.55f), 1.0f, 0.06f);
    drawIcon(vg, IconId::Info, mx + 41.0f, my + 39.0f, 18.0f, theme.primary);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 17.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + 72.0f, my + 20.0f, "NEON85 · X55 Desk Clock", nullptr);
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 12.0f);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.78f));
    nvgText(vg, mx + 72.0f, my + 43.0f, "Đồng hồ & Tiện ích tối ưu cho Powkiddy X55 (1280×720)", nullptr);

    drawIcon(vg, IconId::CloseX, mx + mw - 28.0f, my + 34.0f, 18.0f, {0.78f, 0.82f, 0.99f, 0.85f});
    pushClick(app, mx + mw - 46.0f, my + 16.0f, 36.0f, 36.0f, [&app]() { app.settingsAboutOpen = false; });

    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.0f);
    nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.92f));
    nvgText(vg, mx + 22.0f, my + 82.0f, "Ứng dụng đồng hồ để bàn phong cách ánh sáng chuyển động,", nullptr);
    nvgText(vg, mx + 22.0f, my + 100.0f, "thiết kế riêng cho màn hình 16:9 Powkiddy X55 (ROCKNIX).", nullptr);

    gfx.drawFrostedPanel(vg, mx + 22.0f, my + 128.0f, mw - 44.0f, 204.0f, 12.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.45f},
                         {0.65f, 0.71f, 0.99f, 0.20f}, 1.0f, 0.05f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.0f);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + 36.0f, my + 142.0f, "Tính năng nổi bật", nullptr);

    static const char* kAboutBullets[6] = {
        "· 10 kiểu mặt đồng hồ (Số Neon, Thanh Sáng Rơi, Kính Mờ, Thủy Tinh...)",
        "· 14 phông nền đồ họa động kèm nhạc nền tổng hợp riêng",
        "· 18 bảng màu chuyển sắc & chế độ Tiết kiệm pin (Eco)",
        "· Lịch Vạn Niên Âm · Dương Việt Nam chuẩn xác & Can Chi từng ngày",
        "· Thời tiết toàn màn hình kèm dự báo 5 ngày từ Open-Meteo",
        "· Bấm giờ, Đếm lùi, Báo thức tùy chỉnh & Giờ quốc tế trên Bản đồ thế giới",
    };
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 12.0f);
    nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.88f));
    for (int i = 0; i < 6; ++i) {
      nvgText(vg, mx + 36.0f, my + 168.0f + float(i) * 24.0f, kAboutBullets[i], nullptr);
    }

    nvgFontSize(vg, 12.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.78f));
    nvgText(vg, mx + 22.0f, my + mh - 32.0f, "Nhấn A hoặc B để quay lại menu", nullptr);

    float clsW = 96.0f, clsH = 36.0f;
    float clsX = mx + mw - 22.0f - clsW, clsY = my + mh - 50.0f;
    drawGlassButton(vg, gfx, clsX, clsY, clsW, clsH, 10.0f, theme, true, false, false, false, app.settings.ecoMode);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, clsX + clsW * 0.5f, clsY + clsH * 0.5f, "Đóng (B)", nullptr);
    pushClick(app, clsX, clsY, clsW, clsH, [&app]() { app.settingsAboutOpen = false; });
  }
}

bool handleSettingsX55(AppRuntime& app, X55Button btn) {
  if (app.settingsAboutOpen) {
    if (btn == X55Button::A || btn == X55Button::B || btn == X55Button::START) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.settingsAboutOpen = false;
      return true;
    }
    return true;
  }

  auto items = buildSettingsNavItems(app);
  int n = int(items.size());
  if (n == 0) return false;
  app.settingsFocusIdx = std::max(0, std::min(n - 1, app.settingsFocusIdx));

  auto scrollIntoView = [&](int idx) {
    // Re-estimate approximate Y from buildSettingsNavItems order or compute directly
    // Compute Y dynamically to match layout:
    float y = 8.0f;
    int cur = 0;
    auto checkItem = [&](float itemY, float itemH) {
      if (cur == idx) {
        float viewH = float(SCREEN_H) - 76.0f;
        if (itemY < app.settingsScrollY + 8.0f) app.settingsScrollY = std::max(0.0f, itemY - 8.0f);
        else if (itemY + itemH > app.settingsScrollY + viewH - 8.0f) {
          app.settingsScrollY = std::min(app.settingsMaxScrollY, itemY + itemH - viewH + 16.0f);
        }
      }
      cur++;
    };
    y += 26.0f; // HUD hdr
    for (int i = 0; i < 3; ++i) checkItem(y, 54.0f);
    y += 54.0f + 20.0f + 26.0f; // Clock hdr
    for (size_t i = 0; i < getClockStyleOptions().size(); ++i) {
      checkItem(y, 40.0f);
      if (i % 2 == 1 || i + 1 == getClockStyleOptions().size()) y += 46.0f;
    }
    y += 14.0f + 26.0f; // Backdrop hdr
    for (size_t i = 0; i < getBackdropStyleOptions().size(); ++i) {
      checkItem(y, 50.0f);
      if (i % 2 == 1 || i + 1 == getBackdropStyleOptions().size()) y += 56.0f;
    }
    checkItem(y, 42.0f);
    y += 42.0f + 20.0f + 26.0f; // Palette hdr
    for (size_t i = 0; i < getPaletteThemes().size(); ++i) {
      checkItem(y, 42.0f);
      if (i % 2 == 1 || i + 1 == getPaletteThemes().size()) y += 50.0f;
    }
    checkItem(y, 42.0f);
    y += 42.0f + 20.0f;
    for (int i = 0; i < 6; ++i) { checkItem(y, 62.0f); y += 70.0f; }
    y += 18.0f;
    for (int i = 0; i < 2; ++i) { checkItem(y, 58.0f); y += 66.0f; }
  };

  if (btn == X55Button::UP) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.settingsDpadActive = true;
    const auto& cur = items[app.settingsFocusIdx];
    int next = app.settingsFocusIdx;
    if (cur.cols > 1) {
      int up = app.settingsFocusIdx - cur.cols;
      if (up >= 0 && items[up].sec == cur.sec && items[up].cols == cur.cols) next = up;
      else {
        int j = app.settingsFocusIdx;
        while (j >= 0 && items[j].sec == cur.sec && items[j].cols == cur.cols) j--;
        next = std::max(0, j);
      }
    } else {
      next = std::max(0, app.settingsFocusIdx - 1);
    }
    app.settingsFocusIdx = next;
    scrollIntoView(next);
    return true;
  }
  if (btn == X55Button::DOWN) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.settingsDpadActive = true;
    const auto& cur = items[app.settingsFocusIdx];
    int next = app.settingsFocusIdx;
    if (cur.cols > 1) {
      int dn = app.settingsFocusIdx + cur.cols;
      if (dn < n && items[dn].sec == cur.sec && items[dn].cols == cur.cols) next = dn;
      else {
        int j = app.settingsFocusIdx;
        while (j < n && items[j].sec == cur.sec && items[j].cols == cur.cols) j++;
        next = std::min(n - 1, j);
      }
    } else {
      next = std::min(n - 1, app.settingsFocusIdx + 1);
    }
    app.settingsFocusIdx = next;
    scrollIntoView(next);
    return true;
  }
  if (btn == X55Button::LEFT) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.settingsDpadActive = true;
    app.settingsFocusIdx = std::max(0, app.settingsFocusIdx - 1);
    scrollIntoView(app.settingsFocusIdx);
    return true;
  }
  if (btn == X55Button::RIGHT) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.settingsDpadActive = true;
    app.settingsFocusIdx = std::min(n - 1, app.settingsFocusIdx + 1);
    scrollIntoView(app.settingsFocusIdx);
    return true;
  }
  if (btn == X55Button::A) {
    items[app.settingsFocusIdx].onActivate();
    return true;
  }
  if (btn == X55Button::B || btn == X55Button::START) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.settingsOpen = false;
    return true;
  }
  if (btn == X55Button::SELECT) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.settingsOpen = false;
    app.guideTab = 0;
    app.guideScrollY = 0.0f;
    app.guideOpen = true;
    return true;
  }
  return false;
}

// =============================================================================
// 2. X55 GUIDE & ABOUT MODAL
// =============================================================================

void renderGuideModal(NVGcontext* vg, GlEffects& gfx, AppRuntime& app) {
  if (!app.guideOpen) return;
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();

  nvgBeginPath(vg);
  nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
  nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.44f));
  nvgFill(vg);
  pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), [&app]() { app.guideOpen = false; });

  const float mw = 768.0f, mh = 600.0f;
  const float mx = (float(SCREEN_W) - mw) * 0.5f;
  const float my = (float(SCREEN_H) - mh) * 0.5f;

  gfx.drawFrostedPanel(vg, mx, my, mw, mh, 18.0f,
                       {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.64f},
                       theme.primary.withAlpha(0.42f), 1.2f, 0.12f);
  pushClick(app, mx, my, mw, mh, []() {});

  // Header
  gfx.drawFrostedPanel(vg, mx + 20.0f, my + 18.0f, 38.0f, 38.0f, 11.0f,
                       theme.primary.withAlpha(0.16f), theme.primary.withAlpha(0.55f), 1.0f, 0.06f);
  drawIcon(vg, app.guideTab == 0 ? IconId::Gamepad : IconId::Info, mx + 39.0f, my + 37.0f, 19.0f, theme.primary);

  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 18.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, mx + 68.0f, my + 18.0f,
          app.guideTab == 0 ? "Hướng dẫn điều khiển Powkiddy X55" : "Giới thiệu NEON85 · X55 Desk Clock",
          nullptr);

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 12.0f);
  nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.78f));
  nvgText(vg, mx + 68.0f, my + 42.0f,
          app.guideTab == 0 ? "Toàn bộ màn hình & menu đều hỗ trợ D-Pad, A/B/X/Y, L1/L2, R1/R2, SELECT & START"
                            : "Ứng dụng đồng hồ & tiện ích tối ưu cho màn hình 1280×720 của Powkiddy X55",
          nullptr);

  drawIcon(vg, IconId::CloseX, mx + mw - 30.0f, my + 34.0f, 18.0f, {0.78f, 0.82f, 0.99f, 0.85f});
  pushClick(app, mx + mw - 48.0f, my + 16.0f, 36.0f, 36.0f, [&app]() { app.guideOpen = false; });

  // Tab Bar
  float tabBarY = my + 68.0f;
  gfx.drawFrostedPanel(vg, mx + 20.0f, tabBarY, 260.0f, 38.0f, 11.0f,
                       {7.0f / 255.0f, 15.0f / 255.0f, 54.0f / 255.0f, 0.48f},
                       {0.65f, 0.71f, 0.99f, 0.20f}, 1.0f, 0.04f);

  float t0W = 148.0f, t1W = 100.0f;
  if (app.guideTab == 0) {
    drawGlassButton(vg, gfx, mx + 24.0f, tabBarY + 4.0f, t0W, 30.0f, 8.0f, theme, true, false, false, false, app.settings.ecoMode);
  }
  drawIcon(vg, IconId::Gamepad, mx + 40.0f, tabBarY + 19.0f, 14.0f, {1, 1, 1, 0.95f});
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 12.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, app.guideTab == 0 ? nvgRGB(255, 255, 255) : nvgRGBAf(0.78f, 0.82f, 0.99f, 0.75f));
  nvgText(vg, mx + 52.0f, tabBarY + 19.0f, "Hướng dẫn phím", nullptr);
  pushClick(app, mx + 24.0f, tabBarY + 4.0f, t0W, 30.0f, [&app]() {
    if (app.guideTab != 0) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.guideTab = 0;
      app.guideScrollY = 0.0f;
    }
  });

  if (app.guideTab == 1) {
    drawGlassButton(vg, gfx, mx + 24.0f + t0W + 4.0f, tabBarY + 4.0f, t1W, 30.0f, 8.0f, theme, true, false, false, false, app.settings.ecoMode);
  }
  drawIcon(vg, IconId::Info, mx + 24.0f + t0W + 24.0f, tabBarY + 19.0f, 14.0f, {1, 1, 1, 0.95f});
  nvgFillColor(vg, app.guideTab == 1 ? nvgRGB(255, 255, 255) : nvgRGBAf(0.78f, 0.82f, 0.99f, 0.75f));
  nvgText(vg, mx + 24.0f + t0W + 36.0f, tabBarY + 19.0f, "About", nullptr);
  pushClick(app, mx + 24.0f + t0W + 4.0f, tabBarY + 4.0f, t1W, 30.0f, [&app]() {
    if (app.guideTab != 1) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.guideTab = 1;
      app.guideScrollY = 0.0f;
    }
  });

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 11.0f);
  nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.72f));
  nvgText(vg, mx + mw - 20.0f, tabBarY + 19.0f, "D-Pad ← / → để chuyển tab mượt mà", nullptr);

  // Scroll viewport
  const float vpX = mx + 20.0f, vpY = tabBarY + 50.0f, vpW = mw - 40.0f, vpH = mh - (vpY - my) - 56.0f;
  nvgSave(vg);
  nvgIntersectScissor(vg, vpX - 2.0f, vpY, vpW + 4.0f, vpH);
  float y = vpY - app.guideScrollY;
  float startY = y;

  if (app.guideTab == 0) {
    // Global Controls Card
    float globH = 174.0f;
    gfx.drawFrostedPanel(vg, vpX, y, vpW, globH, 12.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.36f},
                         {0.65f, 0.71f, 0.99f, 0.20f}, 1.0f, 0.05f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 12.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, theme.accent.toNvg(1.0f));
    nvgText(vg, vpX + 14.0f, y + 12.0f, "PHÍM DÙNG CHUNG TRÊN MỌI MÀN HÌNH", nullptr);

    float colW = (vpW - 36.0f) * 0.5f;
    for (int i = 0; i < 5; ++i) {
      int c = i % 2, r = i / 2;
      float rx = vpX + 14.0f + float(c) * (colW + 8.0f);
      float ry = y + 36.0f + float(r) * 42.0f;
      gfx.drawFrostedPanel(vg, rx, ry, colW, 36.0f, 8.0f,
                           {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.42f},
                           {0.65f, 0.71f, 0.99f, 0.14f}, 1.0f, 0.03f);
      gfx.drawFrostedPanel(vg, rx + 8.0f, ry + 7.0f, 82.0f, 22.0f, 6.0f,
                           theme.primary.withAlpha(0.16f), theme.primary.withAlpha(0.46f), 1.0f, 0.04f);
      nvgFontFaceId(vg, f.orbitronBold);
      nvgFontSize(vg, 10.0f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      nvgText(vg, rx + 49.0f, ry + 18.0f, kGlobalRows[i].keys, nullptr);

      nvgFontFaceId(vg, f.jakartaMedium);
      nvgFontSize(vg, 11.0f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.92f));
      drawTruncatedText(vg, rx + 98.0f, ry + 18.0f, colW - 106.0f, kGlobalRows[i].desc);
    }
    y += globH + 14.0f;

    // Mode sections (2-column grid)
    float secW = (vpW - 12.0f) * 0.5f;
    float secH = 148.0f;
    for (int i = 0; i < 7; ++i) {
      int c = i % 2;
      float sx = vpX + float(c) * (secW + 12.0f);
      gfx.drawFrostedPanel(vg, sx, y, secW, secH, 12.0f,
                           {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.32f},
                           {0.65f, 0.71f, 0.99f, 0.18f}, 1.0f, 0.04f);
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 12.5f);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      nvgFillColor(vg, theme.primary.toNvg(1.0f));
      nvgText(vg, sx + 14.0f, y + 12.0f, kModeSections[i].title, nullptr);

      for (int r = 0; r < kModeSections[i].count; ++r) {
        float ry = y + 36.0f + float(r) * 26.0f;
        nvgFontFaceId(vg, f.monoSemi);
        nvgFontSize(vg, 10.5f);
        nvgFillColor(vg, nvgRGB(255, 255, 255));
        nvgText(vg, sx + 14.0f, ry, kModeSections[i].items[r].keys, nullptr);

        nvgFontFaceId(vg, f.jakartaMedium);
        nvgFontSize(vg, 11.0f);
        nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.85f));
        drawTruncatedText(vg, sx + 104.0f, ry, secW - 116.0f, kModeSections[i].items[r].desc);
      }
      if (c == 1 || i == 6) y += secH + 12.0f;
    }

    // Keyboard Fallback
    gfx.drawFrostedPanel(vg, vpX, y, vpW, 38.0f, 11.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.28f},
                         {0.65f, 0.71f, 0.99f, 0.16f}, 1.0f, 0.04f);
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(0.82f, 0.85f, 1.0f, 0.86f));
    nvgText(vg, vpX + 14.0f, y + 19.0f,
            "Bàn phím PC: Mũi tên = D-Pad · Enter/Space = A · Esc/Bksp = B · X/Y · Q/E = L1/R1 · 1/2 = L2/R2 · Tab = SELECT · M = START",
            nullptr);
    y += 50.0f;
  } else {
    // --- TAB 1: ABOUT & AUDIO/FONTS GUIDE ---
    gfx.drawFrostedPanel(vg, vpX, y, vpW, 92.0f, 12.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.36f},
                         {0.65f, 0.71f, 0.99f, 0.20f}, 1.0f, 0.05f);
    drawIcon(vg, IconId::Sparkles, vpX + 20.0f, y + 20.0f, 16.0f, theme.primary);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 14.0f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, vpX + 36.0f, y + 20.0f, "NEON85 — Đồng hồ & Tiện ích Powkiddy X55", nullptr);

    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 12.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.90f));
    nvgText(vg, vpX + 14.0f, y + 40.0f,
            "Ứng dụng đồng hồ để bàn phong cách ánh sáng chuyển động, thiết kế chuẩn 16:9 (1280×720) cho", nullptr);
    nvgText(vg, vpX + 14.0f, y + 58.0f,
            "Powkiddy X55 (ROCKNIX / PortMaster). Mọi cài đặt lưu gọn trong thư mục app, không sinh rác.", nullptr);
    y += 104.0f;

    float cW = (vpW - 12.0f) * 0.5f;
    gfx.drawFrostedPanel(vg, vpX, y, cW, 126.0f, 12.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.32f},
                         {0.65f, 0.71f, 0.99f, 0.18f}, 1.0f, 0.04f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 12.5f);
    nvgFillColor(vg, theme.primary.toNvg(1.0f));
    nvgText(vg, vpX + 14.0f, y + 12.0f, "Hiển thị & Đồ họa", nullptr);
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.5f);
    nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.88f));
    nvgText(vg, vpX + 14.0f, y + 36.0f, "· 10 kiểu mặt đồng hồ (Neon, Kính Mờ, Thủy Tinh...)", nullptr);
    nvgText(vg, vpX + 14.0f, y + 56.0f, "· 14 phông nền đồ họa động kèm nhạc nền tổng hợp", nullptr);
    nvgText(vg, vpX + 14.0f, y + 76.0f, "· 18 bảng màu chuyển sắc mượt & chế độ Eco", nullptr);
    nvgText(vg, vpX + 14.0f, y + 96.0f, "· 3 chế độ thanh điều khiển: Luôn hiện · Tự ẩn · Ẩn", nullptr);

    gfx.drawFrostedPanel(vg, vpX + cW + 12.0f, y, cW, 126.0f, 12.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.32f},
                         {0.65f, 0.71f, 0.99f, 0.18f}, 1.0f, 0.04f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 12.5f);
    nvgFillColor(vg, theme.accent.toNvg(1.0f));
    nvgText(vg, vpX + cW + 26.0f, y + 12.0f, "Tiện ích tích hợp", nullptr);
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.5f);
    nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.88f));
    nvgText(vg, vpX + cW + 26.0f, y + 36.0f, "· Lịch Vạn Niên Âm · Dương Việt Nam chuẩn xác", nullptr);
    nvgText(vg, vpX + cW + 26.0f, y + 56.0f, "· Thời tiết toàn màn hình + dự báo 5 ngày Open-Meteo", nullptr);
    nvgText(vg, vpX + cW + 26.0f, y + 76.0f, "· Bấm giờ & Đếm lùi chạy nền khi quay về Đồng hồ", nullptr);
    nvgText(vg, vpX + cW + 26.0f, y + 96.0f, "· Báo thức đa âm thanh & Giờ quốc tế trên Bản đồ", nullptr);
    y += 138.0f;

    // Custom Audio & Fonts box
    float audH = 310.0f;
    gfx.drawFrostedPanel(vg, vpX, y, vpW, audH, 12.0f,
                         {11.0f / 255.0f, 22.0f / 255.0f, 77.0f / 255.0f, 0.34f},
                         {0.65f, 0.71f, 0.99f, 0.20f}, 1.0f, 0.05f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.0f);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, vpX + 14.0f, y + 12.0f, "Tự thay nhạc nền, chuông (.mp3 / .ogg / .wav) & Font chữ (fonts/*.ttf)", nullptr);

    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 11.5f);
    nvgFillColor(vg, nvgRGBAf(0.82f, 0.86f, 1.0f, 0.84f));
    nvgText(vg, vpX + 14.0f, y + 34.0f,
            "Chép file vào audio/music/ hoặc audio/alarms/ trùng tên mã. Nếu trống, app tự dùng nhạc Synth mặc định.", nullptr);

    float halfW = (vpW - 36.0f) * 0.5f;
    gfx.drawFrostedPanel(vg, vpX + 14.0f, y + 58.0f, halfW, 236.0f, 10.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.42f},
                         {0.65f, 0.71f, 0.99f, 0.14f}, 1.0f, 0.03f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 11.5f);
    nvgFillColor(vg, theme.primary.toNvg(1.0f));
    nvgText(vg, vpX + 24.0f, y + 66.0f, "Nhạc nền (audio/music/*.mp3)", nullptr);
    const auto& bgOpts = getBackdropStyleOptions();
    nvgFontFaceId(vg, f.monoSemi);
    nvgFontSize(vg, 10.5f);
    for (size_t i = 0; i < bgOpts.size(); ++i) {
      float ry = y + 86.0f + float(i) * 14.5f;
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      std::string fn = bgOpts[i].key + ".mp3";
      nvgText(vg, vpX + 24.0f, ry, fn.c_str(), nullptr);
      nvgFillColor(vg, nvgRGBAf(0.75f, 0.80f, 0.98f, 0.75f));
      nvgText(vg, vpX + 130.0f, ry, bgOpts[i].label.c_str(), nullptr);
    }

    float rColX = vpX + 22.0f + halfW;
    gfx.drawFrostedPanel(vg, rColX, y + 58.0f, halfW, 236.0f, 10.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.42f},
                         {0.65f, 0.71f, 0.99f, 0.14f}, 1.0f, 0.03f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 11.5f);
    nvgFillColor(vg, theme.accent.toNvg(1.0f));
    nvgText(vg, rColX + 10.0f, y + 66.0f, "Chuông báo thức (audio/alarms/*.mp3)", nullptr);
    const auto& sndOpts = getAlarmSoundOptions();
    nvgFontFaceId(vg, f.monoSemi);
    nvgFontSize(vg, 11.0f);
    for (size_t i = 0; i < sndOpts.size(); ++i) {
      float ry = y + 88.0f + float(i) * 20.0f;
      nvgFillColor(vg, nvgRGB(255, 255, 255));
      std::string fn = sndOpts[i].key + ".mp3";
      nvgText(vg, rColX + 10.0f, ry, fn.c_str(), nullptr);
      nvgFillColor(vg, nvgRGBAf(0.75f, 0.80f, 0.98f, 0.75f));
      nvgText(vg, rColX + 120.0f, ry, sndOpts[i].name.c_str(), nullptr);
    }

    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 11.5f);
    nvgFillColor(vg, theme.secondary.toNvg(1.0f));
    nvgText(vg, rColX + 10.0f, y + 206.0f, "Thư mục Font (fonts/*.ttf)", nullptr);
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 10.5f);
    nvgFillColor(vg, nvgRGBAf(0.82f, 0.86f, 1.0f, 0.82f));
    nvgText(vg, rColX + 10.0f, y + 226.0f, "Orbitron, ChakraPetch, JetBrainsMono,", nullptr);
    nvgText(vg, rColX + 10.0f, y + 244.0f, "PlusJakartaSans (.ttf) xem README.md", nullptr);
    y += audH + 12.0f;
  }

  float maxScroll = std::max(0.0f, (y - startY) - vpH);
  app.guideScrollY = std::max(0.0f, std::min(maxScroll, app.guideScrollY));
  nvgRestore(vg);

  // Footer
  nvgBeginPath(vg);
  nvgMoveTo(vg, mx + 20.0f, my + mh - 50.0f);
  nvgLineTo(vg, mx + mw - 20.0f, my + mh - 50.0f);
  nvgStrokeWidth(vg, 1.0f);
  nvgStrokeColor(vg, nvgRGBAf(165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.18f));
  nvgStroke(vg);

  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 11.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.75f));
  nvgText(vg, mx + 20.0f, my + mh - 25.0f, "← / → đổi tab · ↑ / ↓ cuộn nội dung · A / B / START để đóng", nullptr);

  float clsW = 100.0f, clsH = 34.0f;
  float clsX = mx + mw - 20.0f - clsW, clsY = my + mh - 42.0f;
  drawGlassButton(vg, gfx, clsX, clsY, clsW, clsH, 10.0f, theme, true, false, false, false, app.settings.ecoMode);
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 13.0f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(255, 255, 255));
  nvgText(vg, clsX + clsW * 0.5f, clsY + clsH * 0.5f, "Đóng (B)", nullptr);
  pushClick(app, clsX, clsY, clsW, clsH, [&app]() { app.guideOpen = false; });
}

bool handleGuideX55(AppRuntime& app, X55Button btn) {
  if (btn == X55Button::LEFT || btn == X55Button::RIGHT) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.guideTab = (app.guideTab == 0) ? 1 : 0;
    app.guideScrollY = 0.0f;
    return true;
  }
  if (btn == X55Button::UP) {
    app.guideScrollY = std::max(0.0f, app.guideScrollY - 120.0f);
    return true;
  }
  if (btn == X55Button::DOWN) {
    app.guideScrollY = std::min(760.0f, app.guideScrollY + 120.0f);
    return true;
  }
  if (btn == X55Button::A || btn == X55Button::B || btn == X55Button::SELECT || btn == X55Button::START) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.guideOpen = false;
    return true;
  }
  return true;
}

// =============================================================================
// 3. TOP HUD + BOTTOM NAVIGATION DOCK + GLOBAL OVERLAYS + RENDER APP UI
// =============================================================================

namespace {

void renderTopHud(NVGcontext* vg, GlEffects& gfx, AppRuntime& app) {
  if (app.hudAllAlpha <= 0.01f) return;
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();

  // Left: WeatherTrigger (when WeatherView is closed)
  if (!app.weatherOpen) {
    nvgSave(vg);
    nvgGlobalAlpha(vg, app.hudAllAlpha);
    bool hasW = app.weather.hasWeatherData();
    bool loadW = app.weather.isWeatherLoading();
    std::string errW = app.weather.weatherError();
    WeatherData wd = app.weather.weatherSnapshot();
    WeatherDescription wDesc = hasW ? mapWmoCode(wd.weatherCode) : WeatherDescription{"", WeatherKind::Partly};

    float wx = 22.0f, wy = 14.0f;
    IconId wIcon = IconId::CloudSun;
    ColorRGBA wCol = hexColor("#fde68a");
    if (hasW) {
      switch (wDesc.kind) {
        case WeatherKind::Clear: wIcon = IconId::Sun; wCol = hexColor("#fcd34d"); break;
        case WeatherKind::Partly: wIcon = IconId::CloudSun; wCol = hexColor("#fde68a"); break;
        case WeatherKind::Rain: wIcon = IconId::CloudRain; wCol = hexColor("#67e8f9"); break;
        case WeatherKind::Storm: wIcon = IconId::CloudLightning; wCol = hexColor("#f0abfc"); break;
        case WeatherKind::Snow: wIcon = IconId::Snowflake; wCol = hexColor("#bae6fd"); break;
        case WeatherKind::Fog: wIcon = IconId::CloudFog; wCol = hexColor("#c7d2fe"); break;
        default: wIcon = IconId::Cloud; wCol = hexColor("#c7d2fe"); break;
      }
    } else if (loadW) {
      wIcon = IconId::Refresh;
      wCol = theme.primary;
    }
    drawIcon(vg, wIcon, wx + 14.0f, wy + 20.0f, 22.0f, wCol);

    char tStr[24];
    if (hasW) std::snprintf(tStr, sizeof(tStr), "%d°C", wd.temperature);
    else if (!errW.empty()) std::snprintf(tStr, sizeof(tStr), "Ngoại tuyến");
    else std::snprintf(tStr, sizeof(tStr), "--°C");

    nvgFontFaceId(vg, f.orbitronBold);
    nvgFontSize(vg, 15.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, wx + 36.0f, wy + 5.0f, tStr, nullptr);
    float tw = nvgTextBounds(vg, 0, 0, tStr, nullptr, nullptr);

    const char* locNm = hasW ? wd.locationName.c_str() : app.weatherLoc.name.c_str();
    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.0f);
    nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.90f));
    drawTruncatedText(vg, wx + 44.0f + tw, wy + 6.0f, 140.0f, locNm);

    if (hasW) {
      nvgFontSize(vg, 11.0f);
      nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.80f));
      nvgText(vg, wx + 36.0f, wy + 25.0f, wDesc.label.c_str(), nullptr);
    }

    pushClick(app, wx, wy, 230.0f, 44.0f, [&app]() {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.weatherAnimDir = true;
      app.weatherChangedMs = app.steadyMs;
      app.weatherOpen = true;
    });
    nvgRestore(vg);
  }

  // Right Controls (auto-hide smoothly)
  float rightAlpha = app.hudAllAlpha * app.hudSecondaryAlpha;
  if (rightAlpha <= 0.01f) return;

  nvgSave(vg);
  nvgGlobalAlpha(vg, rightAlpha);
  float offsetY = -6.0f * (1.0f - app.hudSecondaryAlpha);
  nvgTranslate(vg, 0.0f, offsetY);

  float rx = float(SCREEN_W) - 22.0f;
  const float btnH = 38.0f;
  const float by = 13.0f;
  const float gap = 8.0f;

  // 1. Settings trigger (38x38)
  rx -= 38.0f;
  drawGlassButton(vg, gfx, rx, by, 38.0f, btnH, 11.0f, theme, false, false, false, false, app.settings.ecoMode);
  drawIcon(vg, IconId::Sliders, rx + 19.0f, by + btnH * 0.5f, 16.0f, {0.88f, 0.91f, 1.0f, 0.96f});
  if (app.hudSecondaryAlpha > 0.5f) {
    pushClick(app, rx, by, 38.0f, btnH, [&app]() {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.settingsOpen = true;
    });
  }

  // 2. Sound button
  rx -= (gap + 82.0f);
  drawGlassButton(vg, gfx, rx, by, 82.0f, btnH, 11.0f, theme, false, false, false, false, app.settings.ecoMode);
  drawIcon(vg, app.settings.buttonSound ? IconId::VolumeOn : IconId::VolumeOff,
           rx + 18.0f, by + btnH * 0.5f, 15.0f,
           app.settings.buttonSound ? theme.accent : ColorRGBA{0.65f, 0.72f, 0.99f, 0.65f});
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 12.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, app.settings.buttonSound ? nvgRGBAf(0.88f, 0.91f, 1.0f, 0.95f)
                                            : nvgRGBAf(0.65f, 0.72f, 0.99f, 0.65f));
  nvgText(vg, rx + 31.0f, by + btnH * 0.5f, app.settings.buttonSound ? "Nhạc" : "Tắt âm", nullptr);
  if (app.hudSecondaryAlpha > 0.5f) {
    pushClick(app, rx, by, 82.0f, btnH, [&app]() {
      app.settings.buttonSound = !app.settings.buttonSound;
      app.audio.syncAmbientMusic(app.settings.buttonSound, app.settings.backdropStyle);
      if (app.settings.buttonSound) app.audio.playUiTick();
      persistSettings(app);
    });
  }

  // 3. Eco button
  rx -= (gap + 72.0f);
  if (app.settings.ecoMode) {
    gfx.drawFrostedPanel(vg, rx, by, 72.0f, btnH, 11.0f,
                         {16.0f / 255.0f, 185.0f / 255.0f, 129.0f / 255.0f, 0.25f},
                         {52.0f / 255.0f, 211.0f / 255.0f, 153.0f / 255.0f, 0.55f}, 1.0f, 0.08f);
  } else {
    drawGlassButton(vg, gfx, rx, by, 72.0f, btnH, 11.0f, theme, false, false, false, false, app.settings.ecoMode);
  }
  ColorRGBA ecoCol = app.settings.ecoMode ? hexColor("#a7f3d0") : ColorRGBA{0.88f, 0.91f, 1.0f, 0.95f};
  drawIcon(vg, IconId::Leaf, rx + 18.0f, by + btnH * 0.5f, 14.0f, ecoCol);
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 12.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, ecoCol.toNvg(1.0f));
  nvgText(vg, rx + 31.0f, by + btnH * 0.5f, "Eco", nullptr);
  if (app.hudSecondaryAlpha > 0.5f) {
    pushClick(app, rx, by, 72.0f, btnH, [&app]() {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.settings.ecoMode = !app.settings.ecoMode;
      persistSettings(app);
    });
  }

  // 4. 24H/12H toggle
  rx -= (gap + 52.0f);
  drawGlassButton(vg, gfx, rx, by, 52.0f, btnH, 11.0f, theme, false, false, false, false, app.settings.ecoMode);
  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 12.0f);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.95f));
  nvgText(vg, rx + 26.0f, by + btnH * 0.5f, app.settings.is24Hour ? "24H" : "12H", nullptr);
  if (app.hudSecondaryAlpha > 0.5f) {
    pushClick(app, rx, by, 52.0f, btnH, [&app]() {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.settings.is24Hour = !app.settings.is24Hour;
      persistSettings(app);
    });
  }

  // 5. Palette quick cycle
  std::string palLabel = (app.settings.autoPalette ? "Tự động · " : "") + theme.name;
  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 12.0f);
  float palW = std::min(190.0f, nvgTextBounds(vg, 0, 0, palLabel.c_str(), nullptr, nullptr) + 42.0f);
  rx -= (gap + palW);
  drawGlassButton(vg, gfx, rx, by, palW, btnH, 11.0f, theme, false, false, false, false, app.settings.ecoMode);
  drawIcon(vg, IconId::Palette, rx + 18.0f, by + btnH * 0.5f, 14.0f, theme.primary);
  nvgFontFaceId(vg, f.jakartaMedium);
  nvgFontSize(vg, 12.0f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.95f));
  drawTruncatedText(vg, rx + 31.0f, by + btnH * 0.5f, palW - 42.0f, palLabel.c_str());
  if (app.hudSecondaryAlpha > 0.5f) {
    pushClick(app, rx, by, palW, btnH, [&app]() { cyclePalette(app); });
  }

  // 6. Backdrop quick cycle
  std::string bgName;
  for (const auto& bo : getBackdropStyleOptions()) {
    if (bo.id == app.settings.backdropStyle) { bgName = bo.label; break; }
  }
  std::string bgLabel = (app.settings.autoBackdrop ? "Tự động · " : "") + bgName;
  float bgW = std::min(196.0f, nvgTextBounds(vg, 0, 0, bgLabel.c_str(), nullptr, nullptr) + 42.0f);
  rx -= (gap + bgW);
  drawGlassButton(vg, gfx, rx, by, bgW, btnH, 11.0f, theme, false, false, false, false, app.settings.ecoMode);
  drawIcon(vg, IconId::Layers, rx + 18.0f, by + btnH * 0.5f, 14.0f, theme.accent);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(0.88f, 0.91f, 1.0f, 0.95f));
  drawTruncatedText(vg, rx + 31.0f, by + btnH * 0.5f, bgW - 42.0f, bgLabel.c_str());
  if (app.hudSecondaryAlpha > 0.5f) {
    pushClick(app, rx, by, bgW, btnH, [&app]() { cycleBackdrop(app); });
  }

  nvgRestore(vg);
}

void renderBottomDockAndBattery(NVGcontext* vg, GlEffects& gfx, AppRuntime& app) {
  if (app.hudAllAlpha <= 0.01f) return;
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();

  // Battery Indicator Bottom-Left
  nvgSave(vg);
  nvgGlobalAlpha(vg, app.hudAllAlpha * 0.90f);
  ColorRGBA batCol = app.battery.charging
      ? hexColor("#6ee7b7")
      : (app.battery.level <= 20 ? hexColor("#fb7185") : hexColor("#67e8f9"));
  IconId batIcon = app.battery.charging
      ? IconId::BatteryCharging
      : (app.battery.level <= 20 ? IconId::BatteryLow
                                 : (app.battery.level <= 55 ? IconId::BatteryMedium : IconId::BatteryFull));
  float bx = 18.0f, by = float(SCREEN_H) - 24.0f;
  drawIcon(vg, batIcon, bx + 10.0f, by, 18.0f, batCol);
  char batBuf[12];
  std::snprintf(batBuf, sizeof(batBuf), "%d%%", app.battery.level);
  nvgFontFaceId(vg, f.orbitronBold);
  nvgFontSize(vg, 11.5f);
  nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGBAf(0.01f, 0.02f, 0.08f, 0.65f));
  nvgText(vg, bx + 25.0f, by + 1.5f, batBuf, nullptr);
  nvgFillColor(vg, batCol.toNvg(1.0f));
  nvgText(vg, bx + 25.0f, by, batBuf, nullptr);
  nvgRestore(vg);

  // Clock Style Selector Strip (in Clock mode when HUD secondary controls visible)
  if (!app.weatherOpen && app.mode == AppMode::Clock && app.hudAllAlpha * app.hudSecondaryAlpha > 0.01f) {
    nvgSave(vg);
    nvgGlobalAlpha(vg, app.hudAllAlpha * app.hudSecondaryAlpha);
    nvgTranslate(vg, 0.0f, 6.0f * (1.0f - app.hudSecondaryAlpha));

    const auto& csOpts = getClockStyleOptions();
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 12.0f);
    std::vector<float> itemWidths(csOpts.size());
    float totalW = 0.0f;
    for (size_t i = 0; i < csOpts.size(); ++i) {
      itemWidths[i] = nvgTextBounds(vg, 0, 0, csOpts[i].shortLabel.c_str(), nullptr, nullptr) + 20.0f;
      totalW += itemWidths[i] + (i > 0 ? 6.0f : 0.0f);
    }

    float sx = (float(SCREEN_W) - totalW) * 0.5f;
    float sy = float(SCREEN_H) - 96.0f;
    float sh = 28.0f;
    for (size_t i = 0; i < csOpts.size(); ++i) {
      bool act = (app.settings.clockStyle == csOpts[i].id);
      if (act) {
        drawGlassButton(vg, gfx, sx, sy, itemWidths[i], sh, 8.0f, theme,
                        true, false, false, false, app.settings.ecoMode);
      }
      nvgFontFaceId(vg, f.jakartaSemi);
      nvgFontSize(vg, 12.0f);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, act ? nvgRGB(255, 255, 255) : nvgRGBAf(0.78f, 0.82f, 0.99f, 0.78f));
      nvgText(vg, sx + itemWidths[i] * 0.5f, sy + sh * 0.5f, csOpts[i].shortLabel.c_str(), nullptr);
      ClockStyle stId = csOpts[i].id;
      if (app.hudSecondaryAlpha > 0.5f) {
        pushClick(app, sx, sy, itemWidths[i], sh, [&app, stId]() {
          if (app.settings.buttonSound) app.audio.playUiTick();
          pokeAutoControls(app);
          app.settings.clockStyle = stId;
          persistSettings(app);
        });
      }
      sx += itemWidths[i] + 6.0f;
    }
    nvgRestore(vg);
  }

  // Primary Mode Dock
  nvgSave(vg);
  nvgGlobalAlpha(vg, app.hudAllAlpha);
  nvgTranslate(vg, 0.0f, 16.0f * (1.0f - app.hudAllAlpha));

  int activeAlarms = 0;
  for (const auto& a : app.alarms) if (a.enabled) activeAlarms++;

  struct ModeEntry { AppMode id; const char* lbl; IconId icon; };
  static const ModeEntry kModes[6] = {
      {AppMode::Clock, "Đồng hồ", IconId::Clock},
      {AppMode::Calendar, "Lịch", IconId::Calendar},
      {AppMode::Stopwatch, "Bấm giờ", IconId::Timer},
      {AppMode::Timer, "Đếm lùi", IconId::Hourglass},
      {AppMode::Alarms, "Báo thức", IconId::AlarmClock},
      {AppMode::World, "Quốc tế", IconId::Globe},
  };

  nvgFontFaceId(vg, f.jakartaSemi);
  nvgFontSize(vg, 13.5f);
  float widths[6];
  float dockW = 12.0f;
  char alarmCountStr[16];
  std::snprintf(alarmCountStr, sizeof(alarmCountStr), " (%d)", activeAlarms);
  for (int i = 0; i < 6; ++i) {
    float tw = nvgTextBounds(vg, 0, 0, kModes[i].lbl, nullptr, nullptr);
    if (kModes[i].id == AppMode::Alarms && activeAlarms > 0) {
      tw += nvgTextBounds(vg, 0, 0, alarmCountStr, nullptr, nullptr);
    }
    widths[i] = tw + 48.0f;
    dockW += widths[i] + (i > 0 ? 4.0f : 0.0f);
  }

  float dockH = 50.0f;
  float dockX = (float(SCREEN_W) - dockW) * 0.5f;
  float dockY = float(SCREEN_H) - 12.0f - dockH;
  gfx.drawFrostedPanel(vg, dockX, dockY, dockW, dockH, 16.0f,
                       {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f},
                       {165.0f / 255.0f, 180.0f / 255.0f, 252.0f / 255.0f, 0.22f},
                       1.0f, 0.09f);

  float mx = dockX + 6.0f;
  for (int i = 0; i < 6; ++i) {
    bool act = (!app.weatherOpen && app.mode == kModes[i].id);
    float my = dockY + 6.0f, mh = 38.0f;
    if (act) {
      drawGlassButton(vg, gfx, mx, my, widths[i], mh, 12.0f, theme,
                      true, false, false, false, app.settings.ecoMode);
    }
    ColorRGBA icCol = act ? ColorRGBA{1, 1, 1, 0.98f} : ColorRGBA{0.78f, 0.82f, 0.99f, 0.80f};
    drawIcon(vg, kModes[i].icon, mx + 20.0f, my + mh * 0.5f, 15.5f, icCol);

    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.5f);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, icCol.toNvg(1.0f));
    nvgText(vg, mx + 34.0f, my + mh * 0.5f, kModes[i].lbl, nullptr);

    if (kModes[i].id == AppMode::Alarms && activeAlarms > 0) {
      float lw = nvgTextBounds(vg, 0, 0, kModes[i].lbl, nullptr, nullptr);
      nvgFontFaceId(vg, f.monoSemi);
      nvgFontSize(vg, 11.5f);
      nvgFillColor(vg, theme.primary.toNvg(1.0f));
      nvgText(vg, mx + 36.0f + lw, my + mh * 0.5f, alarmCountStr, nullptr);
    }

    AppMode mId = kModes[i].id;
    pushClick(app, mx, my, widths[i], mh, [&app, mId]() { switchMode(app, mId); });
    mx += widths[i] + 4.0f;
  }
  nvgRestore(vg);
}

void renderGlobalModalsAndToasts(NVGcontext* vg, GlEffects& gfx, AppRuntime& app) {
  const auto& theme = app.smoothTheme.current();
  const auto& f = gfx.fonts();

  // HUD Mode Toast (shows for 1800ms)
  int64_t toastAge = app.steadyMs - app.hudToastAtMs;
  if (!app.hudToastText.empty() && toastAge >= 0 && toastAge < 1800) {
    float alpha = 1.0f;
    if (toastAge < 180) alpha = float(toastAge) / 180.0f;
    else if (toastAge > 1600) alpha = float(1800 - toastAge) / 200.0f;
    nvgSave(vg);
    nvgGlobalAlpha(vg, std::max(0.0f, std::min(1.0f, alpha)));
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.5f);
    float tw = nvgTextBounds(vg, 0, 0, app.hudToastText.c_str(), nullptr, nullptr) + 36.0f;
    float tx = (float(SCREEN_W) - tw) * 0.5f, ty = 78.0f, th = 34.0f;
    gfx.drawFrostedPanel(vg, tx, ty, tw, th, 11.0f,
                         {10.0f / 255.0f, 20.0f / 255.0f, 69.0f / 255.0f, 0.34f},
                         theme.primary.withAlpha(0.36f), 1.0f, 0.14f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGBAf(1, 1, 1, 0.96f));
    nvgText(vg, float(SCREEN_W) * 0.5f, ty + th * 0.5f, app.hudToastText.c_str(), nullptr);
    nvgRestore(vg);
  }

  // Ringing Alarm Modal
  if (app.alarmRinging) {
    nvgBeginPath(vg);
    nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
    nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.48f));
    nvgFill(vg);
    pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), []() {});

    const float mw = 448.0f, mh = 286.0f;
    const float mx = (float(SCREEN_W) - mw) * 0.5f;
    const float my = (float(SCREEN_H) - mh) * 0.5f;
    gfx.drawFrostedPanel(vg, mx, my, mw, mh, 24.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.62f},
                         theme.primary.withAlpha(0.65f), 2.0f, 0.12f,
                         theme.primary.withAlpha(0.35f), 32.0f);

    float bounceY = std::fabs(std::sin(float(app.steadyMs) * 0.006f)) * 7.0f;
    gfx.drawFrostedPanel(vg, mx + mw * 0.5f - 32.0f, my + 24.0f - bounceY, 64.0f, 64.0f, 32.0f,
                         theme.primary.withAlpha(0.22f), theme.primary.withAlpha(0.62f), 1.0f, 0.08f);
    drawIcon(vg, IconId::BellRing, mx + mw * 0.5f, my + 56.0f - bounceY, 30.0f, theme.primary);

    nvgFontFaceId(vg, f.orbitronExtra);
    nvgFontSize(vg, 38.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + mw * 0.5f, my + 104.0f, app.ringingAlarm.time.c_str(), nullptr);

    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 18.0f);
    nvgFillColor(vg, theme.secondary.toNvg(1.0f));
    nvgText(vg, mx + mw * 0.5f, my + 154.0f, app.ringingAlarm.label.c_str(), nullptr);

    float bW = 190.0f, bH = 44.0f, bY = my + mh - 24.0f - bH;
    float snX = mx + 24.0f, dmX = mx + mw - 24.0f - bW;
    drawGlassButton(vg, gfx, snX, bY, bW, bH, 12.0f, theme, false, false, false, false, app.settings.ecoMode);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, snX + bW * 0.5f, bY + bH * 0.5f, "Báo lại 5 phút [B]", nullptr);
    pushClick(app, snX, bY, bW, bH, [&app]() { snoozeAlarm(app); });

    drawGlassButton(vg, gfx, dmX, bY, bW, bH, 12.0f, theme, true, false, false, false, app.settings.ecoMode);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, dmX + bW * 0.5f, bY + bH * 0.5f, "Tắt báo thức [A]", nullptr);
    pushClick(app, dmX, bY, bW, bH, [&app]() { dismissAlarm(app); });
  }

  // Background Timer Finished Modal (when user switched away from Timer screen)
  if (app.timerFinished && (app.weatherOpen || app.mode != AppMode::Timer)) {
    nvgBeginPath(vg);
    nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
    nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.40f));
    nvgFill(vg);
    pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), []() {});

    const float mw = 384.0f, mh = 236.0f;
    const float mx = (float(SCREEN_W) - mw) * 0.5f;
    const float my = (float(SCREEN_H) - mh) * 0.5f;
    gfx.drawFrostedPanel(vg, mx, my, mw, mh, 18.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.62f},
                         theme.primary.withAlpha(0.45f), 1.2f, 0.10f,
                         theme.primary.withAlpha(0.22f), 26.0f);

    float bounceY = std::fabs(std::sin(float(app.steadyMs) * 0.006f)) * 6.0f;
    gfx.drawFrostedPanel(vg, mx + mw * 0.5f - 28.0f, my + 22.0f - bounceY, 56.0f, 56.0f, 28.0f,
                         theme.primary.withAlpha(0.22f), theme.primary.withAlpha(0.62f), 1.0f, 0.08f);
    drawIcon(vg, IconId::BellRing, mx + mw * 0.5f, my + 50.0f - bounceY, 26.0f, theme.primary);

    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 20.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + mw * 0.5f, my + 92.0f, "Hết giờ đếm ngược!", nullptr);

    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.0f);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.82f));
    nvgText(vg, mx + mw * 0.5f, my + 122.0f, "Bộ đếm lùi đã hoàn tất thời gian cài đặt.", nullptr);

    float bX = mx + 24.0f, bW = mw - 48.0f, bH = 44.0f, bY = my + mh - 24.0f - bH;
    drawGlassButton(vg, gfx, bX, bY, bW, bH, 12.0f, theme, true, false, false, false, app.settings.ecoMode);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 14.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + mw * 0.5f, bY + bH * 0.5f, "Tắt chuông [A / B]", nullptr);
    pushClick(app, bX, bY, bW, bH, [&app]() {
      if (app.settings.buttonSound) app.audio.playUiTick();
      stopTimerRinging(app);
      app.timerRemSec = app.timerTotalSec;
    });
  }

  // Exit Confirmation Modal
  if (app.exitConfirmOpen) {
    nvgBeginPath(vg);
    nvgRect(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H));
    nvgFillColor(vg, nvgRGBAf(2.0f / 255.0f, 5.0f / 255.0f, 21.0f / 255.0f, 0.42f));
    nvgFill(vg);
    pushClick(app, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H), [&app]() { app.exitConfirmOpen = false; });

    const float mw = 384.0f, mh = 228.0f;
    const float mx = (float(SCREEN_W) - mw) * 0.5f;
    const float my = (float(SCREEN_H) - mh) * 0.5f;
    gfx.drawFrostedPanel(vg, mx, my, mw, mh, 18.0f,
                         {8.0f / 255.0f, 17.0f / 255.0f, 61.0f / 255.0f, 0.58f},
                         theme.primary.withAlpha(0.40f), 1.2f, 0.10f);
    pushClick(app, mx, my, mw, mh, []() {});

    gfx.drawFrostedPanel(vg, mx + mw * 0.5f - 24.0f, my + 24.0f, 48.0f, 48.0f, 14.0f,
                         theme.primary.withAlpha(0.16f), theme.primary.withAlpha(0.55f), 1.0f, 0.06f);
    drawIcon(vg, IconId::Power, mx + mw * 0.5f, my + 48.0f, 22.0f, theme.primary);

    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 18.0f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, mx + mw * 0.5f, my + 86.0f, "Thoát ứng dụng?", nullptr);

    nvgFontFaceId(vg, f.jakartaMedium);
    nvgFontSize(vg, 13.0f);
    nvgFillColor(vg, nvgRGBAf(0.78f, 0.82f, 0.99f, 0.82f));
    nvgText(vg, mx + mw * 0.5f, my + 114.0f, "Bạn có chắc chắn muốn đóng NEON85 Clock không?", nullptr);

    float bW = (mw - 60.0f) * 0.5f, bH = 42.0f, bY = my + mh - 24.0f - bH;
    float cX = mx + 24.0f, okX = cX + bW + 12.0f;

    drawGlassButton(vg, gfx, cX, bY, bW, bH, 11.0f, theme, false, false, false, false, app.settings.ecoMode);
    if (app.exitFocusBtn == 0) gfx.drawFocusOutline(vg, cX - 2.0f, bY - 2.0f, bW + 4.0f, bH + 4.0f, 12.0f, 0.90f);
    nvgFontFaceId(vg, f.jakartaSemi);
    nvgFontSize(vg, 13.5f);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, cX + bW * 0.5f, bY + bH * 0.5f, "Ở lại [B]", nullptr);
    pushClick(app, cX, bY, bW, bH, [&app]() {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.exitConfirmOpen = false;
    });

    drawGlassButton(vg, gfx, okX, bY, bW, bH, 11.0f, theme, true, false, false, false, app.settings.ecoMode);
    if (app.exitFocusBtn == 1) gfx.drawFocusOutline(vg, okX - 2.0f, bY - 2.0f, bW + 4.0f, bH + 4.0f, 12.0f, 0.90f);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgText(vg, okX + bW * 0.5f, bY + bH * 0.5f, "Thoát [A]", nullptr);
    pushClick(app, okX, bY, bW, bH, [&app]() {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.quitRequested = true;
    });
  }
}

} // namespace

// =============================================================================
// 4. MASTER RENDER & MASTER X55 INPUT DISPATCHER
// =============================================================================

void renderAppUi(NVGcontext* vg, GlEffects& gfx, AppRuntime& app) {
  app.clickRects.clear();
  const auto& theme = app.smoothTheme.current();

  renderTopHud(vg, gfx, app);

  // Stage vertical bounds
  float stageTop = 58.0f;
  float stageBot = (!app.weatherOpen && app.mode == AppMode::Clock) ? 616.0f : 654.0f;

  // Slide transition when switching modes or opening/closing weather
  float slideOffsetX = 0.0f;
  float slideAlpha = 1.0f;
  int64_t modeAge = app.steadyMs - app.modeChangedMs;
  int64_t weatherAge = app.steadyMs - app.weatherChangedMs;
  if (weatherAge >= 0 && weatherAge < 240) {
    float p = float(weatherAge) / 240.0f;
    float ease = 1.0f - std::pow(1.0f - p, 3.0f);
    slideOffsetX = (app.weatherAnimDir ? 1.0f : -1.0f) * 56.0f * (1.0f - ease);
    slideAlpha = ease;
  } else if (modeAge >= 0 && modeAge < 240) {
    float p = float(modeAge) / 240.0f;
    float ease = 1.0f - std::pow(1.0f - p, 3.0f);
    slideOffsetX = float(app.modeSlideDir) * 56.0f * (1.0f - ease);
    slideAlpha = ease;
  }

  nvgSave(vg);
  nvgTranslate(vg, slideOffsetX, 0.0f);
  nvgGlobalAlpha(vg, slideAlpha);

  if (app.weatherOpen) {
    renderWeatherView(vg, gfx, app, stageTop, stageBot);
  } else {
    switch (app.mode) {
      case AppMode::Clock:
        app.clockFaces.render(vg, gfx, app.clockTime, app.settings.clockStyle,
                              app.settings.is24Hour, app.settings.showSeconds,
                              app.settings.ecoMode, theme, stageTop, stageBot, slideAlpha);
        break;
      case AppMode::Calendar:
        renderCalendarView(vg, gfx, app, stageTop, stageBot);
        break;
      case AppMode::Stopwatch:
        renderStopwatchView(vg, gfx, app, stageTop, stageBot);
        break;
      case AppMode::Timer:
        renderTimerView(vg, gfx, app, stageTop, stageBot);
        break;
      case AppMode::Alarms:
        renderAlarmsView(vg, gfx, app, stageTop, stageBot);
        break;
      case AppMode::World:
        renderWorldClockView(vg, gfx, app, stageTop, stageBot);
        break;
      default:
        break;
    }
  }
  nvgRestore(vg);

  renderBottomDockAndBattery(vg, gfx, app);
  renderGlobalModalsAndToasts(vg, gfx, app);
  renderSettingsDrawer(vg, gfx, app);
  renderGuideModal(vg, gfx, app);
}

void handleX55Button(AppRuntime& app, X55Button btn) {
  // 1. Exit Confirm modal highest priority
  if (app.exitConfirmOpen) {
    if (btn == X55Button::LEFT || btn == X55Button::RIGHT ||
        btn == X55Button::UP || btn == X55Button::DOWN) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.exitFocusBtn = (app.exitFocusBtn == 0) ? 1 : 0;
      return;
    }
    if (btn == X55Button::B || btn == X55Button::SELECT) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.exitConfirmOpen = false;
      return;
    }
    if (btn == X55Button::A) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      if (app.exitFocusBtn == 1) app.quitRequested = true;
      else app.exitConfirmOpen = false;
      return;
    }
    return;
  }

  // 2. Active ringing alarm
  if (app.alarmRinging) {
    if (btn == X55Button::A) dismissAlarm(app);
    else if (btn == X55Button::B) snoozeAlarm(app);
    return;
  }

  // 3. Background timer ringing when outside Timer mode
  if (app.timerFinished && (app.weatherOpen || app.mode != AppMode::Timer)) {
    if (btn == X55Button::A || btn == X55Button::B) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      stopTimerRinging(app);
      app.timerRemSec = app.timerTotalSec;
    }
    return;
  }

  // 4. Guide Modal
  if (app.guideOpen) {
    if (handleGuideX55(app, btn)) return;
  }

  // 5. Settings Drawer
  if (app.settingsOpen) {
    if (handleSettingsX55(app, btn)) return;
  }

  // 6. Fullscreen Weather view
  if (app.weatherOpen) {
    if (handleWeatherX55(app, btn)) return;
  }

  // 7. Sub-views (Calendar / Stopwatch / Timer / Alarms / World)
  if (!app.weatherOpen && app.mode != AppMode::Clock) {
    bool handled = false;
    switch (app.mode) {
      case AppMode::Calendar: handled = handleCalendarX55(app, btn); break;
      case AppMode::Stopwatch: handled = handleStopwatchX55(app, btn); break;
      case AppMode::Timer: handled = handleTimerX55(app, btn); break;
      case AppMode::Alarms: handled = handleAlarmsX55(app, btn); break;
      case AppMode::World: handled = handleWorldX55(app, btn); break;
      default: break;
    }
    if (handled) return;
  }

  // 8. Global shortcuts
  if (btn == X55Button::L2) { cycleBackdrop(app); return; }
  if (btn == X55Button::R2) { cyclePalette(app); return; }
  if (btn == X55Button::L1) { cycleMode(app, -1); return; }
  if (btn == X55Button::R1) { cycleMode(app, 1); return; }
  if (btn == X55Button::START) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.settingsOpen = !app.settingsOpen;
    return;
  }
  if (btn == X55Button::SELECT) {
    if (app.settings.buttonSound) app.audio.playUiTick();
    app.exitFocusBtn = 1;
    app.exitConfirmOpen = true;
    return;
  }

  // 9. Clock Screen Quick Controls
  if (!app.weatherOpen && app.mode == AppMode::Clock) {
    if (btn == X55Button::LEFT) cycleClockStyleDelta(app, -1);
    else if (btn == X55Button::RIGHT) cycleClockStyleDelta(app, 1);
    else if (btn == X55Button::X) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      pokeAutoControls(app);
      app.settings.is24Hour = !app.settings.is24Hour;
      persistSettings(app);
    } else if (btn == X55Button::UP) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.weatherAnimDir = true;
      app.weatherChangedMs = app.steadyMs;
      app.weatherOpen = true;
    } else if (btn == X55Button::DOWN) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      app.guideTab = 0;
      app.guideScrollY = 0.0f;
      app.guideOpen = true;
    } else if (btn == X55Button::A) {
      app.settings.buttonSound = !app.settings.buttonSound;
      app.audio.syncAmbientMusic(app.settings.buttonSound, app.settings.backdropStyle);
      if (app.settings.buttonSound) app.audio.playUiTick();
      pokeAutoControls(app);
      persistSettings(app);
    } else if (btn == X55Button::B) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      cycleHudMode(app);
    } else if (btn == X55Button::Y) {
      if (app.settings.buttonSound) app.audio.playUiTick();
      pokeAutoControls(app);
      app.settings.ecoMode = !app.settings.ecoMode;
      persistSettings(app);
    }
  }
}

} // namespace neon85
