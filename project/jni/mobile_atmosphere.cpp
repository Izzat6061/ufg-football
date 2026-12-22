// UFG_MODIFIED_NOTICE: Stadium atmosphere for UFG Football Android, 2026-12-22.
#include "mobile_atmosphere.hpp"
#include "mobile_runtime.hpp"
#include "onthepitch/mobilecrowd.hpp"
#include "onthepitch/mobiletifo.hpp"
#include <GLES3/gl3.h>
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <vector>
namespace ufg {
namespace {
GLuint Compile(GLenum type, const char* source) {
  GLuint shader = glCreateShader(type);
  glShaderSource(shader, 1, &source, nullptr);
  glCompileShader(shader);
  GLint ok = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[512] = {};
    glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
    SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Atmosphere shader: %s", log);
    glDeleteShader(shader);
    return 0;
  }
  return shader;
}
GLuint Link(const char* vertex, const char* fragment) {
  GLuint a = Compile(GL_VERTEX_SHADER, vertex), b = Compile(GL_FRAGMENT_SHADER, fragment);
  GLuint program = 0;
  if (a && b) {
    program = glCreateProgram();
    glAttachShader(program, a);
    glAttachShader(program, b);
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
      glDeleteProgram(program);
      program = 0;
    }
  }
  if (a) glDeleteShader(a);
  if (b) glDeleteShader(b);
  return program;
}
// One output encoding for all of them: an sRGB surface encodes in hardware, a linear one here.
#define UFG_ENCODE                                                                     \
  "uniform float encode;\n"                                                            \
  "vec3 outColour(vec3 c){c=clamp(c,0.0,1.0);"                                         \
  "return encode>.5?mix(1.055*pow(max(c,vec3(1e-5)),vec3(1.0/2.4))-.055,c*12.92,"      \
  "vec3(lessThanEqual(c,vec3(.0031308)))):c;}\n"

// ---------------------------------------------------------------- flags
const char* kFlagVertex = R"(#version 300 es
layout(location=0) in vec3 grid;   // u along the cloth, v up, part: 0 cloth, 1 pole
layout(location=1) in vec4 base;   // hands of the bearer (m), height of the cloth (m)
layout(location=2) in vec4 look;   // phase, kind, yaw, swing (< 0: a sheet over the heads)
uniform mat4 projectionMatrix;
uniform mat4 viewMatrix;
uniform float time;
out vec2 uv;
out float shade;
out float distanceToEye;
flat out int kind;
void main(){
  kind=grid.z>.5?-1:int(look.y+.5);
  float size=base.w,phase=look.x,t=time*(.92+.16*fract(phase*7.3));
  vec3 R=vec3(cos(look.z),sin(look.z),0.0),F=vec3(-sin(look.z),cos(look.z),0.0),Z=vec3(0,0,1);
  // The bearer swings the pole from side to side and a little round: a flat figure of eight.
  float w=2.5/(.55+.45*sqrt(size)),beat=t*w+phase*6.2832;
  float a=look.w*sin(beat),b=.10+.16*sin(beat*2.0+.6)*look.w;
  vec3 dir=normalize(R*sin(a)+F*b+Z*cos(a));
  float pole=size*1.75+(size<2.2?.22:0.0);  // hand-held ones clear the raised arms in front
  vec3 side=normalize(cross(dir,F)),front=normalize(cross(side,dir));
  vec3 cameraRight=vec3(viewMatrix[0][0],viewMatrix[1][0],viewMatrix[2][0]);
  vec3 p;vec3 n=front;
  uv=grid.xy;
  if(look.w<0.0){
    // 2027.55 a whole block carries it over the heads: it lies on the slope of the stand (F away
    // from the pitch), the hands and the air under it make waves that run through it.
    vec3 slope=normalize(F*.936+Z*.351),up=normalize(cross(R,slope));
    if(up.z<0.0)up=-up;
    vec2 m=(grid.xy-.5)*vec2(1.5,1.0)*size;
    float a1=m.x*1.05-time*1.9+phase*6.0,a2=m.y*1.5+time*1.5,a3=(m.x+m.y*1.7)*2.1-time*3.1;
    float w1=.17*sin(a1)+.12*sin(a2)+.05*sin(a3),edge=smoothstep(.36,.5,max(abs(grid.x-.5),abs(grid.y-.5)));
    vec2 d=vec2(.17*1.05*cos(a1)+.05*2.1*cos(a3),.12*1.5*cos(a2)+.05*3.57*cos(a3));
    if(grid.z>.5)m=vec2(0.0);  // no pole
    p=base.xyz+R*m.x+slope*m.y+up*(w1-.28*edge);
    n=normalize(up-R*d.x-slope*d.y);
  }else if(grid.z>.5){
    p=base.xyz+dir*(grid.y*pole-.35)+cameraRight*((grid.x-.5)*(.022+.010*size));
  }else{
    // The cloth trails the pole and turns round it when the swing reverses.
    float trail=.5*3.14159265*(1.0-tanh(2.4*cos(beat-.35)));
    vec3 along=side*cos(trail)+front*sin(trail);
    vec3 across=normalize(cross(along,dir));
    float u=grid.x,width=size*1.5,s=t*(5.6/sqrt(max(size,.6)));
    float wave=.17*sin(u*5.4-s+phase*9.0)+.08*sin(u*10.0+grid.y*2.6-s*1.55)+.035*sin(grid.y*7.0+u*4.0-s*2.1);
    float slope=(.17*5.4*cos(u*5.4-s+phase*9.0)+.08*10.0*cos(u*10.0+grid.y*2.6-s*1.55))/1.5;
    p=base.xyz+dir*(pole-.35-size*(1.0-grid.y))+along*(u*width*.93)+across*(wave*u*size);
    p.z-=u*u*size*(.10+.10*(1.0-abs(cos(trail))));
    n=normalize(across-along*slope*(.25+.75*u));
    if(dot(along,cameraRight)<0.0)uv.x=1.0-uv.x;  // read from the camera's side of the cloth
  }
  vec4 eye=viewMatrix*vec4(p,1.0);
  vec3 toEye=normalize((-eye.xyz)*mat3(viewMatrix));
  if(dot(n,toEye)<0.0)n=-n;
  shade=.62+.30*max(n.z*.6+.55*dot(n,toEye),0.0)+.22*dot(n,normalize(vec3(-.55,.40,.73)));
  distanceToEye=length(eye.xyz);
  gl_Position=projectionMatrix*eye;
})";
const char* kFlagFragment = "#version 300 es\nprecision highp float;\n" UFG_ENCODE R"(
in vec2 uv;
in float shade;
in float distanceToEye;
flat in int kind;
uniform vec3 home1,home2,away1,away2;
uniform float evening;
uniform sampler2D banner,homeBadge,awayBadge;
uniform vec2 badges;               // home, away: 0 no picture, 1 crest, 2 the flag of a nation
out vec4 color;
void main(){
  vec3 c;
  // 2027.55 kinds 7 and 8: the real flag of the nation, or the crest on the colours of the club
  bool home=kind==7;
  float badge=home?badges.x:badges.y;
  if(kind<0)c=vec3(.16,.15,.14);
  else if(kind==6){
    c=texture(banner,vec2(.29+.42*uv.x,1.0-(.03+.94*uv.y))).rgb;
  }else if(kind>6&&badge>1.5){
    vec2 q=vec2(uv.x,1.0-uv.y);
    c=(home?texture(homeBadge,q):texture(awayBadge,q)).rgb*.92;
  }else if(kind>6&&badge>.5){
    vec3 a=home?home1:away1,b=home?home2:away2;
    if(dot(abs(a-b),vec3(1.0))<.25)b=dot(a,vec3(.33))>.4?vec3(.03):vec3(.86);
    c=mix(a,b,step(.40,abs(uv.y-.5)))*.9;
    vec2 q=(uv-.5)*vec2(1.5,-1.0)/.70+.5;
    vec4 crest=home?texture(homeBadge,q):texture(awayBadge,q);
    if(any(greaterThan(abs(q-.5),vec2(.5))))crest.a=0.0;
    c=mix(c,crest.rgb*.95,crest.a);
  }else{
    bool ours=kind<3||kind==7;
    vec3 a=ours?home1:away1,b=ours?home2:away2;
    if(dot(abs(a-b),vec3(1.0))<.25)b=dot(a,vec3(.33))>.4?vec3(.03):vec3(.86);
    int pattern=kind%3;
    float k;
    if(pattern==0)k=step(.5,uv.y);
    else if(pattern==1){vec2 q=floor(uv*vec2(6.0,4.0));k=mod(q.x+q.y,2.0);}
    else{vec2 d=(uv-.5)*vec2(1.5,1.0);k=step(length(d),.27)*step(.17,length(d))+step(.44,abs(uv.y-.5));k=min(k,1.0);}
    c=mix(a,b,k);
    c=mix(vec3(dot(c,vec3(.2126,.7152,.0722))),c,.9)*.92;
  }
  c*=shade;
  if(evening>.5){
    c*=vec3(.78,.86,1.0);
    c=mix(c,vec3(.010,.016,.045),smoothstep(30.0,190.0,distanceToEye)*.35);
  }else c=mix(c,vec3(.50,.57,.64),smoothstep(30.0,190.0,distanceToEye)*.10);
  color=vec4(outColour(c),1.0);
})";

// ---------------------------------------------------------------- folding seats (2027.55)
// One quad per row block (seat_rows.bin), the seats are drawn by the fragment shader: a rounded
// back with the folded pan in front of it and two legs, one per 2/3 m, behind every supporter.
const char* kSeatVertex = R"(#version 300 es
layout(location=0) in vec3 grid;   // along the row, up
layout(location=1) in vec4 ends;   // x0 y0 x1 y1
layout(location=2) in vec4 step_;  // floor, towards the pitch
uniform mat4 projectionMatrix;
uniform mat4 viewMatrix;
out vec2 q;                        // seats from the left end, metres over the floor
out vec3 world;
flat out vec2 ahead;
void main(){
  float length_=distance(ends.xy,ends.zw);
  q=vec2(grid.x*length_*1.5,grid.y*.86);
  ahead=step_.yz;
  world=vec3(mix(ends.xy,ends.zw,grid.x)-ahead*(.10*(grid.y-.5)),step_.x+q.y);
  gl_Position=projectionMatrix*viewMatrix*vec4(world,1.0);
})";
const char* kSeatFragment = "#version 300 es\nprecision highp float;\n" UFG_ENCODE R"(
in vec2 q;
in vec3 world;
flat in vec2 ahead;
uniform float evening;
uniform vec3 club;
out vec4 color;
void main(){
  float px=fwidth(q.x)*.6667;                    // metres per pixel
  vec2 m=vec2((fract(q.x)-.5)*.6667,q.y);
  vec2 d=abs(m-vec2(0.0,.60))-vec2(.225,.235)+.07;
  float back=length(max(d,0.0))+min(max(d.x,d.y),0.0)-.07;
  float leg=max(abs(abs(m.x)-.19)-.018,m.y-.42);
  if(min(back,leg)>px*.5)discard;
  vec3 c=vec3(.10,.10,.11);
  if(back<px*.5){
    float pan=smoothstep(.005,-.01,max(abs(m.x)-.185,abs(m.y-.50)-.12));
    float rim=smoothstep(-.045,0.0,back);
    c=mix(vec3(.030,.042,.075),club,.30)*(1.0+.35*(m.y-.5)-.38*pan+.30*rim);
  }
  bool side=abs(world.y)*1.35>abs(world.x);
  float deep=side?abs(world.y):abs(world.x);
  float light=(.95-.24*smoothstep(side?47.0:62.0,side?64.0:80.0,deep))*(side&&world.y>0.0?.86:1.0);
  light*=.55+.45*smoothstep(.0,.8,m.y);          // people stand right in front of them
  c*=light*(evening>.5?.30:.95);
  if(evening>.5)c=mix(c*vec3(.72,.86,1.25),vec3(.010,.016,.045),.12);
  color=vec4(outColour(c),1.0);
})";

// ---------------------------------------------------------------- the giant banner
const char* kTifoVertex = R"(#version 300 es
layout(location=0) in vec3 grid;   // u, v (0 bottom .. 1 top), part: 0 cloth, 1 rope
uniform mat4 projectionMatrix;
uniform mat4 viewMatrix;
uniform float time;
uniform float raise;               // 0 folded on the first rows .. 1 hanging from the roof
uniform vec4 lower,upper;          // x and z of the bottom and the top edge, width, side of the pitch
out vec2 uv;
out vec3 normalW;
out float fold;
flat out int part;
const float PI=3.14159265;
float ripple(vec2 q,float wind){
  // long folds hanging from the ropes, a slow swell of the wind and small travelling ripples
  float hang=.30*sin(q.x*PI*12.0+.6*sin(q.y*3.0))*pow(q.y,1.5);
  float swell=(.55+.9*wind)*sin(q.x*4.2+time*.75)*sin(q.y*PI*.92+.10)*sin(time*.42+1.0+q.x);
  float run=(.12+.42*wind)*sin(q.x*13.0-q.y*8.0+time*1.9)*sin(q.y*PI)
           +(.07+.26*wind)*sin(q.y*19.0-time*2.7+q.x*5.0)*sin(q.y*PI);
  return hang*(1.0-.4*wind)+swell+run;
}
vec3 cloth(vec2 q,float up,float wind){
  float width=lower.z,side=lower.w;
  // The corners are pulled first, the middle follows: the top edge sags while it rises.
  float mid=1.0-pow(abs(q.x*2.0-1.0),2.0);
  float local=clamp(up*(1.0+.16*mid)-.16*mid,0.0,1.0);
  local=mix(local,1.0,step(.9999,up));
  float shown=max(q.y-(1.0-local),0.0);           // the rest still lies folded on the rows
  float scallop=.32*pow(abs(sin(q.x*PI*4.0)),1.4)*smoothstep(.6,1.0,q.y)*local;
  float x=mix(lower.x,upper.x,shown),z=mix(lower.y,upper.y,shown)-scallop;
  float d=ripple(q,wind)*smoothstep(0.0,.10,shown);
  z+=.35*(1.0-local)*sin(q.y*60.0+q.x*20.0)*step(shown,.0001);
  // the pitch is towards the centre line; u runs left to right as seen from the pitch
  return vec3(side*(x-d-.25),side*-(q.x-.5)*width*(1.0-.05*(1.0-local)),z);
}
void main(){
  uv=vec2(grid.x,1.0-grid.y);
  part=int(grid.z+.5);
  float wind=1.0-smoothstep(.55,1.0,raise);
  vec3 p;
  if(part==0){
    p=cloth(grid.xy,raise,wind);
    const float e=.012;
    vec3 du=cloth(grid.xy+vec2(e,0),raise,wind)-p,dv=cloth(grid.xy+vec2(0,e),raise,wind)-p;
    vec3 n=cross(du,dv);
    normalW=length(n)>1e-7?normalize(n):vec3(-lower.w,0,0);
    if(normalW.x*lower.w>0.0)normalW=-normalW;
    fold=ripple(grid.xy,wind);
  }else{
    float anchor=floor(grid.x*8.0+.5)/8.0,width=(grid.x-anchor)*2.0;
    vec3 a=cloth(vec2(clamp(anchor,.004,.996),1.0),raise,wind);
    vec3 b=vec3(lower.w*70.5,a.y,29.2);
    p=mix(a,b,grid.y);p.y+=width;
    normalW=vec3(-lower.w,0,0);fold=0.0;
  }
  gl_Position=projectionMatrix*viewMatrix*vec4(p,1.0);
})";
const char* kTifoFragment = "#version 300 es\nprecision highp float;\n" UFG_ENCODE R"(
in vec2 uv;
in vec3 normalW;
in float fold;
flat in int part;
uniform float evening;
uniform float side;
uniform sampler2D banner;
out vec4 color;
void main(){
  vec3 c;
  bool face=true;
  if(part==0){
    c=texture(banner,uv,-.4).rgb;
    float edge=min(min(uv.x*1.78,(1.0-uv.x)*1.78),min(uv.y,1.0-uv.y));
    c=mix(vec3(.42,.27,.07),c,smoothstep(.006,.010,edge));   // a gold hem
  }else c=vec3(.30,.29,.27);
  vec3 n=normalize(normalize(normalW)*vec3(.62,1.0,1.0));  // the folds read from 40 m as well
  // the lamps of the opposite roof light it from the pitch side and above
  vec3 key=normalize(vec3(-side*.80,.18,.57)),fill=normalize(vec3(-side*.6,-.7,.25));
  float light=.20+.86*max(dot(n,key),0.0)+.30*max(dot(n,fill),0.0);
  light*=1.0-.16*smoothstep(-.1,.45,-fold);
  float sheen=pow(max(dot(n,normalize(key+vec3(-side,0,.05))),0.0),24.0);
  c=c*light*(evening>.5?1.18:1.10)+vec3(.16,.13,.08)*sheen*.35;
  if(evening>.5)c*=vec3(.95,.98,1.04);
  color=vec4(outColour(c),1.0);
})";

// ---------------------------------------------------------------- glare and shafts of light
const char* kBeamVertex = R"(#version 300 es
layout(location=0) in vec2 corner;   // -1..1 across, 0..1 along (shaft) or -1..1 (glare)
layout(location=1) in vec4 lamp;     // position, 0 shaft / 1 glare
layout(location=2) in vec4 aim;      // direction of the shaft, length (glare: radius)
uniform mat4 projectionMatrix;
uniform mat4 viewMatrix;
uniform float time;
out vec2 q;
flat out float glare;
flat out float seed;
out float facing;
void main(){
  glare=lamp.w;seed=fract(lamp.x*.137+lamp.y*.071+.3);
  mat3 toWorld=transpose(mat3(viewMatrix));
  vec3 eye=-(toWorld*viewMatrix[3].xyz);
  vec3 p;
  facing=1.0;
  if(glare>.5){
    q=corner;
    vec3 v=normalize(eye-lamp.xyz);
    // seen from behind or from the side the lamp does not glare
    facing=smoothstep(-.05,.45,dot(v,aim.xyz));
    p=lamp.xyz+v*1.4+(toWorld*vec3(corner*aim.w,0.0));
  }else{
    q=vec2(corner.x,corner.y*.5+.5);
    vec3 axis=aim.xyz,middle=lamp.xyz+axis*aim.w*.5;
    vec3 across=normalize(cross(axis,eye-middle));
    float half_=mix(.35,aim.w*.20,q.y);
    p=lamp.xyz+axis*(aim.w*q.y)+across*(corner.x*half_);
    // looking along the shaft it would be a flat sheet: fade it
    facing=smoothstep(.05,.35,length(cross(axis,normalize(eye-middle))));
    facing*=smoothstep(16.0,42.0,length(eye-middle));  // not in front of the match camera
  }
  gl_Position=projectionMatrix*viewMatrix*vec4(p,1.0);
})";
const char* kBeamFragment = "#version 300 es\nprecision highp float;\n" UFG_ENCODE R"(
in vec2 q;
flat in float glare;
flat in float seed;
in float facing;
uniform float time;
uniform float strength;
out vec4 color;
float hash(float n){return fract(sin(n)*43758.5453);}
float noise(float x){float i=floor(x),f=fract(x);f=f*f*(3.0-2.0*f);return mix(hash(i),hash(i+1.0),f);}
void main(){
  vec3 c;
  if(glare>.5){
    float r=length(q);
    if(r>1.0)discard;
    float edge=(1.0-r)*(1.0-r);
    // two lamp units side by side, a tight white core, a blue halo and a faint flat streak
    float core=exp(-dot(vec2(abs(q.x)-.10,q.y*1.25),vec2(abs(q.x)-.10,q.y*1.25))*300.0);
    float halo=.050/(r*r*9.0+.055)*edge;
    float streak=exp(-abs(q.y)*42.0)*edge*edge*.30;
    c=vec3(1.0,.99,.96)*core*1.6+vec3(.42,.62,1.0)*halo*.62+vec3(.35,.55,1.0)*streak;
  }else{
    float across=exp(-q.x*q.x*4.2)*(1.0-q.x*q.x);
    float along=pow(1.0-q.y,1.7)*smoothstep(0.0,.03,q.y);
    float dust=.72+.40*noise(q.x*5.0+seed*40.0+time*.10)+.16*noise(q.y*9.0-time*.22+seed*17.0);
    c=vec3(.10,.27,.80)*across*along*dust*.52+vec3(.35,.45,.60)*across*across*pow(1.0-q.y,7.0)*.30;
  }
  c*=facing*strength;
  // added in the encoding of the surface: keep it gentle on a linear one
  color=vec4(encode>.5?pow(max(c,0.0),vec3(.62))*.62:c,0.0);
})";

struct Uniforms {
  GLint projection = -1, view = -1, time = -1, evening = -1, encode = -1;
  void Find(GLuint program) {
    projection = glGetUniformLocation(program, "projectionMatrix");
    view = glGetUniformLocation(program, "viewMatrix");
    time = glGetUniformLocation(program, "time");
    evening = glGetUniformLocation(program, "evening");
    encode = glGetUniformLocation(program, "encode");
  }
  void Set(const blunted::Matrix4& p, const blunted::Matrix4& v, float t, bool night) const {
    glUniformMatrix4fv(projection, 1, GL_FALSE, p.elements);
    glUniformMatrix4fv(view, 1, GL_FALSE, v.elements);
    glUniform1f(time, t);
    if (evening >= 0) glUniform1f(evening, night ? 1.f : 0.f);
    glUniform1f(encode, surfaceNeedsEncoding.load() ? 1.f : 0.f);
  }
};

GLuint flagProgram = 0, tifoProgram = 0, beamProgram = 0, seatProgram = 0;
Uniforms flagUniforms, tifoUniforms, beamUniforms, seatUniforms;
GLuint seatVao = 0, seatMesh = 0, seatInstances = 0;
GLsizei seatCount = 0;
GLuint flagVao = 0, flagMesh = 0, flagInstances = 0, tifoVao = 0, tifoMesh = 0, beamVao = 0,
       beamMesh = 0, beamInstances = 0, bannerTexture = 0;
GLsizei flagVertices = 0, flagCount = 0, bearerCount = 0, tifoVertices = 0, beamCount = 0;
GLuint badgeTexture[2] = {0, 0};
float badgeKind[2] = {0, 0};
int badgeVersion = -1;
int flagKey = -1;
bool clothFailed = false, beamFailed = false, bannerTried = false;

void Quad(std::vector<float>& out, float u0, float v0, float u1, float v1, float part) {
  const float q[6][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v0}, {u1, v1}, {u0, v1}};
  for (const auto& p : q)
    out.insert(out.end(), {p[0], p[1], part});
}
void Buffer(GLuint& vao, GLuint& buffer, const std::vector<float>& data, int components) {
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &buffer);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, buffer);
  glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, components, GL_FLOAT, GL_FALSE, 0, nullptr);
}
void Instances(GLuint& buffer, const std::vector<float>& data) {
  if (!buffer) glGenBuffers(1, &buffer);
  glBindBuffer(GL_ARRAY_BUFFER, buffer);
  glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
  for (int i = 0; i < 2; ++i) {
    glEnableVertexAttribArray(1 + i);
    glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                          reinterpret_cast<void*>(i * 4 * sizeof(float)));
    glVertexAttribDivisor(1 + i, 1);
  }
}
// Uploads an RGBA picture with mip levels; false (a small dark texture) when it is missing.
bool LoadPicture(GLuint& texture, const char* path) {
  if (!texture) glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  SDL_Surface* raw = *path ? IMG_Load(path) : nullptr;
  SDL_Surface* rgb = raw ? SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0) : nullptr;
  if (raw) SDL_FreeSurface(raw);
  const bool ok = rgb != nullptr;
  if (rgb) {
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, rgb->w, rgb->h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 rgb->pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    SDL_FreeSurface(rgb);
  } else {
    const unsigned char dark[4] = {26, 20, 10, 255};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, dark);
  }
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, ok ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return ok;
}
void LoadBanner() {
  bannerTried = true;
  if (!LoadPicture(bannerTexture, "media/textures/ufg/ufg_tifo.jpg"))
    SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "UFG banner is missing: %s", IMG_GetError());
}
void LoadBadges() {
  CrowdBadge badge[2];
  {
    std::lock_guard<std::mutex> lock(crowdBadges.mutex);
    badge[0] = crowdBadges.home;
    badge[1] = crowdBadges.away;
    badgeVersion = crowdBadges.version.load();
  }
  for (int i = 0; i < 2; ++i) {
    const bool ok = LoadPicture(badgeTexture[i], badge[i].path.c_str());
    badgeKind[i] = !ok ? 0.f : badge[i].nation ? 2.f : 1.f;
  }
}
bool InitializeCloth() {
  flagProgram = Link(kFlagVertex, kFlagFragment);
  tifoProgram = Link(kTifoVertex, kTifoFragment);
  if (!flagProgram || !tifoProgram) return false;
  flagUniforms.Find(flagProgram);
  tifoUniforms.Find(tifoProgram);
  // The seats are a decoration: without their file or shader the concrete steps stay bare.
  seatProgram = Link(kSeatVertex, kSeatFragment);
  if (SDL_RWops* in = seatProgram ? SDL_RWFromFile("media/objects/stadiums/test/seat_rows.bin", "rb")
                                  : nullptr) {
    Sint32 count = 0;
    std::vector<float> rows, packed;
    if (SDL_RWread(in, &count, 4, 1) == 1 && count > 0 && count < 20000) {
      rows.resize(size_t(count) * 7);
      if (SDL_RWread(in, rows.data(), 28, size_t(count)) == size_t(count))
        for (int i = 0; i < count; ++i) {
          const float* r = &rows[size_t(i) * 7];
          packed.insert(packed.end(), {r[0], r[1], r[2], r[3], r[4], r[5], r[6], 0.f});
        }
    }
    SDL_RWclose(in);
    if (!packed.empty()) {
      std::vector<float> quad;
      Quad(quad, 0, 0, 1, 1, 0);
      Buffer(seatVao, seatMesh, quad, 3);
      Instances(seatInstances, packed);
      seatUniforms.Find(seatProgram);
      seatCount = GLsizei(packed.size() / 8);
    }
  }
  std::vector<float> mesh;
  constexpr int columns = 16, rows = 6;
  for (int y = 0; y < rows; ++y)
    for (int x = 0; x < columns; ++x)
      Quad(mesh, float(x) / columns, float(y) / rows, float(x + 1) / columns, float(y + 1) / rows,
           0);
  Quad(mesh, 0, 0, 1, 1, 1);
  flagVertices = GLsizei(mesh.size() / 3);
  Buffer(flagVao, flagMesh, mesh, 3);
  mesh.clear();
  constexpr int across = 72, up = 40;
  for (int y = 0; y < up; ++y)
    for (int x = 0; x < across; ++x)
      Quad(mesh, float(x) / across, float(y) / up, float(x + 1) / across, float(y + 1) / up, 0);
  for (int rope = 0; rope <= 8; rope += 2)
    Quad(mesh, rope / 8.f - .02f, 0, rope / 8.f + .02f, 1, 1);
  tifoVertices = GLsizei(mesh.size() / 3);
  Buffer(tifoVao, tifoMesh, mesh, 3);
  glBindVertexArray(0);
  return true;
}
void PlaceFlags(int quality, int importance) {
  std::vector<float> data;
  unsigned state = 0x2027u;
  auto random = [&state]() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return float(state & 0xffffu) / 65535.f;
  };
  auto add = [&](float x, float y, float z, float size, int kind, float yaw, float swing) {
    data.insert(data.end(), {x, y, z, size, random(), float(kind), yaw, swing});
  };
  // What the supporters of one side wave. A national team: the flag of the country (7, 8) and here
  // and there the UFG flag (6), no invented patterns; a club: its crest, its colours (0-2, 3-5)
  // and the UFG flag.
  auto kindOf = [&](int side) {
    const float r = random();
    const float ufgShare = importance > 0 ? .26f : .14f;
    if (r < ufgShare) return 6;
    const float badge = badgeKind[side > 0];
    if (badge > 1.5f || (badge > .5f && r < ufgShare + .42f)) return side > 0 ? 8 : 7;
    return (side > 0 ? 3 : 0) + int(random() * 2.99f);
  };
  // Bearers on the pitch first: they are drawn only before kick-off. The pole is in their hands
  // (the clip of tools/crowd/make_supporters.py).
  for (const auto& b : kFlagBearers) {
    const int side = b.x < 0 ? -1 : 1;
    const int own = badgeKind[side > 0] > .5f ? (side > 0 ? 8 : 7)
                                              : (side > 0 ? 3 : 0) + b.pattern;
    add(b.x + kPoleAhead * std::sin(b.yaw), b.y - kPoleAhead * std::cos(b.yaw),
        b.z + kPoleHeight, 3.1f, importance > 0 && b.x > -40.f ? 6 : own, b.yaw, .34f);
  }
  bearerCount = GLsizei(data.size() / 8);
  // The two 3D supporters with flags in each group of the front rows (match.cpp).
  const int groupColumns = crowdDetailColumns.load();
  if (groupColumns > 0)
    for (int side = -1; side <= 1; side += 2)
      for (float off : {-1.667f, 1.667f}) {
        if (std::fabs(off) > groupColumns * kSeatPitch * .5f) continue;
        const float x = side * kFanGroupX + off,
                    y = kFirstRowSide + kRowDepth + kFanDepth - kPoleAhead;
        add(x, y, kFirstFloor + kRowRise + kPoleHeight, 1.45f,
            badgeKind[side > 0] > .5f ? (side > 0 ? 8 : 7) : (side > 0 ? 3 : 0), 0.f, .30f);
      }
  // A flag in the hands of somebody on a step of the lower (upper) tier. depth: metres behind the
  // first row; end stands: x is the side of the pitch and `along` runs along the goal line.
  auto onStep = [&](bool endStand, float sign, float along, int row, bool upper, float size,
                    int kind) {
    const float first = (endStand ? kFirstRowEnd : kFirstRowSide) + (upper ? 14.8f : 0.f);
    const float depth = first + row * kRowDepth + kFanDepth - .30f;
    const float z = (upper ? 10.4f + .4f * row : kFirstFloor + kRowRise * row) + kPoleHeight;
    const float swing = .34f + .22f * random();
    if (endStand)
      add(sign * depth, along, z, size, kind, -sign * 1.5708f + .4f * (random() - .5f), swing);
    else
      add(along, sign * depth, z, size, kind, .4f * (random() - .5f), swing);
  };
  // The fan clubs: twelve to fifteen flags in every sector, spread over it (never two at one
  // spot), and one great flag carried over the heads.
  const int perSector = quality == 0 ? 8 : importance > 0 ? 15 : 12;
  for (int side = -1; side <= 1; side += 2) {
    for (int i = 0; i < perSector; ++i) {  // behind "their" goal
      float along = -25.f + 50.f * (i + .15f + .7f * random()) / perSector;
      const bool bannerHere = importance > 0 && (side < 0 || TifoAtBothEnds(importance));
      if (bannerHere) along = std::copysign(21.5f + 5.f * random(), along);
      onStep(true, float(side), along, 1 + int(random() * 16.f), false, 1.25f + .75f * random(),
             kindOf(side));
    }
    for (int i = 0; i < perSector; ++i) {  // the two blocks of the far stand
      const float along = side * (8.6f + 25.f * (i + .15f + .7f * random()) / perSector);
      onStep(false, 1.f, along, 3 + int(random() * 15.f), false, 1.15f + .6f * random(),
             kindOf(side));
    }
    const int own = badgeKind[side > 0] > .5f ? (side > 0 ? 8 : 7) : (side > 0 ? 3 : 0);
    // sheets: yaw makes F point away from the pitch
    const int row = 10;
    add(side * 28.f, kFirstRowSide + row * kRowDepth + kFanDepth,
        kFirstFloor + row * kRowRise + 2.12f, 6.2f, own, 0.f, -1.f);
    if (!(importance > 0 && (side < 0 || TifoAtBothEnds(importance))))
      add(side * (kFirstRowEnd + 9 * kRowDepth + kFanDepth), 0.f,
          kFirstFloor + 9 * kRowRise + 2.12f, 7.4f, own, -side * 1.5708f, -1.f);
  }
  // Everybody else: a few along the near stand, the corners and the upper tiers.
  const int density = (quality == 0 ? 1 : 2) + (importance > 0 ? 1 : 0);
  for (int i = 0; i < 7 * density; ++i) {
    const float along = -56.f + 112.f * random();
    onStep(false, -1.f, along, int(random() * 18.f), false, 1.f + .5f * random(),
           kindOf(along < 0 ? -1 : 1));
  }
  for (int i = 0; i < 8 * density; ++i) {
    const bool endStand = i % 2;
    const float sign = i % 4 < 2 ? 1.f : -1.f;
    const float along = (endStand ? 40.f : 58.f) * (2.f * random() - 1.f);
    if (endStand && importance > 0) continue;  // behind the banner
    onStep(endStand, sign, along, 1 + int(random() * 12.f), true, 1.1f + .6f * random(),
           kindOf(endStand ? int(sign) : along < 0 ? -1 : 1));
  }
  flagCount = GLsizei(data.size() / 8);
  glBindVertexArray(flagVao);
  Instances(flagInstances, data);
  glBindVertexArray(0);
}
void Colour(GLuint program, const char* name, unsigned packed) {
  // the scene is linear, the club colours are display values
  auto linear = [](unsigned v) { return std::pow(float(v & 255u) / 255.f, 2.2f); };
  glUniform3f(glGetUniformLocation(program, name), linear(packed >> 16), linear(packed >> 8),
              linear(packed));
}
}  // namespace

void DrawMobileCloth(const blunted::Matrix4& projection, const blunted::Matrix4& view,
                     bool evening, float timeSeconds, float matchSeconds) {
  if (clothFailed || !stadiumCloth.load()) return;
  if (!flagProgram && !InitializeCloth()) {
    clothFailed = true;
    return;
  }
  const int importance = matchImportance.load(), quality = graphicsQuality.load();
  if (badgeVersion != crowdBadges.version.load()) {
    LoadBadges();
    flagKey = -1;
  }
  const int key = (quality * 16 + importance) * 16 + crowdDetailColumns.load();
  if (key != flagKey) {
    flagKey = key;
    PlaceFlags(quality, importance);
  }
  if (!bannerTried) LoadBanner();  // the UFG flag is in the hands of some in every match
  const auto p = projection.GetTransposed(), v = view.GetTransposed();
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  if (seatCount > 0) {
    glUseProgram(seatProgram);
    seatUniforms.Set(p, v, timeSeconds, evening);
    Colour(seatProgram, "club", crowdHomePrimary.load());
    glBindVertexArray(seatVao);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, seatCount);
  }
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, bannerTexture);

  glUseProgram(flagProgram);
  flagUniforms.Set(p, v, timeSeconds, evening);
  Colour(flagProgram, "home1", crowdHomePrimary.load());
  Colour(flagProgram, "home2", crowdHomeSecondary.load());
  Colour(flagProgram, "away1", crowdAwayPrimary.load());
  Colour(flagProgram, "away2", crowdAwaySecondary.load());
  glUniform2f(glGetUniformLocation(flagProgram, "badges"), badgeKind[0], badgeKind[1]);
  glUniform1i(glGetUniformLocation(flagProgram, "homeBadge"), 1);
  glUniform1i(glGetUniformLocation(flagProgram, "awayBadge"), 2);
  for (int i = 0; i < 2; ++i) {
    glActiveTexture(GL_TEXTURE1 + i);
    glBindTexture(GL_TEXTURE_2D, badgeTexture[i]);
  }
  glActiveTexture(GL_TEXTURE0);
  glBindVertexArray(flagVao);
  const int first = flagBearersShown.load() ? 0 : bearerCount;
  glBindBuffer(GL_ARRAY_BUFFER, flagInstances);
  for (int i = 0; i < 2; ++i)
    glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                          reinterpret_cast<void*>((first * 8 + i * 4) * sizeof(float)));
  glDrawArraysInstanced(GL_TRIANGLES, 0, flagVertices, flagCount - first);

  if (importance > 0 && matchSeconds >= tifoStart.load()) {
    glUseProgram(tifoProgram);
    tifoUniforms.Set(p, v, timeSeconds, evening);
    glUniform1f(glGetUniformLocation(tifoProgram, "raise"),
                TifoRaise(matchSeconds - tifoStart.load()));
    glBindVertexArray(tifoVao);
    for (int side = -1; side <= 1; side += 2) {
      if (side > 0 && !TifoAtBothEnds(importance)) continue;
      glUniform4f(glGetUniformLocation(tifoProgram, "lower"), kTifoLowerX, kTifoLowerZ, kTifoWidth,
                  float(side));
      glUniform4f(glGetUniformLocation(tifoProgram, "upper"), kTifoUpperX, kTifoUpperZ, 0, 0);
      glUniform1f(glGetUniformLocation(tifoProgram, "side"), float(side));
      glDrawArrays(GL_TRIANGLES, 0, tifoVertices);
    }
  }
  glBindVertexArray(0);
  for (int i = 2; i >= 0; --i) {
    glActiveTexture(GL_TEXTURE0 + i);
    glBindTexture(GL_TEXTURE_2D, 0);
  }
  glUseProgram(0);
  glEnable(GL_CULL_FACE);
}

void DrawMobileFloodlights(const blunted::Matrix4& projection, const blunted::Matrix4& view,
                           bool evening, float timeSeconds) {
  if (beamFailed || !evening) return;
  if (!beamProgram) {
    beamProgram = Link(kBeamVertex, kBeamFragment);
    if (!beamProgram) {
      beamFailed = true;
      return;
    }
    beamUniforms.Find(beamProgram);
    const std::vector<float> quad = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
    Buffer(beamVao, beamMesh, quad, 2);
    std::vector<float> data;
    auto lampAt = [&](float x, float y, float z, blunted::Vector3 aim, float length, float glare) {
      aim.Normalize();
      if (length > 0)
        data.insert(data.end(), {x, y, z, 0.f, aim.coords[0], aim.coords[1], aim.coords[2], length});
      const blunted::Vector3 face = blunted::Vector3(-x, -y, -z * .6f).GetNormalized(0);
      data.insert(data.end(), {x, y, z, 1.f, face.coords[0], face.coords[1], face.coords[2], glare});
    };
    // Lamp clusters under the front edge of the roof (x +-70, y +-50, 29 m) all round the ground.
    for (int side = -1; side <= 1; side += 2) {
      for (int i = 0; i < 8; ++i) {
        const float x = -56.f + 16.f * i;
        lampAt(x, side * 49.6f, 28.6f, blunted::Vector3(-x * .10f, -side * 9.f, -26.f), 26.f, 5.0f);
      }
      for (int i = 0; i < 5; ++i) {
        const float y = -32.f + 16.f * i;
        lampAt(side * 69.6f, y, 28.6f, blunted::Vector3(-side * 9.f, -y * .10f, -26.f), 26.f, 5.0f);
      }
      // the big racks over the side stands
      for (float x : {-45.f, -22.f, 22.f, 45.f})
        for (int k = -1; k <= 1; k += 2)
          lampAt(x + k * 3.f, side * 49.7f, 38.3f, blunted::Vector3(-x * .5f, -side * 30.f, -30.f),
                 k > 0 ? 34.f : 0.f, 5.2f);
    }
    beamCount = GLsizei(data.size() / 8);
    Instances(beamInstances, data);
    glBindVertexArray(0);
  }
  const auto p = projection.GetTransposed(), v = view.GetTransposed();
  glUseProgram(beamProgram);
  beamUniforms.Set(p, v, timeSeconds, true);
  // rain and mist carry more light
  glUniform1f(glGetUniformLocation(beamProgram, "strength"), 1.f + .5f * rainIntensity.load());
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  glBindVertexArray(beamVao);
  glDrawArraysInstanced(GL_TRIANGLES, 0, 6, beamCount);
  glBindVertexArray(0);
  glUseProgram(0);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
}
}  // namespace ufg
