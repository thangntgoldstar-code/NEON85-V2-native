#include "gl_effects.hpp"
#include "nanovg_gl.h"
#include "nanovg_gl_utils.h"

#include <cmath>
#include <cstdio>
#include <vector>
#include <unistd.h>

namespace neon85 {

namespace {

const char* kQuadVert = R"GLSL(
attribute vec2 aPos;
attribute vec2 aUv;
varying vec2 vUv;
void main() {
  vUv = aUv;
  gl_Position = vec4(aPos, 0.0, 1.0);
}
)GLSL";

const char* kBlitFrag = R"GLSL(
precision mediump float;
varying vec2 vUv;
uniform sampler2D uTex;
uniform float uAlpha;
uniform float uFlipY;
void main() {
  vec2 uv = vec2(vUv.x, mix(vUv.y, 1.0 - vUv.y, uFlipY));
  vec4 c = texture2D(uTex, uv);
  gl_FragColor = vec4(c.rgb, c.a * uAlpha);
}
)GLSL";

// 9-tap separable Gaussian blur with premultiplied-compatible output (alpha=1.0 for opaque backdrop blur)
const char* kBlurFrag = R"GLSL(
precision mediump float;
varying vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uStep;
uniform float uKeepAlpha;
void main() {
  vec4 sum = vec4(0.0);
  sum += texture2D(uTex, clamp(vUv - 4.0 * uStep, 0.002, 0.998)) * 0.051;
  sum += texture2D(uTex, clamp(vUv - 3.0 * uStep, 0.002, 0.998)) * 0.0918;
  sum += texture2D(uTex, clamp(vUv - 2.0 * uStep, 0.002, 0.998)) * 0.12245;
  sum += texture2D(uTex, clamp(vUv - 1.0 * uStep, 0.002, 0.998)) * 0.1531;
  sum += texture2D(uTex, clamp(vUv,                 0.002, 0.998)) * 0.1633;
  sum += texture2D(uTex, clamp(vUv + 1.0 * uStep, 0.002, 0.998)) * 0.1531;
  sum += texture2D(uTex, clamp(vUv + 2.0 * uStep, 0.002, 0.998)) * 0.12245;
  sum += texture2D(uTex, clamp(vUv + 3.0 * uStep, 0.002, 0.998)) * 0.0918;
  sum += texture2D(uTex, clamp(vUv + 4.0 * uStep, 0.002, 0.998)) * 0.051;
  float outA = mix(1.0, sum.a, uKeepAlpha);
  gl_FragColor = vec4(sum.rgb, outA);
}
)GLSL";

// Exact match for .crt-scanlines in index.css:
// 3px vertical period: 0-1px rgba(255,255,255,0.02), 1-2px transparent, 2-3px rgba(0,0,0,0.34)
// + radial-gradient(ellipse at center, transparent 58%, rgba(1, 3, 14, 0.42) 100%)
const char* kCrtFrag = R"GLSL(
precision mediump float;
varying vec2 vUv;
void main() {
  float y = mod(vUv.y * 720.0, 3.0);
  vec4 scan = vec4(0.0);
  if (y < 1.0) {
    scan = vec4(0.0, 0.0, 0.0, 0.34);
  } else if (y >= 2.0) {
    scan = vec4(1.0, 1.0, 1.0, 0.02);
  }

  vec2 d = (vUv - vec2(0.5)) * 2.0;
  float dist = length(d);
  float vigAlpha = clamp((dist - 0.58) / 0.42, 0.0, 1.0) * 0.42;
  vec4 vig = vec4(1.0 / 255.0, 3.0 / 255.0, 14.0 / 255.0, vigAlpha);

  // Combine scanline and vignette cleanly using premultiplied-over operator
  vec3 col = scan.rgb * scan.a * (1.0 - vig.a) + vig.rgb * vig.a;
  float a = scan.a + vig.a - scan.a * vig.a;
  gl_FragColor = vec4(col / max(a, 0.0001), a);
}
)GLSL";

// Seamless vertical reflection fade (zero horizontal scissor strips)
const char* kVertFadeFrag = R"GLSL(
precision mediump float;
varying vec2 vUv;
uniform sampler2D uTex;
uniform vec4 uRect;  // x=reflTop, y=reflH, z=midFrac, w=unused
uniform vec4 uFade;  // x=aTop, y=aMid, z=aBot, w=offsetY
uniform float uAlpha;
void main() {
  vec4 c = texture2D(uTex, vUv);
  if (c.a <= 0.001) discard;
  float scrY = (1.0 - vUv.y) * 720.0 - uFade.w;
  float topEdge = smoothstep(uRect.x - 1.5, uRect.x + 0.5, scrY);
  float frac = clamp((scrY - uRect.x) / max(1.0, uRect.y), 0.0, 1.0);
  float f1 = mix(uFade.x, uFade.y, clamp(frac / max(0.01, uRect.z), 0.0, 1.0));
  float f2 = mix(uFade.y, uFade.z, clamp((frac - uRect.z) / max(0.01, 1.0 - uRect.z), 0.0, 1.0));
  float a = mix(f1, f2, step(uRect.z, frac)) * topEdge * uAlpha;
  gl_FragColor = c * a;
}
)GLSL";

// Seamless horizontal second-sweep gradient over anti-aliased glyph mask (Crystal Glass)
const char* kHorizSweepFrag = R"GLSL(
precision mediump float;
varying vec2 vUv;
uniform sampler2D uTex;
uniform vec4 uRect; // x=startX, y=spanW, z=sweepFrac, w=offsetX
uniform vec4 uCol0; // white stop
uniform vec4 uCol1; // primary
uniform vec4 uCol2; // accent
uniform vec4 uCol3; // dim white stop
uniform float uAlpha;
void main() {
  vec4 mask = texture2D(uTex, vUv);
  if (mask.a <= 0.001) discard;
  float scrX = vUv.x * 1280.0 - uRect.w;
  float u = clamp((scrX - uRect.x) / max(1.0, uRect.y), 0.0, 1.0);
  float sweep = uRect.z;
  float midStop = sweep * 0.55;
  float featherEnd = min(1.0, sweep + 0.10);
  vec4 col = uCol3;
  if (u <= sweep) {
    if (midStop > 0.002 && u <= midStop) {
      col = mix(uCol0, uCol1, clamp(u / midStop, 0.0, 1.0));
    } else {
      col = mix(uCol1, uCol2, clamp((u - midStop) / max(0.002, sweep - midStop), 0.0, 1.0));
    }
  } else if (u <= featherEnd) {
    col = mix(uCol2, uCol3, clamp((u - sweep) / max(0.002, featherEnd - sweep), 0.0, 1.0));
  }
  float outA = mask.a * col.a * uAlpha;
  gl_FragColor = vec4(col.rgb * outA, outA);
}
)GLSL";

GLuint compileShader(GLenum type, const char* src) {
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char buf[512];
    glGetShaderInfoLog(s, sizeof(buf), nullptr, buf);
    std::fprintf(stderr, "[NEON85] Shader compile error: %s\n", buf);
    glDeleteShader(s);
    return 0;
  }
  return s;
}

GLuint linkProgram(const char* vSrc, const char* fSrc) {
  GLuint vs = compileShader(GL_VERTEX_SHADER, vSrc);
  GLuint fs = compileShader(GL_FRAGMENT_SHADER, fSrc);
  if (!vs || !fs) {
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return 0;
  }
  GLuint p = glCreateProgram();
  glAttachShader(p, vs);
  glAttachShader(p, fs);
  glBindAttribLocation(p, 0, "aPos");
  glBindAttribLocation(p, 1, "aUv");
  glLinkProgram(p);
  glDeleteShader(vs);
  glDeleteShader(fs);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char buf[512];
    glGetProgramInfoLog(p, sizeof(buf), nullptr, buf);
    std::fprintf(stderr, "[NEON85] Program link error: %s\n", buf);
    glDeleteProgram(p);
    return 0;
  }
  return p;
}

int loadFirstExistingFont(NVGcontext* vg, const char* name, const std::vector<std::string>& paths) {
  for (const auto& p : paths) {
    if (access(p.c_str(), R_OK) == 0) {
      int id = nvgCreateFont(vg, name, p.c_str());
      if (id >= 0) return id;
    }
  }
  return -1;
}

} // namespace

bool GlEffects::compileShaders() {
  progBlit_ = linkProgram(kQuadVert, kBlitFrag);
  progBlur_ = linkProgram(kQuadVert, kBlurFrag);
  progCrt_ = linkProgram(kQuadVert, kCrtFrag);
  progVertFade_ = linkProgram(kQuadVert, kVertFadeFrag);
  progHorizSweep_ = linkProgram(kQuadVert, kHorizSweepFrag);
  if (!progBlit_ || !progBlur_ || !progCrt_ || !progVertFade_ || !progHorizSweep_) return false;

  const float verts[] = {
      // pos      // uv
      -1.0f, -1.0f, 0.0f, 0.0f,
       1.0f, -1.0f, 1.0f, 0.0f,
      -1.0f,  1.0f, 0.0f, 1.0f,
       1.0f,  1.0f, 1.0f, 1.0f,
  };
  glGenBuffers(1, &quadVbo_);
  glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  return true;
}

bool GlEffects::init(NVGcontext* vg, const std::string& appDir) {
  vg_ = vg;
  if (!compileShaders()) return false;

  sceneFb_ = nvgluCreateFramebuffer(vg_, SCREEN_W, SCREEN_H, 0);
  blurFbA_ = nvgluCreateFramebuffer(vg_, 640, 360, 0);
  blurFbB_ = nvgluCreateFramebuffer(vg_, 640, 360, 0);
  auxFb_ = nvgluCreateFramebuffer(vg_, SCREEN_W / 2, SCREEN_H / 2, 0);
  maskFb_ = nvgluCreateFramebuffer(vg_, SCREEN_W, SCREEN_H, 0);
  if (!sceneFb_ || !blurFbA_ || !blurFbB_ || !auxFb_ || !maskFb_) {
    std::fprintf(stderr, "[NEON85] Failed to allocate GLES2 FBOs\n");
    return false;
  }

  const std::string fdir = appDir + "/fonts/";
  const std::vector<std::string> sysFallbacks = {
      fdir + "PlusJakartaSans-SemiBold.ttf",
      fdir + "PlusJakartaSans-Medium.ttf",
      fdir + "ChakraPetch-Medium.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      "/usr/share/fonts/TTF/DejaVuSans.ttf",
      "/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
  };

  auto withFallbacks = [&](std::vector<std::string> primary) {
    primary.insert(primary.end(), sysFallbacks.begin(), sysFallbacks.end());
    return primary;
  };

  fonts_.jakartaSemi = loadFirstExistingFont(vg_, "jakarta-semi", withFallbacks({
      fdir + "PlusJakartaSans-SemiBold.ttf",
      fdir + "PlusJakartaSans-Bold.ttf",
      fdir + "PlusJakartaSans-Medium.ttf",
  }));
  fonts_.jakartaMedium = loadFirstExistingFont(vg_, "jakarta-med", withFallbacks({
      fdir + "PlusJakartaSans-Medium.ttf",
      fdir + "PlusJakartaSans-Regular.ttf",
      fdir + "PlusJakartaSans-SemiBold.ttf",
  }));
  fonts_.chakraBold = loadFirstExistingFont(vg_, "chakra-bold", withFallbacks({
      fdir + "ChakraPetch-Bold.ttf",
      fdir + "ChakraPetch-SemiBold.ttf",
  }));
  fonts_.chakraSemi = loadFirstExistingFont(vg_, "chakra-semi", withFallbacks({
      fdir + "ChakraPetch-SemiBold.ttf",
      fdir + "ChakraPetch-Bold.ttf",
  }));
  fonts_.chakraMedium = loadFirstExistingFont(vg_, "chakra-med", withFallbacks({
      fdir + "ChakraPetch-Medium.ttf",
      fdir + "ChakraPetch-SemiBold.ttf",
  }));
  fonts_.orbitronBold = loadFirstExistingFont(vg_, "orbitron-bold", withFallbacks({
      fdir + "Orbitron-Bold.ttf",
      fdir + "Orbitron-ExtraBold.ttf",
  }));
  fonts_.orbitronExtra = loadFirstExistingFont(vg_, "orbitron-extra", withFallbacks({
      fdir + "Orbitron-ExtraBold.ttf",
      fdir + "Orbitron-Black.ttf",
      fdir + "Orbitron-Bold.ttf",
  }));
  fonts_.monoSemi = loadFirstExistingFont(vg_, "mono-semi", withFallbacks({
      fdir + "JetBrainsMono-SemiBold.ttf",
      fdir + "JetBrainsMono-Bold.ttf",
      fdir + "JetBrainsMono-Regular.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
  }));

  // Ensure Vietnamese Unicode glyphs fall back to Plus Jakarta Sans / DejaVu when display fonts lack diacritics
  int uiFallback = fonts_.jakartaSemi >= 0 ? fonts_.jakartaSemi : fonts_.chakraMedium;
  if (uiFallback >= 0) {
    if (fonts_.orbitronBold >= 0) nvgAddFallbackFontId(vg_, fonts_.orbitronBold, uiFallback);
    if (fonts_.orbitronExtra >= 0) nvgAddFallbackFontId(vg_, fonts_.orbitronExtra, uiFallback);
    if (fonts_.chakraBold >= 0) nvgAddFallbackFontId(vg_, fonts_.chakraBold, uiFallback);
    if (fonts_.chakraSemi >= 0) nvgAddFallbackFontId(vg_, fonts_.chakraSemi, uiFallback);
    if (fonts_.chakraMedium >= 0) nvgAddFallbackFontId(vg_, fonts_.chakraMedium, uiFallback);
    if (fonts_.monoSemi >= 0) nvgAddFallbackFontId(vg_, fonts_.monoSemi, uiFallback);
  }
  return true;
}

void GlEffects::shutdown() {
  if (sceneFb_) nvgluDeleteFramebuffer(sceneFb_), sceneFb_ = nullptr;
  if (blurFbA_) nvgluDeleteFramebuffer(blurFbA_), blurFbA_ = nullptr;
  if (blurFbB_) nvgluDeleteFramebuffer(blurFbB_), blurFbB_ = nullptr;
  if (auxFb_) nvgluDeleteFramebuffer(auxFb_), auxFb_ = nullptr;
  if (maskFb_) nvgluDeleteFramebuffer(maskFb_), maskFb_ = nullptr;
  if (quadVbo_) glDeleteBuffers(1, &quadVbo_), quadVbo_ = 0;
  if (progBlit_) glDeleteProgram(progBlit_), progBlit_ = 0;
  if (progBlur_) glDeleteProgram(progBlur_), progBlur_ = 0;
  if (progCrt_) glDeleteProgram(progCrt_), progCrt_ = 0;
  if (progVertFade_) glDeleteProgram(progVertFade_), progVertFade_ = 0;
  if (progHorizSweep_) glDeleteProgram(progHorizSweep_), progHorizSweep_ = 0;
}

int GlEffects::blurImageHandle() const {
  return blurFbB_ ? blurFbB_->image : -1;
}

void GlEffects::beginSceneCapture() {
  nvgluBindFramebuffer(sceneFb_);
  glViewport(0, 0, SCREEN_W, SCREEN_H);
  glClearColor(0.01f, 0.025f, 0.11f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

void GlEffects::endSceneCapture(NVGcontext* vg) {
  nvgEndFrame(vg);
  nvgluBindFramebuffer(nullptr);
}

void GlEffects::drawTexturedQuad(GLuint prog, GLuint tex, float uStepX, float uStepY,
                                 float keepAlpha, float flipY, float alpha) {
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_STENCIL_TEST);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_CULL_FACE);

  glUseProgram(prog);
  glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

  if (tex != 0) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    GLint locTex = glGetUniformLocation(prog, "uTex");
    if (locTex >= 0) glUniform1i(locTex, 0);
  }
  GLint locStep = glGetUniformLocation(prog, "uStep");
  if (locStep >= 0) glUniform2f(locStep, uStepX, uStepY);
  GLint locKeep = glGetUniformLocation(prog, "uKeepAlpha");
  if (locKeep >= 0) glUniform1f(locKeep, keepAlpha);
  GLint locFlip = glGetUniformLocation(prog, "uFlipY");
  if (locFlip >= 0) glUniform1f(locFlip, flipY);
  GLint locAlpha = glGetUniformLocation(prog, "uAlpha");
  if (locAlpha >= 0) glUniform1f(locAlpha, alpha);

  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

  glDisableVertexAttribArray(0);
  glDisableVertexAttribArray(1);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
}

void GlEffects::updateBlurTexture(int blurRadiusPasses) {
  if (!sceneFb_ || !blurFbA_ || !blurFbB_) return;
  glDisable(GL_BLEND);

  // Subtle 1/3 frosted glass blur at 640x360 so backdrop highlights show cleanly through
  nvgluBindFramebuffer(blurFbA_);
  glViewport(0, 0, 640, 360);
  drawTexturedQuad(progBlur_, sceneFb_->texture, 1.15f / 1280.0f, 0.0f, 0.0f, 0.0f, 1.0f);

  nvgluBindFramebuffer(blurFbB_);
  glViewport(0, 0, 640, 360);
  drawTexturedQuad(progBlur_, blurFbA_->texture, 0.0f, 1.15f / 360.0f, 0.0f, 0.0f, 1.0f);

  for (int i = 1; i < blurRadiusPasses; ++i) {
    float stepMul = 0.90f;
    nvgluBindFramebuffer(blurFbA_);
    drawTexturedQuad(progBlur_, blurFbB_->texture, stepMul / 640.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    nvgluBindFramebuffer(blurFbB_);
    drawTexturedQuad(progBlur_, blurFbA_->texture, 0.0f, stepMul / 360.0f, 0.0f, 0.0f, 1.0f);
  }

  nvgluBindFramebuffer(nullptr);
  glViewport(0, 0, SCREEN_W, SCREEN_H);
}

void GlEffects::bindSceneForUiOverlay() {
  if (!sceneFb_) return;
  nvgluBindFramebuffer(sceneFb_);
  glViewport(0, 0, SCREEN_W, SCREEN_H);
}

void GlEffects::blitSceneToScreen(int vx, int vy, int vw, int vh) {
  if (!sceneFb_) return;
  nvgluBindFramebuffer(nullptr);
  glViewport(vx, vy, vw, vh);
  glDisable(GL_BLEND);
  drawTexturedQuad(progBlit_, sceneFb_->texture, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
}

void GlEffects::beginAuxBlurCapture() {
  nvgluBindFramebuffer(auxFb_);
  glViewport(0, 0, SCREEN_W / 2, SCREEN_H / 2);
  glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

void GlEffects::endAuxBlurCaptureAndDraw(NVGcontext* vg, int passes, float alpha) {
  nvgEndFrame(vg);
  glDisable(GL_BLEND);

  // Ping-pong blur at 640x360 preserving alpha
  nvgluBindFramebuffer(blurFbA_);
  glViewport(0, 0, 640, 360);
  drawTexturedQuad(progBlur_, auxFb_->texture, 2.2f / 640.0f, 0.0f, 1.0f, 0.0f, 1.0f);

  nvgluBindFramebuffer(blurFbB_);
  drawTexturedQuad(progBlur_, blurFbA_->texture, 0.0f, 2.2f / 360.0f, 1.0f, 0.0f, 1.0f);

  for (int i = 1; i < passes; ++i) {
    float s = 2.6f + float(i) * 1.1f;
    nvgluBindFramebuffer(blurFbA_);
    drawTexturedQuad(progBlur_, blurFbB_->texture, s / 640.0f, 0.0f, 1.0f, 0.0f, 1.0f);
    nvgluBindFramebuffer(blurFbB_);
    drawTexturedQuad(progBlur_, blurFbA_->texture, 0.0f, s / 360.0f, 1.0f, 0.0f, 1.0f);
  }

  // Composite blurred soft clouds into active sceneFb
  nvgluBindFramebuffer(sceneFb_);
  glViewport(0, 0, SCREEN_W, SCREEN_H);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  drawTexturedQuad(progBlit_, blurFbB_->texture, 0.0f, 0.0f, 0.0f, 0.0f, alpha);
}

void GlEffects::beginMaskCapture(NVGcontext* vg) {
  if (!maskFb_ || !sceneFb_) return;
  nvgCurrentTransform(vg, maskXform_);
  nvgEndFrame(vg);

  nvgluBindFramebuffer(maskFb_);
  glViewport(0, 0, SCREEN_W, SCREEN_H);
  glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

  nvgBeginFrame(vg, float(SCREEN_W), float(SCREEN_H), 1.0f);
  nvgTransform(vg, maskXform_[0], maskXform_[1], maskXform_[2], maskXform_[3],
               maskXform_[4], maskXform_[5]);
}

void GlEffects::drawMaskCompositeQuad(GLuint prog, GLuint tex) {
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glDisableVertexAttribArray(0);
  glDisableVertexAttribArray(1);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  (void)prog;
  (void)tex;
}

void GlEffects::restoreUiFrameAfterMask(NVGcontext* vg, float containerAlpha, int activeSaves) {
  nvgBeginFrame(vg, float(SCREEN_W), float(SCREEN_H), 1.0f);
  nvgTransform(vg, maskXform_[0], maskXform_[1], maskXform_[2], maskXform_[3],
               maskXform_[4], maskXform_[5]);
  nvgGlobalAlpha(vg, containerAlpha);
  for (int s = 0; s < activeSaves; ++s) {
    nvgSave(vg);
  }
}

void GlEffects::endMaskVertFade(NVGcontext* vg, float reflTop, float reflH,
                                float aTop, float aMid, float aBot, float midFrac,
                                float containerAlpha, int activeSaves) {
  if (!maskFb_ || !sceneFb_) return;
  nvgEndFrame(vg);

  nvgluBindFramebuffer(sceneFb_);
  glViewport(0, 0, SCREEN_W, SCREEN_H);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_STENCIL_TEST);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_CULL_FACE);

  glUseProgram(progVertFade_);
  glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, maskFb_->texture);
  GLint locTex = glGetUniformLocation(progVertFade_, "uTex");
  if (locTex >= 0) glUniform1i(locTex, 0);
  GLint locRect = glGetUniformLocation(progVertFade_, "uRect");
  if (locRect >= 0) glUniform4f(locRect, reflTop, reflH, midFrac, 0.0f);
  GLint locFade = glGetUniformLocation(progVertFade_, "uFade");
  if (locFade >= 0) glUniform4f(locFade, aTop, aMid, aBot, maskXform_[5]);
  GLint locAlpha = glGetUniformLocation(progVertFade_, "uAlpha");
  if (locAlpha >= 0) glUniform1f(locAlpha, containerAlpha);

  drawMaskCompositeQuad(progVertFade_, maskFb_->texture);
  restoreUiFrameAfterMask(vg, containerAlpha, activeSaves);
}

void GlEffects::endMaskHorizSweep(NVGcontext* vg, float startX, float spanW, float sweepFrac,
                                  ColorRGBA colPrimary, ColorRGBA colAccent,
                                  float containerAlpha, int activeSaves) {
  if (!maskFb_ || !sceneFb_) return;
  nvgEndFrame(vg);

  nvgluBindFramebuffer(sceneFb_);
  glViewport(0, 0, SCREEN_W, SCREEN_H);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_STENCIL_TEST);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_CULL_FACE);

  glUseProgram(progHorizSweep_);
  glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, maskFb_->texture);
  GLint locTex = glGetUniformLocation(progHorizSweep_, "uTex");
  if (locTex >= 0) glUniform1i(locTex, 0);
  GLint locRect = glGetUniformLocation(progHorizSweep_, "uRect");
  if (locRect >= 0) glUniform4f(locRect, startX, spanW, sweepFrac, maskXform_[4]);
  GLint locC0 = glGetUniformLocation(progHorizSweep_, "uCol0");
  if (locC0 >= 0) glUniform4f(locC0, 1.0f, 1.0f, 1.0f, 0.95f);
  GLint locC1 = glGetUniformLocation(progHorizSweep_, "uCol1");
  if (locC1 >= 0) glUniform4f(locC1, colPrimary.r, colPrimary.g, colPrimary.b, 1.0f);
  GLint locC2 = glGetUniformLocation(progHorizSweep_, "uCol2");
  if (locC2 >= 0) glUniform4f(locC2, colAccent.r, colAccent.g, colAccent.b, 1.0f);
  GLint locC3 = glGetUniformLocation(progHorizSweep_, "uCol3");
  if (locC3 >= 0) glUniform4f(locC3, 1.0f, 1.0f, 1.0f, 0.52f);
  GLint locAlpha = glGetUniformLocation(progHorizSweep_, "uAlpha");
  if (locAlpha >= 0) glUniform1f(locAlpha, containerAlpha);

  drawMaskCompositeQuad(progHorizSweep_, maskFb_->texture);
  restoreUiFrameAfterMask(vg, containerAlpha, activeSaves);
}

void GlEffects::drawCrtScanlinesOverlay(int vx, int vy, int vw, int vh) {
  nvgluBindFramebuffer(nullptr);
  glViewport(vx, vy, vw, vh);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  drawTexturedQuad(progCrt_, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
}

void GlEffects::drawNeonGlowBox(NVGcontext* vg, float x, float y, float w, float h, float radius,
                                ColorRGBA glowColor, float spread, float baseAlpha) {
  if (glowColor.a <= 0.001f || spread <= 0.5f || baseAlpha <= 0.001f) return;
  NVGpaint p = nvgBoxGradient(
      vg, x, y, w, h, radius, spread,
      nvgRGBAf(glowColor.r, glowColor.g, glowColor.b, glowColor.a * baseAlpha),
      nvgRGBAf(glowColor.r, glowColor.g, glowColor.b, 0.0f));
  nvgBeginPath(vg);
  nvgRect(vg, x - spread, y - spread, w + spread * 2.0f, h + spread * 2.0f);
  nvgPathWinding(vg, NVG_SOLID);
  nvgFillPaint(vg, p);
  nvgFill(vg);
}

void GlEffects::drawFrostedPanel(NVGcontext* vg, float x, float y, float w, float h, float radius,
                                 ColorRGBA tintColor, ColorRGBA borderColor, float borderWidth,
                                 float topSheenAlpha, ColorRGBA shadowGlow, float shadowSpread,
                                 float shadowAlpha, float blurOpacity) {
  // Subtle ambient drop shadow
  if (shadowAlpha > 0.002f) {
    NVGpaint dropShadow = nvgBoxGradient(
        vg, x, y + 4.0f, w, h, radius, 20.0f,
        nvgRGBAf(0.008f, 0.02f, 0.082f, shadowAlpha),
        nvgRGBAf(0.008f, 0.02f, 0.082f, 0.0f));
    nvgBeginPath(vg);
    nvgRect(vg, x - 24.0f, y - 18.0f, w + 48.0f, h + 46.0f);
    nvgRoundedRect(vg, x, y, w, h, radius);
    nvgPathWinding(vg, NVG_HOLE);
    nvgFillPaint(vg, dropShadow);
    nvgFill(vg);
  }

  if (shadowGlow.a > 0.002f && shadowSpread > 0.5f) {
    drawNeonGlowBox(vg, x, y, w, h, radius, shadowGlow, shadowSpread, 0.65f);
  }

  // Frosted blurred backdrop texture sampled inside rounded rect
  if (blurFbB_ && blurFbB_->image >= 0 && blurOpacity > 0.002f) {
    NVGpaint blurPaint = nvgImagePattern(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H),
                                         0.0f, blurFbB_->image, blurOpacity);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, radius);
    nvgFillPaint(vg, blurPaint);
    nvgFill(vg);
  }

  // Semi-transparent glass tint (e.g. rgba(10,20,69,0.34) or rgba(8,17,61,0.48))
  nvgBeginPath(vg);
  nvgRoundedRect(vg, x, y, w, h, radius);
  nvgFillColor(vg, tintColor.toNvg());
  nvgFill(vg);

  // Subtle top specular highlight inset (inset 0 1px 0 rgba(255,255,255,0.09..0.24))
  if (topSheenAlpha > 0.001f) {
    nvgSave(vg);
    nvgIntersectScissor(vg, x, y, w, h);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 0.5f, y + 0.5f, w - 1.0f, h - 1.0f, std::max(0.0f, radius - 0.5f));
    nvgStrokeWidth(vg, 1.2f);
    nvgStrokeColor(vg, nvgRGBAf(1.0f, 1.0f, 1.0f, topSheenAlpha));
    nvgStroke(vg);
    nvgRestore(vg);
  }

  // Crisp perimeter border
  if (borderWidth > 0.05f && borderColor.a > 0.002f) {
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + borderWidth * 0.5f, y + borderWidth * 0.5f,
                   w - borderWidth, h - borderWidth, std::max(0.0f, radius - borderWidth * 0.5f));
    nvgStrokeWidth(vg, borderWidth);
    nvgStrokeColor(vg, borderColor.toNvg());
    nvgStroke(vg);
  }
}

void GlEffects::drawFocusOutline(NVGcontext* vg, float x, float y, float w, float h, float radius,
                                 float alpha, ColorRGBA col) {
  float off = 2.0f;
  nvgBeginPath(vg);
  nvgRoundedRect(vg, x - off, y - off, w + off * 2.0f, h + off * 2.0f, radius + off);
  nvgStrokeWidth(vg, 2.0f);
  nvgStrokeColor(vg, col.withAlpha(alpha).toNvg());
  nvgStroke(vg);
}

void GlEffects::drawGradientButton(NVGcontext* vg, float x, float y, float w, float h, float radius,
                                   ColorRGBA startCol, ColorRGBA endCol, ColorRGBA borderCol,
                                   float borderWidth, ColorRGBA glowCol, float glowSpread) {
  if (glowCol.a > 0.002f && glowSpread > 0.5f) {
    drawNeonGlowBox(vg, x, y, w, h, radius, glowCol, glowSpread, 0.85f);
  }
  if (blurFbB_ && blurFbB_->image >= 0) {
    NVGpaint blurPaint = nvgImagePattern(vg, 0.0f, 0.0f, float(SCREEN_W), float(SCREEN_H),
                                         0.0f, blurFbB_->image, 0.92f);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, radius);
    nvgFillPaint(vg, blurPaint);
    nvgFill(vg);
  }
  NVGpaint grad = nvgLinearGradient(vg, x, y, x + w, y + h, startCol.toNvg(), endCol.toNvg());
  nvgBeginPath(vg);
  nvgRoundedRect(vg, x, y, w, h, radius);
  nvgFillPaint(vg, grad);
  nvgFill(vg);

  if (borderWidth > 0.05f && borderCol.a > 0.002f) {
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + borderWidth * 0.5f, y + borderWidth * 0.5f,
                   w - borderWidth, h - borderWidth, std::max(0.0f, radius - borderWidth * 0.5f));
    nvgStrokeWidth(vg, borderWidth);
    nvgStrokeColor(vg, borderCol.toNvg());
    nvgStroke(vg);
  }
}

void GlEffects::drawGlowText(NVGcontext* vg, float x, float y, const char* text,
                             ColorRGBA textCol, ColorRGBA glowCol1, float blur1,
                             ColorRGBA glowCol2, float blur2) {
  if (glowCol2.a > 0.005f && blur2 > 0.5f) {
    nvgFontBlur(vg, blur2);
    nvgFillColor(vg, glowCol2.toNvg());
    nvgText(vg, x, y, text, nullptr);
  }
  if (glowCol1.a > 0.005f && blur1 > 0.5f) {
    nvgFontBlur(vg, blur1);
    nvgFillColor(vg, glowCol1.toNvg());
    nvgText(vg, x, y, text, nullptr);
  }
  nvgFontBlur(vg, 0.0f);
  nvgFillColor(vg, textCol.toNvg());
  nvgText(vg, x, y, text, nullptr);
}

} // namespace neon85
