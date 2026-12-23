// UFG_MODIFIED_NOTICE: Rain for UFG Football Android, 2026-12-23.
#include "mobile_rain.hpp"
#include <GLES3/gl3.h>
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include "mobile_runtime.hpp"
#include "onthepitch/wetpitch.hpp"
namespace ufg {
namespace {
constexpr int kDroplets = 14;  // thrown up by one splash
const char* kVertex = R"(#version 300 es
precision highp float;
precision highp int;
uniform mat4 projectionMatrix,viewMatrix;
uniform vec2 screen;       // pixels
uniform int kind;          // 0 falling drops, 1 where they hit the grass, 2 thrown up water
uniform vec4 field;        // kind 0, 1: the middle of the box and its size, m
uniform vec3 drift;        // kind 0: how far the box of drops has moved, 0..1
uniform vec3 fall;         // kind 0: m/s
uniform float seconds,rain,bright;
uniform vec4 splashAt[48]; // kind 2: where, and how long ago
uniform vec4 splashV[48];  // kind 2: m/s, and how strong
out vec2 local;
out float alpha;
flat out int shape;
flat out float grown,chance;
vec3 rnd(uint n){
  uvec3 v=uvec3(n,n*1664525u+1013904223u,n*22695477u+7u);
  v=v*1664525u+1013904223u;v.x+=v.y*v.z;v.y+=v.z*v.x;v.z+=v.x*v.y;v^=v>>16u;v.x+=v.y*v.z;v.y+=v.z*v.x;v.z+=v.x*v.y;
  return vec3(v&0xffffffu)/16777216.0;
}
float water(vec2 p){  // wetpitch.hpp Water
  if(rain<=.6)return 0.0;
  float broad=sin(p.x*.31+1.7*sin(p.y*.23+.6))*sin(p.y*.37+1.3*sin(p.x*.19+2.1));
  float fine=sin(p.x*.83+2.0*sin(p.y*.51))*sin(p.y*.71-1.2*sin(p.x*.44));
  vec2 g=vec2((abs(p.x)-50.0)*.24,p.y*.20);
  return smoothstep(1.82-rain,2.17-rain,broad+.45*fine+.35*exp(-dot(g,g)));
}
// A thin quad from a to b in the world, `wide` metres, never thinner than a pixel (then paler).
void streak(vec3 a,vec3 b,float wide,float strength,vec2 q){
  vec4 ca=projectionMatrix*viewMatrix*vec4(a,1.0),cb=projectionMatrix*viewMatrix*vec4(b,1.0);
  if(ca.w<.4||cb.w<.4||strength<=.004){gl_Position=vec4(0.0,0.0,2.0,1.0);alpha=0.0;return;}
  vec2 pa=ca.xy/ca.w*screen*.5,pb=cb.xy/cb.w*screen*.5,along=pb-pa;
  float len=max(length(along),.001);along/=len;
  float px=wide*projectionMatrix[1][1]/ca.w*screen.y*.5,least=screen.y/620.0,drawn=max(px,least);
  vec2 side=vec2(-along.y,along.x);
  vec4 c=q.y<0.0?ca:cb;
  c.xy+=(side*q.x*drawn+along*q.y*drawn*.5)/(screen*.5)*c.w;
  gl_Position=c;
  alpha=strength*min(px/drawn*1.6,1.0);
}
void main(){
  vec2 q=vec2(gl_VertexID&1,gl_VertexID>>1)*2.0-1.0;
  local=q;shape=0;alpha=0.0;grown=chance=0.0;
  uint i=uint(gl_InstanceID);
  if(kind==0){
    vec3 h=rnd(i+uint(field.w*977.0));
    vec3 p=field.xyz+(fract(h+drift-field.xyz/field.w)-.5)*field.w;
    float size=.6+.8*fract(h.x*17.0+h.y*5.0);
    vec3 v=fall*(.82+.3*fract(h.z*13.0));
    if(p.z<0.0){gl_Position=vec4(0.0,0.0,2.0,1.0);return;}
    float edge=1.0-smoothstep(.36,.5,max(abs(p.x-field.x),abs(p.y-field.y))/field.w);
    // through the open roof only: under the stands it stays dry
    float open=1.0-smoothstep(1.0,5.0,max(abs(p.x)-61.0,abs(p.y)-41.0));
    streak(p-v*.012,p+v*.012,.0021*size,bright*edge*open*(.55+.45*size),q);
    return;
  }
  if(kind==1){
    float life=.20,t=seconds/life+float(i)*.61803;
    float age=fract(t);
    vec3 h=rnd(i*7919u+uint(int(floor(t))&0xffff)*104729u);
    vec2 p=field.xy+(fract(h.xy-field.xy/field.w)-.5)*field.w;
    if(abs(p.x)>60.0||abs(p.y)>40.0){gl_Position=vec4(0.0,0.0,2.0,1.0);return;}
    float pool=water(p);
    vec3 right=normalize(vec3(viewMatrix[0][0],viewMatrix[1][0],0.0));
    if(pool>.35){  // a ring runs out over standing water
      float r=.02+.11*age;
      vec4 c=projectionMatrix*viewMatrix*vec4(p+q*r,.012,1.0);
      gl_Position=c;shape=2;alpha=bright*1.5*pool*(1.0-age);
      if(c.w<.4)alpha=0.0;
      return;
    }
    float r=.045*(.7+.6*h.z);
    grown=age;chance=h.x+h.y;
    float px=r*projectionMatrix[1][1]*screen.y*.5,least=screen.y/360.0;
    vec4 c=projectionMatrix*viewMatrix*vec4(p,.02+r,1.0);
    if(c.w<.4){gl_Position=vec4(0.0,0.0,2.0,1.0);return;}
    float grow=max(1.0,least*c.w/px);
    c=projectionMatrix*viewMatrix*vec4(vec3(p,.012+r*grow)+right*q.x*r*grow*1.25+vec3(0.0,0.0,q.y*r*grow),1.0);
    gl_Position=c;shape=1;local=vec2(q.x,q.y*.5+.5);
    alpha=bright*1.9*(1.0-age*age)*min(1.0,1.6/grow);
    return;
  }
  int s=int(i)/14;
  vec4 at=splashAt[s],v0=splashV[s];
  vec3 h=rnd(i*31u+uint(int(at.x*97.0+at.y*53.0)&0xffff)*7u);
  float age=at.w*(1.0+.5*h.z);
  float turn=6.2832*(h.x+float(i%14u)/14.0);
  vec3 v=v0.xyz*(.35+.95*h.y)+vec3(cos(turn),sin(turn),0.0)*(.30+.75*v0.w)*(.4+h.z);
  v.z=v0.z*(.45+.75*h.x);
  vec3 p=at.xyz+vec3(cos(turn),sin(turn),0.0)*.05+v*age+vec3(0.0,0.0,-4.9*age*age);
  v.z-=9.8*age;
  if(p.z<0.0||h.y>.35+.75*v0.w){gl_Position=vec4(0.0,0.0,2.0,1.0);return;}
  streak(p-v*.0045,p+v*.0045,.0026+.0042*v0.w*h.z,bright*(1.0+1.2*v0.w)*(1.0-smoothstep(.35,1.0,age/.42)),q);
})";
const char* kFragment = R"(#version 300 es
precision mediump float;
in vec2 local;
in float alpha;
flat in int shape;
flat in float grown,chance;
uniform vec3 tint;
out vec4 color;
void main(){
  float a;
  if(shape==0)a=(1.0-smoothstep(.35,1.0,abs(local.x)))*(1.0-local.y*local.y);
  else if(shape==1){  // a few beads of water leaving the place where the drop fell
    float g=grown;
    a=(1.0-smoothstep(.0,1.0,length(vec2(local.x*1.5,local.y*4.0))))*.5*(1.0-g);
    for(int k=0;k<4;k++){
      vec2 way=fract(chance*vec2(3.7+float(k)*2.3,5.9+float(k)*4.1));
      vec2 bead=vec2((way.x*1.7-.85)*g,g*(1.7-1.45*g)*(.35+.75*way.y));
      a+=(1.0-smoothstep(.01,.06+.09*fract(way.x*7.0),length((local-bead)*vec2(1.0,.62))))*(.5+.5*way.y);
    }
    a*=1.0-g*.6;
  }else{
    float r=length(local);
    a=(1.0-smoothstep(.0,.16,abs(r-.82)))*.8;
  }
  color=vec4(tint,min(a*alpha,.85));
})";
GLuint Compile(GLenum type, const char* source) {
  GLuint shader = glCreateShader(type);
  glShaderSource(shader, 1, &source, nullptr);
  glCompileShader(shader);
  GLint ok = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
  if (ok)
    return shader;
  char log[512] = {};
  glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
  SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Rain shader: %s", log);
  glDeleteShader(shader);
  return 0;
}
struct Rain {
  GLuint program = 0, vao = 0;
  GLint projection, view, screen, kind, field, drift, fall, seconds, rain, bright, splashAt, splashV, tint;
  bool failed = false;
  bool Ready() {
    if (program || failed)
      return program != 0;
    const GLuint a = Compile(GL_VERTEX_SHADER, kVertex), b = Compile(GL_FRAGMENT_SHADER, kFragment);
    GLint ok = 0;
    if (a && b) {
      program = glCreateProgram();
      glAttachShader(program, a);
      glAttachShader(program, b);
      glLinkProgram(program);
      glGetProgramiv(program, GL_LINK_STATUS, &ok);
    }
    if (a)
      glDeleteShader(a);
    if (b)
      glDeleteShader(b);
    if (!ok) {
      if (program)
        glDeleteProgram(program);
      program = 0;
      failed = true;
      return false;
    }
    const auto at = [&](const char* name) { return glGetUniformLocation(program, name); };
    projection = at("projectionMatrix");
    view = at("viewMatrix");
    screen = at("screen");
    kind = at("kind");
    field = at("field");
    drift = at("drift");
    fall = at("fall");
    seconds = at("seconds");
    rain = at("rain");
    bright = at("bright");
    splashAt = at("splashAt[0]");
    splashV = at("splashV[0]");
    tint = at("tint");
    glGenVertexArrays(1, &vao);
    return true;
  }
};
Rain rainPass;
// The box follows the zoom in steps, so the drops in it do not swim while the camera zooms.
float BoxFor(float width) { return std::exp2(std::ceil(std::log2(std::max(width, 1.f)) * 2.f) * .5f); }
}  // namespace
void DrawMobileRain(const blunted::Matrix4& projection, const blunted::Matrix4& view, float intensity,
                    float seconds, bool evening) {
  if (intensity <= .03f || !rainPass.Ready())
    return;
  // How far the drops have fallen: added up, so a gust bends the rain and never shifts it.
  static float lastSeconds = 0.f;
  static double fallen[3] = {0, 0, 0};
  const float windX = 1.1f + 1.3f * std::sin(seconds * .19f) + .5f * std::sin(seconds * .83f),
              windY = .8f * std::sin(seconds * .13f + 1.f);
  const float fall[3] = {windX, windY, -8.6f};
  float step = seconds - lastSeconds;
  lastSeconds = seconds;
  if (step < 0.f || step > .25f)
    step = .016f;
  for (int n = 0; n < 3; n++)
    fallen[n] += double(fall[n]) * step;
  // the camera: position and direction in the world
  const float* m = view.elements;  // row major
  const float eye[3] = {-(m[0] * m[3] + m[4] * m[7] + m[8] * m[11]),
                        -(m[1] * m[3] + m[5] * m[7] + m[9] * m[11]),
                        -(m[2] * m[3] + m[6] * m[7] + m[10] * m[11])};
  const float ahead[3] = {-m[8], -m[9], -m[10]};
  const float tanX = 1.f / std::max(.05f, projection.elements[0]);
  GLint viewport[4] = {};
  glGetIntegerv(GL_VIEWPORT, viewport);
  const Rain& r = rainPass;
  glUseProgram(r.program);
  const auto p = projection.GetTransposed(), v = view.GetTransposed();
  glUniformMatrix4fv(r.projection, 1, GL_FALSE, p.elements);
  glUniformMatrix4fv(r.view, 1, GL_FALSE, v.elements);
  glUniform2f(r.screen, float(viewport[2]), float(viewport[3]));
  glUniform3f(r.fall, fall[0], fall[1], fall[2]);
  glUniform1f(r.seconds, std::fmod(seconds, 3600.f));
  glUniform1f(r.rain, intensity);
  if (evening)
    glUniform3f(r.tint, .78f, .86f, 1.f);
  else
    glUniform3f(r.tint, .80f, .84f, .88f);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glBindVertexArray(r.vao);
  const int quality = std::clamp(graphicsQuality.load(), 0, 2);
  const float share = (quality == 0 ? .5f : quality == 1 ? .8f : 1.f) * (.35f + .65f * intensity);
  // Falling drops in three depths: a few near ones, most of them in front of and behind the play.
  static const float depths[3] = {4.5f, 13.f, 32.f};
  static const int counts[3] = {420, 1500, 2100};
  static const float strength[3] = {.22f, .32f, .38f};
  glUniform1i(r.kind, 0);
  for (int n = 0; n < 3; n++) {
    const float box = BoxFor(2.f * depths[n] * 1.25f * tanX), depth = std::max(depths[n], box * .5f + .6f);
    float drift[3];
    for (int k = 0; k < 3; k++)
      drift[k] = float(fallen[k] / box - std::floor(fallen[k] / box));
    glUniform4f(r.field, eye[0] + ahead[0] * depth, eye[1] + ahead[1] * depth, eye[2] + ahead[2] * depth, box);
    glUniform3fv(r.drift, 1, drift);
    glUniform1f(r.bright, strength[n] * (evening ? 1.05f : 1.f));
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, int(counts[n] * share));
  }
  // Where the camera looks on the grass, the drops that land there.
  if (ahead[2] < -.03f) {
    const float reach = std::min(-eye[2] / ahead[2], 75.f);
    const float area = BoxFor(std::max(4.f, 2.f * reach * tanX * 1.25f));
    glUniform1i(r.kind, 1);
    glUniform4f(r.field, eye[0] + ahead[0] * reach, eye[1] + ahead[1] * reach, 0.f, area);
    glUniform1f(r.bright, evening ? .30f : .26f);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, int(1500 * share));
  }
  // Water thrown up by the ball and the players.
  std::array<wet::Splash, wet::Splashes::kCount> thrown;
  const int count = wet::splashes.Copy(seconds, thrown);
  static const bool tell = std::getenv("UFG_RAIN_STATS") != nullptr;
  static int told = 0;
  if (tell && told++ % 6 == 0)
    SDL_Log("UFG rain %.2f at %.2f s: %d splashes, the first %.2f s old, strength %.2f, up %.1f m/s", double(intensity),
            double(seconds), count, count ? double(seconds - thrown[0].at) : 0., count ? double(thrown[0].strength) : 0.,
            count ? double(thrown[0].vz) : 0.);
  if (count) {
    std::array<float, wet::Splashes::kCount * 4> at, how;
    for (int n = 0; n < count; n++) {
      const wet::Splash& s = thrown[n];
      const float a[4] = {s.x, s.y, s.z, seconds - s.at}, b[4] = {s.vx, s.vy, s.vz, s.strength};
      std::copy(a, a + 4, at.begin() + n * 4);
      std::copy(b, b + 4, how.begin() + n * 4);
    }
    glUniform1i(r.kind, 2);
    glUniform4fv(r.splashAt, count, at.data());
    glUniform4fv(r.splashV, count, how.data());
    glUniform1f(r.bright, evening ? .42f : .38f);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, count * kDroplets);
  }
  glBindVertexArray(0);
  glUseProgram(0);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
}
}  // namespace ufg
