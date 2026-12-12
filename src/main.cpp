#include <GLES2/gl2.h>
#include <SDL2/SDL.h>

#define NANOVG_GLES2_IMPLEMENTATION
#include "nanovg.h"
#include "nanovg_gl.h"
#include "nanovg_gl_utils.h"

#include "gl_effects.hpp"
#include "storage.hpp"
#include "types.hpp"
#include "ui_common.hpp"
#include "ui_views.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

using namespace neon85;

struct ViewportRect {
  int x = 0;
  int y = 0;
  int w = SCREEN_W;
  int h = SCREEN_H;
};

ViewportRect computeAspectViewport(int drawW, int drawH) {
  ViewportRect vp;
  if (drawW <= 0 || drawH <= 0) return vp;
  float targetAspect = float(SCREEN_W) / float(SCREEN_H);
  float winAspect = float(drawW) / float(drawH);
  if (std::fabs(winAspect - targetAspect) < 0.005f) {
    vp.x = 0;
    vp.y = 0;
    vp.w = drawW;
    vp.h = drawH;
  } else if (winAspect > targetAspect) {
    vp.h = drawH;
    vp.w = int(std::lround(float(drawH) * targetAspect));
    vp.x = (drawW - vp.w) / 2;
    vp.y = 0;
  } else {
    vp.w = drawW;
    vp.h = int(std::lround(float(drawW) / targetAspect));
    vp.x = 0;
    vp.y = (drawH - vp.h) / 2;
  }
  return vp;
}

bool mapWindowToLogical(int winX, int winY, int winW, int winH, int drawW, int drawH,
                        const ViewportRect& vp, float& outX, float& outY) {
  if (winW <= 0 || winH <= 0 || vp.w <= 0 || vp.h <= 0) return false;
  float dx = float(winX) * (float(drawW) / float(winW));
  float dy = float(winY) * (float(drawH) / float(winH));
  // GL viewport y=0 is bottom, SDL window y=0 is top
  float topY = float(drawH) - float(vp.y + vp.h);
  outX = ((dx - float(vp.x)) / float(vp.w)) * float(SCREEN_W);
  outY = ((dy - topY) / float(vp.h)) * float(SCREEN_H);
  return (outX >= 0.0f && outX <= float(SCREEN_W) && outY >= 0.0f && outY <= float(SCREEN_H));
}

bool isDirectionalButton(X55Button btn) {
  return btn == X55Button::UP || btn == X55Button::DOWN ||
         btn == X55Button::LEFT || btn == X55Button::RIGHT;
}

struct ControllerPool {
  std::vector<SDL_GameController*> controllers;
  std::vector<SDL_Joystick*> rawJoysticks;

  void scan() {
    for (auto* c : controllers) {
      if (c) SDL_GameControllerClose(c);
    }
    controllers.clear();
    for (auto* j : rawJoysticks) {
      if (j) SDL_JoystickClose(j);
    }
    rawJoysticks.clear();

    int n = SDL_NumJoysticks();
    for (int i = 0; i < n; ++i) {
      if (SDL_IsGameController(i)) {
        if (SDL_GameController* c = SDL_GameControllerOpen(i)) {
          controllers.push_back(c);
        }
      } else {
        if (SDL_Joystick* j = SDL_JoystickOpen(i)) {
          rawJoysticks.push_back(j);
        }
      }
    }
  }

  void closeAll() {
    for (auto* c : controllers) {
      if (c) SDL_GameControllerClose(c);
    }
    controllers.clear();
    for (auto* j : rawJoysticks) {
      if (j) SDL_JoystickClose(j);
    }
    rawJoysticks.clear();
  }

  void pollState(bool xboxLayout, bool out[int(X55Button::Count)]) const {
    for (int i = 0; i < int(X55Button::Count); ++i) out[i] = false;

    for (SDL_GameController* c : controllers) {
      if (!c || !SDL_GameControllerGetAttached(c)) continue;
      float axX = float(SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX)) / 32767.0f;
      float axY = float(SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY)) / 32767.0f;
      int l2 = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
      int r2 = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);

      if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_UP) || axY < -0.55f) {
        out[int(X55Button::UP)] = true;
      }
      if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || axY > 0.55f) {
        out[int(X55Button::DOWN)] = true;
      }
      if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || axX < -0.55f) {
        out[int(X55Button::LEFT)] = true;
      }
      if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || axX > 0.55f) {
        out[int(X55Button::RIGHT)] = true;
      }

      bool south = SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_A) != 0;
      bool east  = SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_B) != 0;
      bool west  = SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_X) != 0;
      bool north = SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_Y) != 0;

      if (!xboxLayout) {
        if (south) out[int(X55Button::A)] = true;
        if (east)  out[int(X55Button::B)] = true;
        if (west)  out[int(X55Button::X)] = true;
        if (north) out[int(X55Button::Y)] = true;
      } else {
        if (east)  out[int(X55Button::A)] = true;
        if (south) out[int(X55Button::B)] = true;
        if (north) out[int(X55Button::X)] = true;
        if (west)  out[int(X55Button::Y)] = true;
      }

      if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) {
        out[int(X55Button::L1)] = true;
      }
      if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) {
        out[int(X55Button::R1)] = true;
      }
      if (l2 > 14000) out[int(X55Button::L2)] = true;
      if (r2 > 14000) out[int(X55Button::R2)] = true;
      if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_BACK)) {
        out[int(X55Button::SELECT)] = true;
      }
      if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_START)) {
        out[int(X55Button::START)] = true;
      }
    }

    // Raw joystick fallback if device has no SDL_GameController mapping
    for (SDL_Joystick* j : rawJoysticks) {
      if (!j || !SDL_JoystickGetAttached(j)) continue;
      Uint8 hat = SDL_JoystickNumHats(j) > 0 ? SDL_JoystickGetHat(j, 0) : SDL_HAT_CENTERED;
      float axX = SDL_JoystickNumAxes(j) > 0 ? float(SDL_JoystickGetAxis(j, 0)) / 32767.0f : 0.0f;
      float axY = SDL_JoystickNumAxes(j) > 1 ? float(SDL_JoystickGetAxis(j, 1)) / 32767.0f : 0.0f;

      if ((hat & SDL_HAT_UP) || axY < -0.55f) out[int(X55Button::UP)] = true;
      if ((hat & SDL_HAT_DOWN) || axY > 0.55f) out[int(X55Button::DOWN)] = true;
      if ((hat & SDL_HAT_LEFT) || axX < -0.55f) out[int(X55Button::LEFT)] = true;
      if ((hat & SDL_HAT_RIGHT) || axX > 0.55f) out[int(X55Button::RIGHT)] = true;

      int nb = SDL_JoystickNumButtons(j);
      bool b0 = nb > 0 && SDL_JoystickGetButton(j, 0) != 0;
      bool b1 = nb > 1 && SDL_JoystickGetButton(j, 1) != 0;
      bool b2 = nb > 2 && SDL_JoystickGetButton(j, 2) != 0;
      bool b3 = nb > 3 && SDL_JoystickGetButton(j, 3) != 0;
      if (!xboxLayout) {
        if (b0) out[int(X55Button::A)] = true;
        if (b1) out[int(X55Button::B)] = true;
        if (b2) out[int(X55Button::X)] = true;
        if (b3) out[int(X55Button::Y)] = true;
      } else {
        if (b1) out[int(X55Button::A)] = true;
        if (b0) out[int(X55Button::B)] = true;
        if (b3) out[int(X55Button::X)] = true;
        if (b2) out[int(X55Button::Y)] = true;
      }
      if (nb > 4 && SDL_JoystickGetButton(j, 4)) out[int(X55Button::L1)] = true;
      if (nb > 5 && SDL_JoystickGetButton(j, 5)) out[int(X55Button::R1)] = true;
      if (nb > 6 && SDL_JoystickGetButton(j, 6)) out[int(X55Button::L2)] = true;
      if (nb > 7 && SDL_JoystickGetButton(j, 7)) out[int(X55Button::R2)] = true;
      if (nb > 8 && SDL_JoystickGetButton(j, 8)) out[int(X55Button::SELECT)] = true;
      if (nb > 9 && SDL_JoystickGetButton(j, 9)) out[int(X55Button::START)] = true;
    }
  }
};

} // namespace

int main(int argc, char* argv[]) {
  bool windowed = false;
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--windowed") == 0 || std::strcmp(argv[i], "-w") == 0) {
      windowed = true;
    }
  }

  std::string appDir = neon85::resolveAppDir(argc > 0 ? argv[0] : nullptr);
  neon85::ensureAppDirectories(appDir);

  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

  Uint32 sdlFlags = SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER |
                    SDL_INIT_JOYSTICK | SDL_INIT_TIMER;
  if (SDL_Init(sdlFlags) != 0) {
    std::fprintf(stderr, "[NEON85] SDL_Init failed: %s\n", SDL_GetError());
    return 1;
  }

  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

  Uint32 winFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI;
  if (windowed) {
    winFlags |= SDL_WINDOW_RESIZABLE;
  } else {
    winFlags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
  }

  SDL_Window* window = SDL_CreateWindow(
      "NEON85 — X55 Synthwave Clock",
      SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
      neon85::SCREEN_W, neon85::SCREEN_H, winFlags);
  if (!window) {
    std::fprintf(stderr, "[NEON85] SDL_CreateWindow failed: %s\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }

  SDL_GLContext glCtx = SDL_GL_CreateContext(window);
  if (!glCtx) {
    std::fprintf(stderr, "[NEON85] SDL_GL_CreateContext (GLES2) failed: %s\n", SDL_GetError());
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  SDL_GL_SetSwapInterval(1);
  SDL_ShowCursor(windowed ? SDL_ENABLE : SDL_DISABLE);

  NVGcontext* vg = nvgCreateGLES2(NVG_ANTIALIAS | NVG_STENCIL_STROKES);
  if (!vg) {
    std::fprintf(stderr, "[NEON85] nvgCreateGLES2 failed\n");
    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  neon85::GlEffects fx;
  if (!fx.init(vg, appDir)) {
    std::fprintf(stderr, "[NEON85] GlEffects initialization failed\n");
    nvgDeleteGLES2(vg);
    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  neon85::AppRuntime app;
  neon85::initAppRuntime(app, appDir);

  ControllerPool padPool;
  padPool.scan();

  int64_t heldSince[int(neon85::X55Button::Count)];
  int64_t lastFired[int(neon85::X55Button::Count)];
  for (int i = 0; i < int(neon85::X55Button::Count); ++i) {
    heldSince[i] = -1;
    lastFired[i] = -1;
  }
  constexpr int64_t kRepeatInitialMs = 320;
  constexpr int64_t kRepeatIntervalMs = 115;

  bool textInputEnabled = false;
  auto startTime = std::chrono::steady_clock::now();
  int64_t prevSteadyMs = 0;
  int64_t lastMouseMovedMs = -10000;

  bool running = true;
  while (running && !app.quitRequested) {
    auto frameStart = std::chrono::steady_clock::now();
    int64_t steadyMs = std::chrono::duration_cast<std::chrono::milliseconds>(frameStart - startTime).count();
    float dtSec = (prevSteadyMs == 0) ? 0.016f : float(steadyMs - prevSteadyMs) / 1000.0f;
    prevSteadyMs = steadyMs;
    dtSec = std::max(0.001f, std::min(0.05f, dtSec));

    int winW = neon85::SCREEN_W, winH = neon85::SCREEN_H;
    int drawW = neon85::SCREEN_W, drawH = neon85::SCREEN_H;
    SDL_GetWindowSize(window, &winW, &winH);
    SDL_GL_GetDrawableSize(window, &drawW, &drawH);
    ViewportRect vp = computeAspectViewport(drawW, drawH);

    // Sync SDL text input modal state
    bool wantTextInput = neon85::isTextInputActive(app);
    if (wantTextInput && !textInputEnabled) {
      SDL_StartTextInput();
      textInputEnabled = true;
    } else if (!wantTextInput && textInputEnabled) {
      SDL_StopTextInput();
      textInputEnabled = false;
    }

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_QUIT) {
        running = false;
        break;
      }

      if (ev.type == SDL_CONTROLLERDEVICEADDED || ev.type == SDL_CONTROLLERDEVICEREMOVED ||
          ev.type == SDL_JOYDEVICEADDED || ev.type == SDL_JOYDEVICEREMOVED) {
        padPool.scan();
        continue;
      }

      if (ev.type == SDL_MOUSEMOTION) {
        lastMouseMovedMs = steadyMs;
        if (!windowed) SDL_ShowCursor(SDL_ENABLE);
        float lx = 0.0f, ly = 0.0f;
        if (mapWindowToLogical(ev.motion.x, ev.motion.y, winW, winH, drawW, drawH, vp, lx, ly)) {
          neon85::handlePointerMove(app, lx, ly);
        }
        continue;
      }

      if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
        lastMouseMovedMs = steadyMs;
        float lx = 0.0f, ly = 0.0f;
        if (mapWindowToLogical(ev.button.x, ev.button.y, winW, winH, drawW, drawH, vp, lx, ly)) {
          neon85::handlePointerClick(app, lx, ly);
        }
        continue;
      }

      if (ev.type == SDL_MOUSEWHEEL) {
        neon85::handleMouseWheel(app, float(ev.wheel.y) * -28.0f);
        continue;
      }

      if (ev.type == SDL_TEXTINPUT && textInputEnabled) {
        neon85::handleTextInputChar(app, ev.text.text);
        continue;
      }

      if (ev.type == SDL_KEYDOWN) {
        SDL_Keycode sym = ev.key.keysym.sym;
        if (textInputEnabled) {
          if (sym == SDLK_BACKSPACE) {
            neon85::handleTextBackspace(app);
          } else if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) {
            neon85::handleTextSubmit(app);
          } else if (sym == SDLK_ESCAPE) {
            neon85::handleX55Button(app, neon85::X55Button::B);
          } else if (sym == SDLK_UP) {
            neon85::handleX55Button(app, neon85::X55Button::UP);
          } else if (sym == SDLK_DOWN) {
            neon85::handleX55Button(app, neon85::X55Button::DOWN);
          }
          continue;
        }

        if (ev.key.repeat != 0) {
          // Only allow repeat on directional arrows
          if (sym == SDLK_UP || sym == SDLK_w) neon85::handleX55Button(app, neon85::X55Button::UP);
          else if (sym == SDLK_DOWN || sym == SDLK_s) neon85::handleX55Button(app, neon85::X55Button::DOWN);
          else if (sym == SDLK_LEFT || sym == SDLK_a) neon85::handleX55Button(app, neon85::X55Button::LEFT);
          else if (sym == SDLK_RIGHT || sym == SDLK_d) neon85::handleX55Button(app, neon85::X55Button::RIGHT);
          continue;
        }

        if (sym == SDLK_UP || sym == SDLK_w) neon85::handleX55Button(app, neon85::X55Button::UP);
        else if (sym == SDLK_DOWN || sym == SDLK_s) neon85::handleX55Button(app, neon85::X55Button::DOWN);
        else if (sym == SDLK_LEFT || sym == SDLK_a) neon85::handleX55Button(app, neon85::X55Button::LEFT);
        else if (sym == SDLK_RIGHT || sym == SDLK_d) neon85::handleX55Button(app, neon85::X55Button::RIGHT);
        else if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER || sym == SDLK_SPACE) {
          neon85::handleX55Button(app, neon85::X55Button::A);
        } else if (sym == SDLK_ESCAPE || sym == SDLK_BACKSPACE) {
          neon85::handleX55Button(app, neon85::X55Button::B);
        } else if (sym == SDLK_x) neon85::handleX55Button(app, neon85::X55Button::X);
        else if (sym == SDLK_y) neon85::handleX55Button(app, neon85::X55Button::Y);
        else if (sym == SDLK_q || sym == SDLK_LEFTBRACKET) neon85::handleX55Button(app, neon85::X55Button::L1);
        else if (sym == SDLK_e || sym == SDLK_RIGHTBRACKET) neon85::handleX55Button(app, neon85::X55Button::R1);
        else if (sym == SDLK_1 || sym == SDLK_g) neon85::handleX55Button(app, neon85::X55Button::L2);
        else if (sym == SDLK_2 || sym == SDLK_c) neon85::handleX55Button(app, neon85::X55Button::R2);
        else if (sym == SDLK_TAB) neon85::handleX55Button(app, neon85::X55Button::SELECT);
        else if (sym == SDLK_m || sym == SDLK_F1) neon85::handleX55Button(app, neon85::X55Button::START);
        else if (sym == SDLK_h) neon85::toggleHiddenHud(app);
      }
    }

    if (!running || app.quitRequested) break;

    if (!windowed && (steadyMs - lastMouseMovedMs > 3000)) {
      SDL_ShowCursor(SDL_DISABLE);
    }

    // Poll hardware X55 controller buttons with directional hold-repeat
    bool padDown[int(neon85::X55Button::Count)]{};
    padPool.pollState(app.settings.xboxLayout, padDown);
    for (int i = 0; i < int(neon85::X55Button::Count); ++i) {
      auto btn = static_cast<neon85::X55Button>(i);
      if (!padDown[i]) {
        heldSince[i] = -1;
        lastFired[i] = -1;
        continue;
      }
      if (heldSince[i] < 0) {
        heldSince[i] = steadyMs;
        lastFired[i] = steadyMs;
        neon85::handleX55Button(app, btn);
      } else if (isDirectionalButton(btn)) {
        if ((steadyMs - heldSince[i]) >= kRepeatInitialMs &&
            (steadyMs - lastFired[i]) >= kRepeatIntervalMs) {
          lastFired[i] = steadyMs;
          neon85::handleX55Button(app, btn);
        }
      }
    }

    // Update simulation state
    neon85::updateAppRuntime(app, dtSec, steadyMs);

    // -------------------------------------------------------------------------
    // Two-pass GLES2 / NanoVG rendering pipeline
    // Pass 1: Animated Backdrop into 1280x720 FBO -> 320x180 Gaussian blur
    // Pass 2: UI Overlay & Frosted Panels into scene FBO -> Blit -> CRT Shader
    // -------------------------------------------------------------------------
    if (vp.w < drawW || vp.h < drawH) {
      nvgluBindFramebuffer(nullptr);
      glViewport(0, 0, drawW, drawH);
      glClearColor(0.008f, 0.016f, 0.063f, 1.0f);
      glClear(GL_COLOR_BUFFER_BIT);
    }

    fx.beginSceneCapture();
    nvgBeginFrame(vg, float(neon85::SCREEN_W), float(neon85::SCREEN_H), 1.0f);
    bool minimalMode = !app.weatherOpen && app.mode == neon85::AppMode::Clock &&
                       app.settings.clockStyle == neon85::ClockStyle::Minimal;
    app.backdrop.render(vg, fx, app.settings.backdropStyle, app.smoothTheme.current(),
                        app.settings.ecoMode, minimalMode, app.backdropTransitionSec, app.lastDtSec);
    fx.endSceneCapture(vg);

    // Update subtle frosted blur texture from backdrop-only scene (throttled in Eco mode)
    {
      static int64_t ecoLastBlurMs = -10000;
      static bool prevEcoMode = false;
      bool needBlurRefresh = !app.settings.ecoMode || !prevEcoMode ||
                             (steadyMs - ecoLastBlurMs >= 650) ||
                             (steadyMs - app.modeChangedMs < 400) ||
                             (steadyMs - app.weatherChangedMs < 400) ||
                             app.settingsOpen || app.guideOpen;
      if (needBlurRefresh) {
        fx.updateBlurTexture(1);
        ecoLastBlurMs = steadyMs;
        prevEcoMode = app.settings.ecoMode;
      }
    }

    // Render all UI layers into sceneFb_ (over the backdrop, using live blurred texture)
    fx.bindSceneForUiOverlay();
    nvgBeginFrame(vg, float(neon85::SCREEN_W), float(neon85::SCREEN_H), 1.0f);
    neon85::renderAppUi(vg, fx, app);
    nvgEndFrame(vg);

    // Blit final 1280x720 image to physical screen viewport
    fx.blitSceneToScreen(vp.x, vp.y, vp.w, vp.h);

    // Full-screen CRT scanline + elliptical vignette covering ALL UI, settings & modals
    if (app.settings.scanlines) {
      fx.drawCrtScanlinesOverlay(vp.x, vp.y, vp.w, vp.h);
    }

    SDL_GL_SwapWindow(window);

    // Genuine battery-saving pacing in Eco mode (~11 FPS) vs smooth ~60 FPS normal mode
    bool fastStopwatch = (app.mode == neon85::AppMode::Stopwatch && app.swRunning);
    int targetFrameMs = (app.settings.ecoMode && !fastStopwatch) ? 90 : 16;
    auto frameEnd = std::chrono::steady_clock::now();
    int elapsedMs = int(std::chrono::duration_cast<std::chrono::milliseconds>(frameEnd - frameStart).count());
    if (elapsedMs < targetFrameMs) {
      SDL_Delay(Uint32(targetFrameMs - elapsedMs));
    }
  }

  if (textInputEnabled) {
    SDL_StopTextInput();
  }
  app.audio.shutdown();
  padPool.closeAll();
  fx.shutdown();
  nvgDeleteGLES2(vg);
  SDL_GL_DeleteContext(glCtx);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
