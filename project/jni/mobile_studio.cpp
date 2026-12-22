// UFG_MODIFIED_NOTICE: UFG Football 2027 film studio (PC preview), 2026-12-22.
#include "mobile_studio.hpp"
#if UFG_STUDIO_BUILD
#include "mobile_runtime.hpp"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <vector>
namespace ufg::studio {
namespace {
using blunted::Matrix4;
constexpr int kLights = 4, kBloom = 6;
int Whole(const char* name, int otherwise) {
  const char* v = std::getenv(name);
  return v ? std::atoi(v) : otherwise;
}
float Real(const char* name, float otherwise) {
  const char* v = std::getenv(name);
  return v ? float(std::atof(v)) : otherwise;
}
std::string Directory() {
  const char* v = std::getenv("UFG_FILM_STUDIO");
  return v ? v : "";
}
const int shadowSize = Whole("UFG_STUDIO_SHADOW", 2048);
const float scaleOfPicture = Real("UFG_STUDIO_SCALE", .8f);
struct Program {
  GLuint id = 0;
  std::map<std::string, GLint> places;
  GLint operator[](const std::string& name) {
    auto found = places.find(name);
    if (found == places.end())
      found = places.emplace(name, glGetUniformLocation(id, name.c_str())).first;
    return found->second;
  }
};
std::string Text(const std::string& file) {
  std::ifstream in(Directory() + "/" + file);
  std::stringstream all;
  all << in.rdbuf();
  if (!in) {
    SDL_Log("[studio] cannot read %s", file.c_str());
    std::exit(3);
  }
  return all.str();
}
GLuint Stage(GLenum type, const std::string& source, const std::string& name) {
  const GLuint shader = glCreateShader(type);
  const std::string whole = "#version 320 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
      "precision highp sampler2DArray;\nprecision highp sampler2DArrayShadow;\n" + source;
  const char* text = whole.c_str();
  glShaderSource(shader, 1, &text, nullptr);
  glCompileShader(shader);
  GLint ok = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[4000];
    glGetShaderInfoLog(shader, sizeof log, nullptr, log);
    SDL_Log("[studio] %s: %s", name.c_str(), log);
    std::exit(3);
  }
  return shader;
}
const char* const kScreen =
    "out vec2 uv;void main(){vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));"
    "uv=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);}";
Program Build(const std::string& vertex, const std::string& fragment, const std::string& name) {
  Program p;
  p.id = glCreateProgram();
  const GLuint a = Stage(GL_VERTEX_SHADER, vertex, name), b = Stage(GL_FRAGMENT_SHADER, fragment, name);
  glAttachShader(p.id, a);
  glAttachShader(p.id, b);
  glLinkProgram(p.id);
  glDeleteShader(a);
  glDeleteShader(b);
  GLint ok = 0;
  glGetProgramiv(p.id, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[4000];
    glGetProgramInfoLog(p.id, sizeof log, nullptr, log);
    SDL_Log("[studio] %s: %s", name.c_str(), log);
    std::exit(3);
  }
  return p;
}
Program Screen(const std::string& file) { return Build(kScreen, Text(file), file); }
GLuint Picture(GLenum format, int w, int h, GLenum filter, int levels = 1) {
  GLuint t = 0;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glTexStorage2D(GL_TEXTURE_2D, levels, format, w, h);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return t;
}
GLuint Target(std::initializer_list<GLuint> colours, GLuint depth = 0) {
  GLuint f = 0;
  glGenFramebuffers(1, &f);
  glBindFramebuffer(GL_FRAMEBUFFER, f);
  std::vector<GLenum> places;
  for (GLuint c : colours) {
    places.push_back(GL_COLOR_ATTACHMENT0 + GLenum(places.size()));
    glFramebufferTexture2D(GL_FRAMEBUFFER, places.back(), GL_TEXTURE_2D, c, 0);
  }
  if (depth)
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
  glDrawBuffers(GLsizei(places.size()), places.data());
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
    SDL_Log("[studio] a target is not complete");
    std::exit(3);
  }
  return f;
}
struct {
  bool ready = false;
  int outW = 0, outH = 0, w = 0, h = 0;
  GLuint empty = 0;
  GLuint base = 0, albedo = 0, normal = 0, depth = 0, lit = 0, sum = 0, tiles = 0, spread = 0, soft = 0;
  GLuint surface = 0, light = 0, air = 0, add = 0, tile = 0, wide = 0, blur = 0;
  GLuint shadow = 0, shadowTarget = 0, near = 0, far = 0, grass = 0;
  GLuint bloom[kBloom] = {}, bloomTarget[kBloom] = {}, up[kBloom] = {}, upTarget[kBloom] = {};
  int bloomW[kBloom] = {}, bloomH[kBloom] = {};
  Program caster, lighting, tileMax, tileWide, focus, gather, down, rise, develop;
  // the frame
  Matrix4 view, projection;
  float zNear = .3f, zFar = 260, tanX = 1, tanY = 1, jitterX = 0, jitterY = 0;
  Lens lens;
  int picture = 0, frame = -1, shot = -1, taken = 0;
  bool finished = false, drawing = false;
} st;
std::mutex lensLock;
std::vector<Lens> lenses;
Caster casterPlaces;
bool castersNow = false;

// UFG_STUDIO_PROFILE: how long each part of a picture takes (it waits for the renderer every time).
void Mark(const char* what) {
  static const bool on = std::getenv("UFG_STUDIO_PROFILE") != nullptr;
  if (!on)
    return;
  static std::map<std::string, double> sum;
  static Uint64 before = SDL_GetPerformanceCounter();
  static int pictures = 0;
  glFinish();
  const Uint64 now = SDL_GetPerformanceCounter();
  sum[what] += double(now - before) / SDL_GetPerformanceFrequency();
  before = now;
  if (std::string(what) == "rest" && ++pictures % 20 == 0)
    for (auto& [name, seconds] : sum)
      SDL_Log("[studio] %-8s %.0f ms", name.c_str(), seconds * 1000. / pictures);
}
// A square of 40 cm of turf from above: the height of the grass (0..1) and the shade of each blade.
GLuint MakeGrass() {
  constexpr int n = 1024;
  std::vector<float> height(n * n, 0.f), tone(n * n, .5f);
  std::mt19937 dice(7);
  std::uniform_real_distribution<float> any(0, 1);
  for (int blade = 0; blade < 15000; blade++) {
    const float x = any(dice) * n, y = any(dice) * n, tall = .52f + .48f * any(dice), own = any(dice);
    const float turn = any(dice) * 6.283f, lean = 9.f + 20.f * any(dice);  // of its top, in texels
    const float wide = 3.6f + 2.6f * any(dice);                              // 1024 texels = 400 mm
    const float dx = std::cos(turn), dy = std::sin(turn);
    for (float s = 0; s <= 1.f; s += .06f) {
      const float cx = x + dx * lean * s * s, cy = y + dy * lean * s * s, r = wide * (1.f - .80f * s);
      const int reach = int(r) + 1;
      for (int j = -reach; j <= reach; j++)
        for (int i = -reach; i <= reach; i++) {
          // a blade is flat: thin along its lean
          const float a = i * dx + j * dy, b = -i * dy + j * dx;
          const float d = std::sqrt(a * a * 2.6f + b * b) / std::max(r, .8f);
          if (d > 1.f)
            continue;
          const int px = (int(cx) + i + 4 * n) % n, py = (int(cy) + j + 4 * n) % n;
          const float z = tall * (.12f + .88f * s) * (1.f - .10f * d);
          if (z > height[py * n + px])
            height[py * n + px] = z, tone[py * n + px] = own;
        }
    }
  }
  std::vector<unsigned char> bytes(size_t(n) * n * 2);
  for (int i = 0; i < n * n; i++) {
    bytes[i * 2] = (unsigned char)std::lround(std::clamp(height[i], 0.f, 1.f) * 255);
    bytes[i * 2 + 1] = (unsigned char)std::lround(tone[i] * 255);
  }
  GLuint t = 0;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexStorage2D(GL_TEXTURE_2D, 11, GL_RG8, n, n);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, n, n, GL_RG, GL_UNSIGNED_BYTE, bytes.data());
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  return t;
}
void Prepare() {
  GLint port[4];
  glGetIntegerv(GL_VIEWPORT, port);
  st.outW = port[2];
  st.outH = port[3];
  st.w = int(std::lround(st.outW * scaleOfPicture));
  st.h = int(std::lround(st.outH * scaleOfPicture));
  SDL_Log("[studio] %dx%d from %d pictures of %dx%d", st.outW, st.outH, Subframes(), st.w, st.h);
  glGenVertexArrays(1, &st.empty);
  st.base = Picture(GL_RGBA16F, st.w, st.h, GL_NEAREST);
  st.albedo = Picture(GL_RGBA16F, st.w, st.h, GL_NEAREST);
  st.normal = Picture(GL_RGBA16F, st.w, st.h, GL_NEAREST);
  st.depth = Picture(GL_DEPTH_COMPONENT32F, st.w, st.h, GL_NEAREST);
  st.lit = Picture(GL_RGBA16F, st.w, st.h, GL_NEAREST);
  st.soft = Picture(GL_RGBA16F, st.w, st.h, GL_NEAREST);
  st.sum = Picture(GL_RGBA16F, st.outW, st.outH, GL_LINEAR);
  st.tiles = Picture(GL_RG16F, (st.w + 15) / 16, (st.h + 15) / 16, GL_NEAREST);
  st.spread = Picture(GL_RG16F, (st.w + 15) / 16, (st.h + 15) / 16, GL_NEAREST);
  st.surface = Target({st.base, st.albedo, st.normal}, st.depth);
  st.light = Target({st.lit});
  st.air = Target({st.lit}, st.depth);
  st.blur = Target({st.soft});
  st.add = Target({st.sum});
  st.tile = Target({st.tiles});
  st.wide = Target({st.spread});
  for (int i = 0; i < kBloom; i++) {
    st.bloomW[i] = std::max(2, st.outW >> (i + 1));
    st.bloomH[i] = std::max(2, st.outH >> (i + 1));
    st.bloom[i] = Picture(GL_RGBA16F, st.bloomW[i], st.bloomH[i], GL_LINEAR);
    st.up[i] = Picture(GL_RGBA16F, st.bloomW[i], st.bloomH[i], GL_LINEAR);
    st.bloomTarget[i] = Target({st.bloom[i]});
    st.upTarget[i] = Target({st.up[i]});
  }
  glGenTextures(1, &st.shadow);
  glBindTexture(GL_TEXTURE_2D_ARRAY, st.shadow);
  glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_DEPTH_COMPONENT32F, shadowSize, shadowSize, kLights);
  glGenFramebuffers(1, &st.shadowTarget);
  glGenSamplers(1, &st.near);
  glGenSamplers(1, &st.far);
  for (GLuint s : {st.near, st.far}) {
    const bool compare = s == st.near;
    glSamplerParameteri(s, GL_TEXTURE_MIN_FILTER, compare ? GL_LINEAR : GL_NEAREST);
    glSamplerParameteri(s, GL_TEXTURE_MAG_FILTER, compare ? GL_LINEAR : GL_NEAREST);
    glSamplerParameteri(s, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(s, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (compare) {
      glSamplerParameteri(s, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
      glSamplerParameteri(s, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    }
  }
  st.grass = MakeGrass();
  st.caster = Build(
      "layout(location=0) in vec4 position;layout(location=3) in vec3 tangent;layout(location=4) in vec3 bitangent;"
      "uniform mat4 lightMatrix,modelMatrix;uniform vec3 skinColumns[52];"
      "void main(){vec3 p=vec3(0.0);for(int b=0;b<3;b++){float w=bitangent[b];if(w<=0.0)continue;"
      "if(w>1.5)w-=2.0*floor(w*.5);int j=int(tangent[b]+.5)*4;"
      "p+=(mat3(skinColumns[j],skinColumns[j+1],skinColumns[j+2])*position.xyz+skinColumns[j+3])*w;}"
      "gl_Position=lightMatrix*(modelMatrix*vec4(p,1.0));}",
      "void main(){}", "caster");
  st.lighting = Screen("light.frag");
  st.tileMax = Screen("tiles.frag");
  st.tileWide = Screen("spread.frag");
  st.focus = Screen("focus.frag");
  st.gather = Screen("gather.frag");
  st.down = Screen("down.frag");
  st.rise = Screen("rise.frag");
  st.develop = Screen("develop.frag");
  st.ready = true;
}
void Bind(int unit, GLuint texture) {
  glActiveTexture(GL_TEXTURE0 + unit);
  glBindTexture(GL_TEXTURE_2D, texture);
}
void Cover(GLuint target, int w, int h) {
  glBindFramebuffer(GL_FRAMEBUFFER, target);
  glViewport(0, 0, w, h);
  glBindVertexArray(st.empty);
  glDrawArrays(GL_TRIANGLES, 0, 3);
}
void Plain() {
  glDisable(GL_DEPTH_TEST);
  glDepthMask(GL_FALSE);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
}
void Put(GLint place, const Matrix4& m) {
  const Matrix4 t = m.GetTransposed();
  glUniformMatrix4fv(place, 1, GL_FALSE, reinterpret_cast<const float*>(t.elements));
}
float Halton(int i, int base) {
  float f = 1, r = 0;
  for (; i > 0; i /= base) {
    f /= base;
    r += f * float(i % base);
  }
  return r;
}
struct V {
  float x, y, z;
};
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V Cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float Dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V Unit(V a) {
  const float l = std::sqrt(std::max(Dot(a, a), 1e-12f));
  return {a.x / l, a.y / l, a.z / l};
}
}  // namespace

bool On() {
  static const bool on = std::getenv("UFG_FILM_STUDIO") != nullptr;
  return on;
}
int Subframes() {
  static const int n = On() ? std::max(1, Whole("UFG_FILM_SUBFRAMES", 4)) : 1;
  return n;
}
double TimeOf(int n) {
  const int k = Subframes();
  static const double shutter = Real("UFG_FILM_SHUTTER", .5f);  // of 180 degrees
  return (double(n / k) + shutter * double(n % k) / k) * 1000. / kFilmRate;
}
void SetLens(const Lens& lens) {
  std::lock_guard<std::mutex> lock(lensLock);
  lenses.push_back(lens);
  if (lenses.size() > 6)
    lenses.erase(lenses.begin());
}
const Caster* DrawingCasters() { return castersNow ? &casterPlaces : nullptr; }

bool Begin(Matrix4& projection, const Matrix4& view, float zNear, float zFar) {
  st.drawing = false;
  if (!On() || !filmRecording.load() || filmFrame.load() < 0 || filmFrame.load() != filmWritten.load())
    return false;
  if (!st.ready)
    Prepare();
  st.view = view;
  st.zNear = zNear;
  st.zFar = zFar;
  // whose picture is it: the lens nearest to this eye
  const auto* v = view.elements;  // row major, rows = right, up, back
  const V t{float(v[3]), float(v[7]), float(v[11])};
  const V right{float(v[0]), float(v[1]), float(v[2])}, up{float(v[4]), float(v[5]), float(v[6])},
      back{float(v[8]), float(v[9]), float(v[10])};
  const V eye{-(right.x * t.x + up.x * t.y + back.x * t.z), -(right.y * t.x + up.y * t.y + back.y * t.z),
              -(right.z * t.x + up.z * t.y + back.z * t.z)};
  {
    std::lock_guard<std::mutex> lock(lensLock);
    float best = 1e9f;
    for (const auto& l : lenses) {
      const V d = V{l.eye[0], l.eye[1], l.eye[2]} - eye;
      if (Dot(d, d) <= best)
        best = Dot(d, d), st.lens = l;
    }
  }
  st.lens.eye[0] = eye.x, st.lens.eye[1] = eye.y, st.lens.eye[2] = eye.z;
  st.picture = filmFrame.load() % Subframes();
  // The film is as wide as 16:9 and lower: the same picture without the bars.
  st.tanY = 1.f / float(projection.elements[5]) * (float(st.outH) / st.outW) * 16.f / 9.f;
  st.tanX = st.tanY * float(st.outW) / st.outH;
  const int k = st.picture + 1;
  st.jitterX = (Halton(k, 2) - .5f) * 2.f / st.w;
  st.jitterY = (Halton(k, 3) - .5f) * 2.f / st.h;
  projection.elements[0] = 1.f / st.tanX;
  projection.elements[5] = 1.f / st.tanY;
  projection.elements[2] = st.jitterX;  // ndc = x/(-z)/tan - jitter
  projection.elements[6] = st.jitterY;
  st.projection = projection;
  if (st.picture == 0) {
    glBindFramebuffer(GL_FRAMEBUFFER, st.add);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    st.shot = st.lens.shot;
    st.taken = 0;
  }
  st.finished = false;
  st.drawing = true;
  return true;
}

void Open() {
  if (!st.drawing)
    return;
  Mark("rest");
  glBindFramebuffer(GL_FRAMEBUFFER, st.surface);
  const GLenum all[] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
  glDrawBuffers(3, all);
  glViewport(0, 0, st.w, st.h);
  glDepthMask(GL_TRUE);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  const float nothing[] = {0, 0, 0, 0}, far[] = {1, 1, 1, 1};
  for (int i = 0; i < 3; i++)
    glClearBufferfv(GL_COLOR, i, nothing);
  glClearBufferfv(GL_DEPTH, 0, far);
}

void Light(void (*casters)(void*), void* renderer) {
  if (!st.drawing)
    return;
  const V eye{st.lens.eye[0], st.lens.eye[1], st.lens.eye[2]}, focus{st.lens.focus[0], st.lens.focus[1], st.lens.focus[2]};
  Mark("surface");
  // --- the shadows of the four banks around what the lens looks at
  const float away = std::sqrt(Dot(focus - eye, focus - eye));
  const float radius = std::clamp(away * 1.15f, 7.f, 46.f);
  V ahead = Unit(V{focus.x - eye.x, focus.y - eye.y, 0});
  const float forward = std::clamp(away * .25f, 0.f, 8.f);
  const V centre{focus.x + ahead.x * forward * .5f, focus.y + ahead.y * forward * .5f, .9f};
  static const V banks[kLights] = {{-34, 50, 37}, {34, 50, 37}, {-34, -50, 37}, {34, -50, 37}};
  float direction[kLights * 3], strength[kLights];
  Matrix4 lights[kLights];
  glUseProgram(st.caster.id);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
  glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  casterPlaces = {st.caster["modelMatrix"], st.caster["skinColumns[0]"], centre.x, centre.y, radius * 1.45f};
  for (int i = 0; i < kLights; i++) {
    const V to = Unit(banks[i] - centre), side = Unit(Cross(V{0, 0, 1}, to)), rise = Cross(to, side);
    direction[i * 3] = to.x, direction[i * 3 + 1] = to.y, direction[i * 3 + 2] = to.z;
    // The banks across the pitch, behind the players, are the strong ones: light on the edges.
    const float behind = Unit(V{to.x, to.y, 0}).x * ahead.x + Unit(V{to.x, to.y, 0}).y * ahead.y;
    // Of the two on this side the left one leads: a face and a shirt have a light and a dark half.
    const float left = -(Unit(V{to.x, to.y, 0}).x * ahead.y - Unit(V{to.x, to.y, 0}).y * ahead.x);
    strength[i] = .06f + 1.10f * std::max(behind, 0.f) * std::max(behind, 0.f) +
                  .62f * std::max(left, 0.f) * std::max(0.f, 1.f - std::max(behind, 0.f));
    const float depth = 60.f;
    Matrix4 m;
    const V rows[3] = {side, rise, to};
    for (int r = 0; r < 3; r++) {
      const float s = r == 2 ? -1.f / depth : 1.f / radius;
      m.elements[r * 4] = rows[r].x * s;
      m.elements[r * 4 + 1] = rows[r].y * s;
      m.elements[r * 4 + 2] = rows[r].z * s;
      m.elements[r * 4 + 3] = -Dot(rows[r], centre) * s;
    }
    m.elements[12] = m.elements[13] = m.elements[14] = 0;
    m.elements[15] = 1;
    lights[i] = m;
    glBindFramebuffer(GL_FRAMEBUFFER, st.shadowTarget);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, st.shadow, 0, i);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glViewport(0, 0, shadowSize, shadowSize);
    const float far = 1;
    glClearBufferfv(GL_DEPTH, 0, &far);
    Put(st.caster["lightMatrix"], m);
    castersNow = true;
    casters(renderer);
    castersNow = false;
  }
  Mark("shadows");
  // --- the light
  Plain();
  Program& p = st.lighting;
  glUseProgram(p.id);
  Bind(0, st.base);
  Bind(1, st.albedo);
  Bind(2, st.normal);
  Bind(3, st.depth);
  Bind(4, st.grass);
  for (int unit : {5, 6}) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D_ARRAY, st.shadow);
    glBindSampler(unit, unit == 5 ? st.near : st.far);
  }
  const char* const names[] = {"map_base", "map_albedo", "map_normal", "map_depth", "map_grass", "map_shadow", "map_shadow_depth"};
  for (int i = 0; i < 7; i++)
    glUniform1i(p[names[i]], i);
  const auto* v = st.view.elements;
  float camera[9];  // columns: right, up, back
  for (int c = 0; c < 3; c++)
    for (int r = 0; r < 3; r++)
      camera[c * 3 + r] = float(v[c * 4 + r]);
  glUniformMatrix3fv(p["camera"], 1, GL_FALSE, camera);
  glUniform3f(p["eye"], eye.x, eye.y, eye.z);
  glUniform4f(p["lens"], st.tanX, st.tanY, st.jitterX, st.jitterY);
  glUniform2f(p["planes"], st.zNear, st.zFar);
  glUniform2f(p["size"], float(st.w), float(st.h));
  glUniform3fv(p["toLight[0]"], kLights, direction);
  glUniform1fv(p["strength[0]"], kLights, strength);
  for (int i = 0; i < kLights; i++)
    Put(p["lightMatrix[" + std::to_string(i) + "]"], lights[i]);
  glUniform3f(p["region"], radius, 60.f, 1.f / shadowSize);
  glUniform4f(p["ball"], st.lens.ball[0], st.lens.ball[1], st.lens.ball[2], .11f);
  glUniform1f(p["seed"], float((filmFrame.load() * 7) % 64) * 5.588238f);
  Cover(st.light, st.w, st.h);
  Mark("light");
  for (int unit : {5, 6})
    glBindSampler(unit, 0);
  // --- the flags, the sky and the air are drawn into the lit picture
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);
  for (int unit : {3}) {
    Bind(unit, 0);
  }
  glActiveTexture(GL_TEXTURE0);
  glBindFramebuffer(GL_FRAMEBUFFER, st.air);
  glViewport(0, 0, st.w, st.h);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glEnable(GL_CULL_FACE);
}

void End() {
  if (!st.drawing)
    return;
  Mark("air");
  Plain();
  const V eye{st.lens.eye[0], st.lens.eye[1], st.lens.eye[2]}, focus{st.lens.focus[0], st.lens.focus[1], st.lens.focus[2]};
  const auto* v = st.view.elements;
  const float sharp = st.lens.sharp > 0 ? st.lens.sharp
                                        : std::max(.5f, -Dot(focus - eye, V{float(v[8]), float(v[9]), float(v[10])}));
  // Diameter of the blur of a far point in pixels of the picture.
  const float open = .050f * st.lens.blur / (2.f * sharp * st.tanY) * st.h;
  const auto common = [&](Program& p) {
    glUseProgram(p.id);
    glUniform2f(p["planes"], st.zNear, st.zFar);
    glUniform2f(p["size"], float(st.w), float(st.h));
    glUniform3f(p["focus"], sharp, open, 22.f);
    glUniform1f(p["seed"], float((filmFrame.load() * 11) % 64) * 5.588238f);
    glUniform1i(p["map_lit"], 0);
    glUniform1i(p["map_depth"], 1);
    glUniform1i(p["map_tiles"], 2);
    Bind(1, st.depth);
  };
  common(st.tileMax);
  Cover(st.tile, (st.w + 15) / 16, (st.h + 15) / 16);
  glUseProgram(st.tileWide.id);
  glUniform1i(st.tileWide["map_tiles"], 0);
  Bind(0, st.tiles);
  Cover(st.wide, (st.w + 15) / 16, (st.h + 15) / 16);
  common(st.focus);
  Bind(0, st.lit);
  Bind(2, st.spread);
  Cover(st.blur, st.w, st.h);
  Mark("focus");
  // --- into the frame, unless there was a cut while the shutter was open
  if (st.lens.shot == st.shot) {
    glUseProgram(st.gather.id);
    Bind(0, st.soft);
    glUniform1i(st.gather["map_lit"], 0);
    glUniform2f(st.gather["size"], float(st.w), float(st.h));
    glUniform2f(st.gather["jitter"], st.jitterX * .5f * st.w, st.jitterY * .5f * st.h);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_ONE, GL_ONE);
    Cover(st.add, st.outW, st.outH);
    glDisable(GL_BLEND);
    st.taken++;
  }
  Mark("gather");
  Bind(1, 0);
  Bind(2, 0);
  glActiveTexture(GL_TEXTURE0);
  st.finished = st.picture == Subframes() - 1;
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, st.outW, st.outH);
  glBindVertexArray(0);
  glUseProgram(0);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glEnable(GL_CULL_FACE);
}

bool Develop() {
  if (!On())
    return true;
  if (!st.finished)
    return false;
  st.finished = false;
  Plain();
  // bloom: down through ever smaller pictures and up again
  glUseProgram(st.down.id);
  glUniform1i(st.down["map_lit"], 0);
  for (int i = 0; i < kBloom; i++) {
    Bind(0, i ? st.bloom[i - 1] : st.sum);
    glUniform3f(st.down["texel"], 1.f / (i ? st.bloomW[i - 1] : st.outW), 1.f / (i ? st.bloomH[i - 1] : st.outH), i ? 0.f : 1.f);
    Cover(st.bloomTarget[i], st.bloomW[i], st.bloomH[i]);
  }
  glUseProgram(st.rise.id);
  glUniform1i(st.rise["map_small"], 0);
  glUniform1i(st.rise["map_own"], 1);
  for (int i = kBloom - 2; i >= 0; i--) {
    Bind(0, i == kBloom - 2 ? st.bloom[i + 1] : st.up[i + 1]);
    Bind(1, st.bloom[i]);
    glUniform2f(st.rise["texel"], 1.f / st.bloomW[i + 1], 1.f / st.bloomH[i + 1]);
    Cover(st.upTarget[i], st.bloomW[i], st.bloomH[i]);
  }
  Program& p = st.develop;
  glUseProgram(p.id);
  Bind(0, st.sum);
  Bind(1, st.up[0]);
  Bind(2, st.bloom[2]);
  glUniform1i(p["map_sum"], 0);
  glUniform1i(p["map_bloom"], 1);
  glUniform1i(p["map_lamps"], 2);
  glUniform2f(p["size"], float(st.outW), float(st.outH));
  glUniform1f(p["seconds"], st.lens.ms * .001f);
  glUniform1f(p["frame"], float(filmFrame.load() / Subframes()));
  static Uint32 before = SDL_GetTicks();
  const Uint32 now = SDL_GetTicks();
  SDL_Log("[studio] frame %d, %u ms", filmFrame.load() / Subframes(), now - before);
  before = now;
  Cover(0, st.outW, st.outH);
  for (int i = 2; i >= 0; i--)
    Bind(i, 0);
  glBindVertexArray(0);
  glUseProgram(0);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glEnable(GL_CULL_FACE);
  return true;
}
}  // namespace ufg::studio
#endif
