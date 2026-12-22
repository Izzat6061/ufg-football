// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_shadows.hpp"
#include "mobile_runtime.hpp"
#include "systems/graphics/mobile_player_visual.hpp"
#include "onthepitch/mobilemarker.hpp"
#include "onthepitch/mobiletraining.hpp"
#include "onthepitch/mobileoffside.hpp"
#include <GLES3/gl3.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <SDL.h>
namespace ufg {
namespace {
GLuint program = 0, vao = 0, vbo = 0;
GLint projectionLocation = -1, viewLocation = -1;
GLuint Compile(GLenum type, const char* source) {
  GLuint shader = glCreateShader(type);
  glShaderSource(shader, 1, &source, nullptr);
  glCompileShader(shader);
  GLint ok = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    glDeleteShader(shader);
    return 0;
  }
  return shader;
}
bool Initialize() {
  const char* vs =
      "#version 300 es\nlayout(location=0)in vec3 position;layout(location=1)in vec2 corner;uniform mat4 projectionMatrix;uniform mat4 viewMatrix;out vec2 local;void main(){local=corner;gl_Position=projectionMatrix*viewMatrix*vec4(position,1.0);}";
  const char* fs =
      "#version 300 es\nprecision highp float;in vec2 local;out vec4 color;void main(){vec2 foot=(local-vec2(-0.55,0.0))*vec2(3.5,1.3);float contact=exp(-dot(foot,foot)*2.2)*0.42;float body=(1.0-smoothstep(0.35,1.0,length(local*vec2(1.0,1.25))))*0.10;float a=min(0.50,contact+body);if(a<0.003)discard;color=vec4(0.02,0.03,0.02,a);}";
  // 2027.16: denser contact shadows (players looked pasted on the turf): a dark core under the
  // feet (0.55) and a firmer body shadow along the sun (0.30), capped at 0.62 (was 0.34).
  // 2027.34: the sun shadow is now the player's real silhouette (planar pass in the renderer);
  // this blob stays as contact occlusion only: a soft core under the boots (0.42), a faint
  // halo (0.10).
  GLuint a = Compile(GL_VERTEX_SHADER, vs), b = Compile(GL_FRAGMENT_SHADER, fs);
  if (!a || !b) {
    if (a)
      glDeleteShader(a);
    if (b)
      glDeleteShader(b);
    return false;
  }
  program = glCreateProgram();
  glAttachShader(program, a);
  glAttachShader(program, b);
  glLinkProgram(program);
  glDeleteShader(a);
  glDeleteShader(b);
  GLint ok = 0;
  glGetProgramiv(program, GL_LINK_STATUS, &ok);
  if (!ok) {
    glDeleteProgram(program);
    program = 0;
    return false;
  }
  projectionLocation = glGetUniformLocation(program, "projectionMatrix");
  viewLocation = glGetUniformLocation(program, "viewMatrix");
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &vbo);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, 23 * 6 * 5 * sizeof(float), nullptr, GL_STREAM_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
                        reinterpret_cast<void*>(3 * sizeof(float)));
  glBindVertexArray(0);
  return true;
}
}
void DrawMobilePlayerShadows(const std::deque<blunted::VertexBufferQueueEntry>& players,
                             const blunted::Matrix4& projection, const blunted::Matrix4& view) {
  std::array<float, 23 * 6 * 5> vertices;
  size_t size = 0;
  constexpr float corners[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
  for (const auto& player : players) {
    if (!player.mobileSkinned || size + 30 > vertices.size())
      continue;
    // Contact light occlusion, not a selection ring. World-space scale stays
    // small and does not follow the camera; jumping players keep a ground shadow.
    const auto& p = player.position;
    for (int i = 0; i < 6; i++) {
      const float x = corners[i * 2], y = corners[i * 2 + 1];
      vertices[size++] =
          p.coords[0] + ufg::MobilePlayerShadowScale * (.324f + x * .6075f + y * .1334f);
      vertices[size++] =
          p.coords[1] + ufg::MobilePlayerShadowScale * (-.232f - x * .435f + y * .1863f);
      vertices[size++] = .012f;
      vertices[size++] = x;
      vertices[size++] = y;
    }
  }
  // 2026.21.3: ball ground shadow, offset along the sun like the players'
  // shadows; it widens and drifts as the ball rises and disappears above 4 m.
  const float bz = ufg::ballShownZ.load();
  if (bz >= 0.f && bz < 4.f && size + 30 <= vertices.size()) {
    // 2027.34: along the same ~47 degree sun as the players' planar shadows.
    const float cx = ufg::ballShownX.load() + .753f * bz, cy = ufg::ballShownY.load() - .548f * bz;
    const float r = .20f + .07f * bz;
    for (int i = 0; i < 6; i++) {
      const float x = corners[i * 2], y = corners[i * 2 + 1];
      vertices[size++] = cx + x * r;
      vertices[size++] = cy + y * r;
      vertices[size++] = .013f;
      // Map onto the round 'contact' core of the blob shader.
      vertices[size++] = -.55f + x * .343f;
      vertices[size++] = y * .923f;
    }
  }
  if (!size)
    return;
  if (!program && !Initialize()) {
    SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Player shadow shader unavailable");
    return;
  }
  glUseProgram(program);
  const auto p = projection.GetTransposed(), v = view.GetTransposed();
  glUniformMatrix4fv(projectionLocation, 1, GL_FALSE, p.elements);
  glUniformMatrix4fv(viewLocation, 1, GL_FALSE, v.elements);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferSubData(GL_ARRAY_BUFFER, 0, size * sizeof(float), vertices.data());
  glDrawArrays(GL_TRIANGLES, 0, size / 5);
  glBindVertexArray(0);
  glUseProgram(0);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
}

void DrawMobilePressureMarks(const std::deque<blunted::VertexBufferQueueEntry>& players,
                             const blunted::Matrix4& projection, const blunted::Matrix4& view,
                             unsigned int depthTexture) {
  if (!mobilePlaying.load())
    return;
  const int primary = markerPlayer.load(), helper = pressureHelper.load();
  if (primary < 0 && helper < 0)
    return;
  std::array<float, 96> vertices{};
  const size_t size = BuildMobileMarkerVertices(players, primary, helper, mobileDefending.load(),
                                                pressureMode.load(), markerStick.load(), vertices);
  if (!size)
    return;
  // Callers establish a render-pass boundary; restore its documented baseline.
  glActiveTexture(GL_TEXTURE7);
  static GLuint markerProgram = 0, markerVao = 0, markerVbo = 0;
  if (!markerProgram) {
    const char* vs =
        "#version 300 es\nlayout(location=0)in vec3 position;layout(location=1)in vec2 corner;layout(location=2)in vec3 tint;uniform mat4 projectionMatrix;uniform mat4 viewMatrix;out vec2 local;out vec3 shade;void main(){local=corner;shade=tint;gl_Position=projectionMatrix*viewMatrix*vec4(position,1.0);}";
    const char* fs =
        "#version 300 es\nprecision highp float;in vec2 local;in vec3 shade;uniform sampler2D sceneDepth;uniform bool useSceneDepth;out vec4 color;void main(){if(useSceneDepth){float z=texelFetch(sceneDepth,ivec2(gl_FragCoord.xy),0).r;if(gl_FragCoord.z>z+0.00003)discard;}float r=length(local);float ring=smoothstep(0.61,0.64,r)*(1.0-smoothstep(0.73,0.76,r));float arrow=(1.0-smoothstep(0.035,0.07,abs(abs(local.x)*0.65+local.y-0.92)))*step(0.0,local.y)*step(abs(local.x),0.3);float a=max(ring*0.78,arrow*0.94);if(a<0.01)discard;color=vec4(shade,a);}";
    GLuint a = Compile(GL_VERTEX_SHADER, vs), b = Compile(GL_FRAGMENT_SHADER, fs);
    if (a && b) {
      markerProgram = glCreateProgram();
      glAttachShader(markerProgram, a);
      glAttachShader(markerProgram, b);
      glLinkProgram(markerProgram);
      GLint ok;
      glGetProgramiv(markerProgram, GL_LINK_STATUS, &ok);
      if (!ok) {
        glDeleteProgram(markerProgram);
        markerProgram = 0;
      }
    }
    if (a)
      glDeleteShader(a);
    if (b)
      glDeleteShader(b);
    if (markerProgram) {
      glGenVertexArrays(1, &markerVao);
      glGenBuffers(1, &markerVbo);
      glBindVertexArray(markerVao);
      glBindBuffer(GL_ARRAY_BUFFER, markerVbo);
      glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), nullptr, GL_STREAM_DRAW);
      for (int n = 0; n < 3; n++) {
        glEnableVertexAttribArray(n);
        glVertexAttribPointer(n, n == 1 ? 2 : 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                              reinterpret_cast<void*>((n == 0   ? 0
                                                       : n == 1 ? 3
                                                                : 5) *
                                                      sizeof(float)));
      }
    }
  }
  if (markerProgram) {
    glUseProgram(markerProgram);
    const auto p = projection.GetTransposed(), v = view.GetTransposed();
    glUniformMatrix4fv(glGetUniformLocation(markerProgram, "projectionMatrix"), 1, GL_FALSE,
                       p.elements);
    glUniformMatrix4fv(glGetUniformLocation(markerProgram, "viewMatrix"), 1, GL_FALSE, v.elements);
    glUniform1i(glGetUniformLocation(markerProgram, "sceneDepth"), 7);
    glUniform1i(glGetUniformLocation(markerProgram, "useSceneDepth"), depthTexture ? 1 : 0);
    glBindTexture(GL_TEXTURE_2D, depthTexture);
    if (depthTexture)
      glDisable(GL_DEPTH_TEST);
    else
      glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(markerVao);
    glBindBuffer(GL_ARRAY_BUFFER, markerVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, size * sizeof(float), vertices.data());
    glDrawArrays(GL_TRIANGLES, 0, size / 8);
  }
  glUseProgram(0);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0);
  glDepthMask(GL_TRUE);
  glDepthFunc(GL_LESS);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);
}
}

namespace ufg {
// Translucent triangles (x, y, z, alpha per vertex) in one colour, depth-tested, no depth write.
static void DrawAlphaTriangles(const std::vector<float>& v, size_t n, float r, float g, float b,
                               const blunted::Matrix4& projection,
                               const blunted::Matrix4& view) {
  constexpr size_t kMaxFloats = 4 * 720;
  if (n > kMaxFloats)
    n = kMaxFloats;
  static GLuint lineProgram = 0, lineVao = 0, lineVbo = 0;
  static GLint tintLocation = -1;
  static bool failed = false;
  if (!lineProgram && !failed) {
    const char* vs =
        "#version 300 es\nlayout(location=0)in vec3 position;layout(location=1)in float alpha;uniform mat4 projectionMatrix;uniform mat4 viewMatrix;out float a;void main(){a=alpha;gl_Position=projectionMatrix*viewMatrix*vec4(position,1.0);}";
    const char* fs =
        "#version 300 es\nprecision mediump float;in float a;uniform vec3 tint;out vec4 color;void main(){color=vec4(tint,a);}";
    GLuint a = Compile(GL_VERTEX_SHADER, vs), b = Compile(GL_FRAGMENT_SHADER, fs);
    if (a && b) {
      lineProgram = glCreateProgram();
      glAttachShader(lineProgram, a);
      glAttachShader(lineProgram, b);
      glLinkProgram(lineProgram);
      GLint ok = 0;
      glGetProgramiv(lineProgram, GL_LINK_STATUS, &ok);
      if (!ok) {
        glDeleteProgram(lineProgram);
        lineProgram = 0;
      }
    }
    if (a)
      glDeleteShader(a);
    if (b)
      glDeleteShader(b);
    if (!lineProgram) {
      failed = true;
      return;
    }
    tintLocation = glGetUniformLocation(lineProgram, "tint");
    glGenVertexArrays(1, &lineVao);
    glGenBuffers(1, &lineVbo);
    glBindVertexArray(lineVao);
    glBindBuffer(GL_ARRAY_BUFFER, lineVbo);
    glBufferData(GL_ARRAY_BUFFER, kMaxFloats * sizeof(float), nullptr, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          reinterpret_cast<void*>(3 * sizeof(float)));
    glBindVertexArray(0);
  }
  if (!lineProgram || n == 0)
    return;
  glUseProgram(lineProgram);
  const auto p = projection.GetTransposed(), w = view.GetTransposed();
  glUniformMatrix4fv(glGetUniformLocation(lineProgram, "projectionMatrix"), 1, GL_FALSE, p.elements);
  glUniformMatrix4fv(glGetUniformLocation(lineProgram, "viewMatrix"), 1, GL_FALSE, w.elements);
  glUniform3f(tintLocation, r, g, b);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glBindVertexArray(lineVao);
  glBindBuffer(GL_ARRAY_BUFFER, lineVbo);
  glBufferSubData(GL_ARRAY_BUFFER, 0, n * sizeof(float), v.data());
  glDrawArrays(GL_TRIANGLES, 0, int(n / 4));
  glBindVertexArray(0);
  glUseProgram(0);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
}

// 2027.48 penalty / free-kick aim: while the finger is on the screen the shot's flight is drawn
// as a soft cyan "wave" - a ribbon with a faint curtain to the turf and pulses running to the
// goal - from the ball to the aimed point, bent by the curl, plus a ring on that point. It is
// the same flight the kick gets (training::SwipeShotVelocity / SwipeShotPath).
static bool DrawShotWave(const blunted::Matrix4& projection, const blunted::Matrix4& view) {
  if (!mobilePlaying.load() || setPieceAimKind.load() != 2 || !SetPieceAimLive() ||
      !training::gAimActive.load())
    return false;
  constexpr float kPitchHalfW = 55.f, kGoalHalfWidth = 3.7f, kGoalHeight = 2.5f;  // gamedefines
  const float bx = passLineFromX.load(), by = passLineFromY.load(), bz = .11f;
  const float goalX = bx >= 0.f ? kPitchHalfW : -kPitchHalfW;
  const bool penalty = training::gAimPenalty.load();
  const float power = training::gAimPower.load();
  const auto shot = training::SwipeShotVelocity(bx, by, bz, goalX, penalty, training::gAimX.load(),
                                                training::gAimY.load(), training::gAimCurve.load(),
                                                power, kGoalHalfWidth, kGoalHeight);
  std::array<float, 3 * training::kPathPoints> path{};
  training::SwipeShotPath(shot, bx, by, bz, path);
  static std::vector<float> v;
  v.assign(4 * 720, 0.f);
  size_t n = 0;
  auto put = [&](float x, float y, float z, float a) {
    if (n + 4 > v.size())
      return;
    v[n++] = x;
    v[n++] = y;
    v[n++] = z;
    v[n++] = a;
  };
  auto quad = [&](const float* a, const float* b, const float* c, const float* d) {
    put(a[0], a[1], a[2], a[3]);
    put(b[0], b[1], b[2], b[3]);
    put(c[0], c[1], c[2], c[3]);
    put(a[0], a[1], a[2], a[3]);
    put(c[0], c[1], c[2], c[3]);
    put(d[0], d[1], d[2], d[3]);
  };
  const float now = crowdTimeSeconds.load(), strength = .55f + .45f * power;
  constexpr int N = training::kPathPoints;
  for (int i = 0; i + 1 < N; ++i) {
    const float* p0 = &path[i * 3];
    const float* p1 = &path[(i + 1) * 3];
    float dx = p1[0] - p0[0], dy = p1[1] - p0[1];
    const float l = std::max(1e-3f, std::sqrt(dx * dx + dy * dy));
    const float nx = -dy / l * .16f, ny = dx / l * .16f;
    const float t0 = float(i) / (N - 1), t1 = float(i + 1) / (N - 1);
    auto glow = [&](float t) {
      const float phase = t * 2.5f - now * 1.4f;
      const float wave = .5f + .5f * std::cos(6.2831853f * (phase - std::floor(phase)));
      return strength * (.42f + .30f * wave) * std::min(1.f, t * 8.f + .15f);
    };
    const float a0 = glow(t0), a1 = glow(t1);
    const float r0[4] = {p0[0] + nx, p0[1] + ny, p0[2], a0}, l0[4] = {p0[0] - nx, p0[1] - ny, p0[2], a0};
    const float r1[4] = {p1[0] + nx, p1[1] + ny, p1[2], a1}, l1[4] = {p1[0] - nx, p1[1] - ny, p1[2], a1};
    quad(r0, l0, l1, r1);
    const float g0[4] = {p0[0], p0[1], .03f, 0.f}, h0[4] = {p0[0], p0[1], p0[2], a0 * .28f};
    const float g1[4] = {p1[0], p1[1], .03f, 0.f}, h1[4] = {p1[0], p1[1], p1[2], a1 * .28f};
    quad(g0, h0, h1, g1);
  }
  // Ring on the aimed point, standing in the goal plane.
  constexpr int kRing = 24;
  const float cy = shot.targetY, cz = shot.targetZ, gx = goalX - (goalX > 0.f ? .05f : -.05f);
  for (int i = 0; i < kRing; ++i) {
    const float a = 6.2831853f * i / kRing, b = 6.2831853f * (i + 1) / kRing;
    const float in = .26f, out = .36f, alpha = .8f * strength;
    const float A[4] = {gx, cy + std::cos(a) * in, cz + std::sin(a) * in, alpha};
    const float B[4] = {gx, cy + std::cos(a) * out, cz + std::sin(a) * out, alpha};
    const float C[4] = {gx, cy + std::cos(b) * out, cz + std::sin(b) * out, alpha};
    const float D[4] = {gx, cy + std::cos(b) * in, cz + std::sin(b) * in, alpha};
    quad(A, B, C, D);
  }
  DrawAlphaTriangles(v, n, .36f, .93f, 1.f, projection, view);
  return true;
}

// 2027.48 choosing the free-kick spot: a soft white ring on the turf round the ball, so the
// ball is easy to find from the high camera.
static bool DrawSpotRing(const blunted::Matrix4& projection, const blunted::Matrix4& view) {
  if (!training::gHideActors.load())
    return false;
  const float x = training::gSpotX.load(), y = training::gSpotY.load();
  static std::vector<float> v;
  v.assign(4 * 6 * 40, 0.f);
  size_t n = 0;
  auto put = [&](float px, float py, float a) {
    v[n++] = px;
    v[n++] = py;
    v[n++] = .03f;
    v[n++] = a;
  };
  constexpr int kRing = 40;
  for (int i = 0; i < kRing; ++i) {
    const float a = 6.2831853f * i / kRing, b = 6.2831853f * (i + 1) / kRing;
    const float in = .62f, out = .74f;
    put(x + std::cos(a) * in, y + std::sin(a) * in, .85f);
    put(x + std::cos(a) * out, y + std::sin(a) * out, .85f);
    put(x + std::cos(b) * out, y + std::sin(b) * out, .85f);
    put(x + std::cos(a) * in, y + std::sin(a) * in, .85f);
    put(x + std::cos(b) * out, y + std::sin(b) * out, .85f);
    put(x + std::cos(b) * in, y + std::sin(b) * in, .85f);
  }
  DrawAlphaTriangles(v, n, 1.f, 1.f, 1.f, projection, view);
  return true;
}

// 2027.52 offside replay, freeze frame on the pass: the defenders' line (white) and the
// attacker's line (red) painted on the turf from touchline to touchline, growing out from the
// attacker, with a light translucent band between them and a ring at the attacker's feet - the way a
// TV broadcast marks an offside. Drawn only on the frozen replay frame, never in live play.
static bool DrawOffsideFreeze(const blunted::Matrix4& projection, const blunted::Matrix4& view) {
  if (offside::replayStage.load() != 2)
    return false;
  const float reveal = offside::lineReveal.load();
  if (reveal <= 0.f)
    return true;
  constexpr float kHalfH = 36.f;  // gamedefines pitchHalfH
  const auto call = offside::Current();
  const float lx = call.lineX, ax = call.attackerX, ay = std::clamp(call.attackerY, -kHalfH, kHalfH);
  const float y0 = ay - (ay + kHalfH) * reveal, y1 = ay + (kHalfH - ay) * reveal;
  static std::vector<float> v;
  v.assign(4 * 720, 0.f);
  size_t n = 0;
  auto put = [&](float x, float y, float z, float a) {
    if (n + 4 > v.size())
      return;
    v[n++] = x;
    v[n++] = y;
    v[n++] = z;
    v[n++] = a;
  };
  auto strip = [&](float x0, float x1, float z, float a) {
    put(x0, y0, z, a);
    put(x1, y0, z, a);
    put(x1, y1, z, a);
    put(x0, y0, z, a);
    put(x1, y1, z, a);
    put(x0, y1, z, a);
  };
  // Light band between the lines (red over the grass turned brown).
  strip(std::min(lx, ax), std::max(lx, ax), .025f, .16f * reveal);
  DrawAlphaTriangles(v, n, .85f, .93f, 1.f, projection, view);
  // Attacker's line and a ring round his feet.
  n = 0;
  strip(ax - .06f, ax + .06f, .04f, .95f);
  constexpr int kRing = 32;
  for (int i = 0; i < kRing; ++i) {
    const float a = 6.2831853f * i / kRing, b = 6.2831853f * (i + 1) / kRing;
    const float in = .55f, out = .72f, alpha = .9f * reveal;
    put(ax + std::cos(a) * in, ay + std::sin(a) * in, .045f, alpha);
    put(ax + std::cos(a) * out, ay + std::sin(a) * out, .045f, alpha);
    put(ax + std::cos(b) * out, ay + std::sin(b) * out, .045f, alpha);
    put(ax + std::cos(a) * in, ay + std::sin(a) * in, .045f, alpha);
    put(ax + std::cos(b) * out, ay + std::sin(b) * out, .045f, alpha);
    put(ax + std::cos(b) * in, ay + std::sin(b) * in, .045f, alpha);
  }
  DrawAlphaTriangles(v, n, 1.f, .16f, .22f, projection, view);
  // Defenders' line.
  n = 0;
  strip(lx - .06f, lx + .06f, .05f, .95f);
  DrawAlphaTriangles(v, n, .92f, .98f, 1.f, projection, view);
  return true;
}

// 2027.56 the cannon: while he winds up, a thin golden line runs from the ball to the point he aims
// at, with a small mark in the goal; once the ball is struck it pulls a short white-hot streak.
// Two crossed ribbons each, so the line has a width from every camera.
static void DrawCannon(const blunted::Matrix4& projection, const blunted::Matrix4& view) {
  struct Seen {
    float x, y, z, t;
  };
  static std::array<Seen, 48> path{};
  static size_t head = 0, count = 0;
  const float now = crowdTimeSeconds.load(), struck = cannonStruck.load();
  const float bx = ballShownX.load(), by = ballShownY.load(), bz = ballShownZ.load();
  static std::vector<float> v;
  v.assign(4 * 6 * 160, 0.f);
  size_t n = 0;
  auto put = [&](const float* p) {
    if (n + 4 <= v.size())
      for (int i = 0; i < 4; ++i)
        v[n++] = p[i];
  };
  // a and b: x, y, z, alpha; wa, wb: half widths there
  auto beam = [&](const float* a, float wa, const float* b, float wb) {
    const float dx = b[0] - a[0], dy = b[1] - a[1], l = std::sqrt(dx * dx + dy * dy);
    if (l < 1e-3f)
      return;
    const float nx = -dy / l, ny = dx / l;
    for (int side = 0; side < 2; ++side) {
      const float ox = side ? 0.f : nx, oy = side ? 0.f : ny, oz = side ? 1.f : 0.f;
      const float p[4][4] = {{a[0] + ox * wa, a[1] + oy * wa, a[2] + oz * wa, a[3]},
                             {a[0] - ox * wa, a[1] - oy * wa, a[2] - oz * wa, a[3]},
                             {b[0] - ox * wb, b[1] - oy * wb, b[2] - oz * wb, b[3]},
                             {b[0] + ox * wb, b[1] + oy * wb, b[2] + oz * wb, b[3]}};
      put(p[0]), put(p[1]), put(p[2]), put(p[0]), put(p[2]), put(p[3]);
    }
  };
  if (now - cannonAimStamp.load() >= 0.f && now - cannonAimStamp.load() < .06f && bz > -.5f) {
    const float grown = std::clamp((now - cannonAimStart.load()) / .16f, .05f, 1.f);
    const float tx = cannonToX.load(), ty = cannonToY.load(), tz = cannonToZ.load();
    constexpr int kSteps = 24;
    const float rise = std::clamp(std::fabs(tx - bx) * .022f, .1f, .7f);
    auto at = [&](float t, float* p) {
      p[0] = bx + (tx - bx) * t;
      p[1] = by + (ty - by) * t;
      p[2] = bz + (tz - bz) * t + 4.f * rise * t * (1.f - t);
      const float phase = t * 2.2f - now * 3.2f, wave = phase - std::floor(phase);
      p[3] = (.34f + .5f * wave * wave) * std::min(1.f, t * 9.f);
    };
    for (int i = 0; i < kSteps; ++i) {
      float a[4], b[4];
      at(grown * i / kSteps, a);
      at(grown * (i + 1) / kSteps, b);
      beam(a, .035f, b, .035f);
    }
    if (grown >= 1.f) {
      constexpr int kRing = 20;
      const float gx = tx - (tx > 0.f ? .08f : -.08f), pulse = .24f + .03f * std::sin(now * 16.f);
      for (int i = 0; i < kRing; ++i) {
        const float a = 6.2831853f * i / kRing, b = 6.2831853f * (i + 1) / kRing;
        const float in = pulse - .045f, out = pulse + .045f;
        const float p[4][4] = {{gx, ty + std::cos(a) * in, tz + std::sin(a) * in, .9f},
                               {gx, ty + std::cos(a) * out, tz + std::sin(a) * out, .9f},
                               {gx, ty + std::cos(b) * out, tz + std::sin(b) * out, .9f},
                               {gx, ty + std::cos(b) * in, tz + std::sin(b) * in, .9f}};
        put(p[0]), put(p[1]), put(p[2]), put(p[0]), put(p[2]), put(p[3]);
      }
    }
    DrawAlphaTriangles(v, n, 1.f, .80f, .30f, projection, view);
    n = 0;
  }
  const float age = now - struck;
  if (age < 0.f || age > 1.6f) {
    count = 0;
    return;
  }
  const Seen& last = path[(head + path.size() - 1) % path.size()];
  if (!count || now - last.t > .008f) {
    path[head] = {bx, by, bz, now};
    head = (head + 1) % path.size();
    count = std::min(count + 1, path.size());
  }
  constexpr float kLives = .26f;  // seconds of flight the streak is long
  const float fade = 1.f - std::clamp((age - 1.1f) / .5f, 0.f, 1.f);
  for (size_t i = 0; i + 1 < count; ++i) {
    const Seen& a = path[(head + path.size() - 1 - i) % path.size()];
    const Seen& b = path[(head + path.size() - 2 - i) % path.size()];
    const float ka = 1.f - (now - a.t) / kLives, kb = 1.f - (now - b.t) / kLives;
    const float step = std::hypot(a.x - b.x, a.y - b.y), dt = a.t - b.t;
    if (kb <= 0.f || dt <= 0.f || step > 9.f)
      break;
    const float speed = std::clamp((step / dt - 11.f) / 12.f, 0.f, 1.f);
    const float p[4] = {a.x, a.y, a.z, .46f * ka * ka * fade * speed};
    const float q[4] = {b.x, b.y, b.z, .46f * kb * kb * fade * speed};
    beam(p, .10f * ka, q, .10f * kb);
  }
  if (n)
    DrawAlphaTriangles(v, n, 1.f, .95f, .84f, projection, view);
}

void DrawMobilePassLine(const blunted::Matrix4& projection, const blunted::Matrix4& view) {
  DrawCannon(projection, view);
  if (DrawOffsideFreeze(projection, view))
    return;
  if (DrawSpotRing(projection, view) || DrawShotWave(projection, view))
    return;
  const float start = passLineStart.load(), now = crowdTimeSeconds.load();
  const float age = now - start;
  if (!mobilePlaying.load() || start < -5.f || age < 0.f || age > .75f)
    return;
  const float fx = passLineFromX.load(), fy = passLineFromY.load(), tx = passLineToX.load(),
              ty = passLineToY.load();
  float dx = tx - fx, dy = ty - fy;
  const float length = std::sqrt(dx * dx + dy * dy);
  if (length < 2.f)
    return;
  dx /= length;
  dy /= length;
  const float nx = -dy, ny = dx, half = .07f, fade = 1.f - age / .75f;
  // 2027.33: an aimed corner / wide free kick shows its lofted flight as a translucent cyan
  // arc (ribbon + faint curtain to the turf, pulses running towards the target) and a ring
  // where it lands, like the set-piece guide of the big console games. Passes keep the white
  // strip with an arrowhead.
  // 2027.52: only the corner guide is an arc. A pass played from a free kick (aim kind 2) drew
  // the cyan set-piece "wave" too; passes always get the white arrow.
  const bool arc = SetPieceAimLive() && setPieceAimKind.load() == 1;
  // (2027.52: the live red offside line is gone - the replay freeze frame marks offside.)
  const bool isOffsideLine = false;
  // Vertex layout: x, y, z, alpha.
  static std::vector<float> v;
  constexpr size_t kMaxFloats = 4 * 720;  // arc 360 + ring 336 vertices
  v.assign(kMaxFloats, 0.f);
  size_t n = 0;
  auto put3 = [&](float x, float y, float z, float a) {
    if (n + 4 > kMaxFloats)
      return;
    v[n++] = x;
    v[n++] = y;
    v[n++] = z;
    v[n++] = arc ? a : a * fade;
  };
  auto put = [&](float x, float y, float a) { put3(x, y, .03f, a); };
  auto quad = [&](float ax, float ay, float az, float aa, float bx, float by, float bz, float ba,
                  float cx, float cy, float cz, float ca, float ex, float ey, float ez,
                  float ea) {  // a-b-c-e around the quad
    put3(ax, ay, az, aa);
    put3(bx, by, bz, ba);
    put3(cx, cy, cz, ca);
    put3(ax, ay, az, aa);
    put3(cx, cy, cz, ca);
    put3(ex, ey, ez, ea);
  };
  if (arc) {
    constexpr int kSegments = 30;
    const float apex = std::clamp(length * .17f, 2.4f, 7.5f), ribbon = .22f;
    auto height = [&](float t) { return .12f + 4.f * apex * t * (1.f - t); };
    auto glow = [&](float t) {  // pulses running from the ball to the target
      const float phase = t * 3.f - now * 1.6f;
      const float wave = .5f + .5f * std::cos(6.2831853f * (phase - std::floor(phase)));
      return (.30f + .40f * wave) * std::min(1.f, t * 6.f + .2f);
    };
    for (int i = 0; i < kSegments; ++i) {
      const float t0 = float(i) / kSegments, t1 = float(i + 1) / kSegments;
      const float x0 = fx + (tx - fx) * t0, y0 = fy + (ty - fy) * t0, z0 = height(t0);
      const float x1 = fx + (tx - fx) * t1, y1 = fy + (ty - fy) * t1, z1 = height(t1);
      const float a0 = glow(t0), a1 = glow(t1);
      quad(x0 + nx * ribbon, y0 + ny * ribbon, z0, a0, x0 - nx * ribbon, y0 - ny * ribbon, z0, a0,
           x1 - nx * ribbon, y1 - ny * ribbon, z1, a1, x1 + nx * ribbon, y1 + ny * ribbon, z1, a1);
      quad(x0, y0, .03f, 0.f, x0, y0, z0, a0 * .32f, x1, y1, z1, a1 * .32f, x1, y1, .03f, 0.f);
    }
    constexpr int kRing = 28;
    for (int i = 0; i < kRing; ++i) {
      const float a = 6.2831853f * i / kRing, b = 6.2831853f * (i + 1) / kRing;
      const float r0 = .85f, r1 = 1.15f;
      quad(tx + std::cos(a) * r0, ty + std::sin(a) * r0, .04f, .75f, tx + std::cos(a) * r1,
           ty + std::sin(a) * r1, .04f, .75f, tx + std::cos(b) * r1, ty + std::sin(b) * r1, .04f,
           .75f, tx + std::cos(b) * r0, ty + std::sin(b) * r0, .04f, .75f);
      quad(tx, ty, .04f, .22f, tx + std::cos(a) * r0, ty + std::sin(a) * r0, .04f, .22f,
           tx + std::cos(b) * r0, ty + std::sin(b) * r0, .04f, .22f, tx, ty, .04f, .22f);
    }
  } else if (isOffsideLine) {
    // Crisp broadcast VAR offside line: uniform width, no arrowhead, full touchline-to-touchline.
    const float oh = 0.11f;
    quad(fx + nx * oh, fy + ny * oh, .05f, .92f,
         fx - nx * oh, fy - ny * oh, .05f, .92f,
         tx - nx * oh, ty - ny * oh, .05f, .92f,
         tx + nx * oh, ty + ny * oh, .05f, .92f);
  } else {
    // Strip from 1 m ahead of the passer to the target, then an arrowhead.
    const float sx = fx + dx * 1.f, sy = fy + dy * 1.f, ex = tx - dx * .9f, ey = ty - dy * .9f;
    put(sx + nx * half, sy + ny * half, .10f);
    put(sx - nx * half, sy - ny * half, .10f);
    put(ex + nx * half, ey + ny * half, .85f);
    put(sx - nx * half, sy - ny * half, .10f);
    put(ex - nx * half, ey - ny * half, .85f);
    put(ex + nx * half, ey + ny * half, .85f);
    put(ex + nx * .38f, ey + ny * .38f, .9f);
    put(ex - nx * .38f, ey - ny * .38f, .9f);
    put(tx, ty, .9f);
  }
  const float red = arc ? .30f : 1.f, green = arc ? .92f : isOffsideLine ? .16f : 1.f,
              blue = arc ? 1.f : isOffsideLine ? .24f : 1.f;
  DrawAlphaTriangles(v, n, red, green, blue, projection, view);
}
}  // namespace ufg
