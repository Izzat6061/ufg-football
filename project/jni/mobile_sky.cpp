// UFG_MODIFIED_NOTICE: Procedural sky for UFG Football Android, 2026-12-02.
#include "mobile_sky.hpp"
#include "mobile_runtime.hpp"
#include <GLES3/gl3.h>
#include <SDL.h>
namespace ufg {
namespace {
GLuint program = 0, vao = 0;
GLint projectionLocation = -1, viewLocation = -1, eveningLocation = -1, timeLocation = -1,
      overcastLocation = -1, encodeLocation = -1;
GLuint Compile(GLenum type, const char* source) {
  GLuint shader = glCreateShader(type);
  glShaderSource(shader, 1, &source, nullptr);
  glCompileShader(shader);
  GLint ok = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[512] = {};
    glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
    SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Sky shader: %s", log);
    glDeleteShader(shader);
    return 0;
  }
  return shader;
}
const char* kVertex = R"(#version 300 es
out vec2 ndc;
void main(){
  vec2 p=vec2(gl_VertexID==1?3.0:-1.0,gl_VertexID==2?3.0:-1.0);
  ndc=p;
  gl_Position=vec4(p,1.0,1.0); // far plane: only pixels nothing else covered
})";
const char* kFragment = R"(#version 300 es
precision highp float;
in vec2 ndc;
uniform mat4 projectionMatrix;
uniform mat4 viewMatrix;
uniform float evening;
uniform float skytime;
uniform float overcast;
uniform float encode;
out vec4 color;
float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float noise(vec2 p){
  vec2 i=floor(p),f=fract(p);f=f*f*(3.0-2.0*f);
  return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);
}
float fbm(vec2 p){float v=0.0,a=.5;for(int k=0;k<4;k++){v+=a*noise(p);p=p*2.03+vec2(17.0,9.0);a*=.5;}return v;}
// 2027.50: the floodlight racks' light scattered in the night air, as in mobile.frag
// (ufgNightAir): halos around the racks over the roofs and a lit veil above the stadium.
float rackScatter(vec3 e,vec3 d,float len,vec3 p){
  vec3 v=p-e;float tc=dot(v,d);float h2=max(dot(v,v)-tc*tc,.35);float h=sqrt(h2);
  return atan(len*h,h2-(len-tc)*tc)/h;  // one atan for the two of mobile.frag 2027.50
}
vec3 nightAir(vec3 e,vec3 d,float len){
  float s=0.0;
  for(int i=0;i<8;i++){
    float x=(i&3)==0?-45.0:((i&3)==1?-22.0:((i&3)==2?22.0:45.0));
    float y=i<4?50.0:-50.0;
    s+=rackScatter(e,d,len,vec3(x-3.0,y-.4,38.3))+rackScatter(e,d,len,vec3(x+3.0,y-.4,38.3));
  }
  return vec3(.80,.88,1.0)*s;
}
void main(){
  vec3 eye=vec3(ndc.x/projectionMatrix[0][0],ndc.y/projectionMatrix[1][1],-1.0);
  vec3 dir=normalize(transpose(mat3(viewMatrix))*eye);
  float up=clamp(dir.z,-0.2,1.0);
  vec3 c;
  if(evening>.5){
    // Night (2027.48): never coal-black over a floodlit stadium - a deep navy zenith, a
    // lighter blue-grey haze lit by the floodlights over the roofs, and only the brightest
    // stars through the light pollution.
    vec3 zenith=vec3(.0026,.0060,.026),horizon=vec3(.0085,.0150,.050);  // 2027.54: deep navy
    c=mix(horizon,zenith,pow(clamp(up*1.5,0.0,1.0),.50));
    c+=vec3(.008,.014,.036)*exp(-max(up,0.0)*5.5);
    vec2 sp=dir.xy/max(dir.z,.08)*90.0;
    float star=step(.9985,hash(floor(sp)))*smoothstep(.25,.55,up);
    c+=vec3(.45,.50,.62)*star*(.5+.5*sin(skytime*1.7+hash(floor(sp)+3.0)*30.0));
    vec3 camPos=-(transpose(mat3(viewMatrix))*viewMatrix[3].xyz);
    // a bright halo hugging each rack (squared: it falls off within a few degrees) and a faint
    // cool veil of lit haze over the stadium; the rest of the sky stays deep night blue.
    float a=dot(nightAir(camPos,dir,600.0),vec3(.333));
    float halo=max(a-.9,0.0);
    c+=vec3(.80,.88,1.0)*.10*halo*halo+vec3(.05,.12,.34)*.016*a;
  }else{
    // Day: Rayleigh-like gradient, bright hazy horizon, sun glow, slow fair-weather clouds.
    vec3 zenith=vec3(.090,.205,.500),horizon=vec3(.470,.570,.690);
    c=mix(horizon,zenith,pow(clamp(up*1.25,0.0,1.0),.45));
    vec3 sun=normalize(vec3(-.42,.30,.86));
    float mu=max(dot(dir,sun),0.0);
    c+=vec3(1.0,.86,.62)*(pow(mu,320.0)*4.0+pow(mu,12.0)*.22);
    if(up>0.02){
      vec2 uv=dir.xy/(dir.z+.12)*1.6+vec2(skytime*.006,skytime*.0025);
      float cloud=smoothstep(.48,.80,fbm(uv));
      vec3 lit=mix(vec3(.80,.82,.86),vec3(1.0,.97,.92),pow(mu,4.0));
      c=mix(c,lit,cloud*.78*smoothstep(.02,.20,up));
    }
  }
  // Rain: a low, even overcast replaces sun and blue sky.
  if(overcast>0.0){
    vec3 grey=evening>.5?vec3(.020,.022,.030):mix(vec3(.30,.32,.35),vec3(.20,.22,.25),clamp(up,0.0,1.0));
    vec2 uv=dir.xy/(abs(dir.z)+.12)*1.2+vec2(skytime*.01,0.0);
    grey*=.85+.3*fbm(uv);
    c=mix(c,grey,clamp(overcast*1.3,0.0,1.0));
  }
  // Dither against 8-bit banding in the long, dark gradients.
  c+=(hash(gl_FragCoord.xy)-.5)*(evening>.5?.0016:.0035);
  c=max(c,0.0);
  // 2027.54: a linear window surface shows raw values - the sky was nearly black (and the day
  // sky far too dark) on phones without an sRGB surface; mobile.frag encodes there as well.
  if(encode>.5)c=mix(1.055*pow(max(c,vec3(1e-5)),vec3(1.0/2.4))-.055,c*12.92,vec3(lessThanEqual(c,vec3(.0031308))));
  color=vec4(c,1.0);
})";
bool Initialize() {
  GLuint a = Compile(GL_VERTEX_SHADER, kVertex), b = Compile(GL_FRAGMENT_SHADER, kFragment);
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
  eveningLocation = glGetUniformLocation(program, "evening");
  timeLocation = glGetUniformLocation(program, "skytime");
  overcastLocation = glGetUniformLocation(program, "overcast");
  encodeLocation = glGetUniformLocation(program, "encode");
  glGenVertexArrays(1, &vao);
  return true;
}
bool failed = false;
}  // namespace
void DrawMobileSky(const blunted::Matrix4& projection, const blunted::Matrix4& view, bool evening,
                   float timeSeconds) {
  if (failed)
    return;
  if (!program && !Initialize()) {
    failed = true;  // keep the clear colour
    return;
  }
  glUseProgram(program);
  const auto p = projection.GetTransposed(), v = view.GetTransposed();
  glUniformMatrix4fv(projectionLocation, 1, GL_FALSE, p.elements);
  glUniformMatrix4fv(viewLocation, 1, GL_FALSE, v.elements);
  glUniform1f(eveningLocation, evening ? 1.f : 0.f);
  glUniform1f(timeLocation, timeSeconds);
  glUniform1f(overcastLocation, rainIntensity.load());
  glUniform1f(encodeLocation, surfaceNeedsEncoding.load() ? 1.f : 0.f);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  glBindVertexArray(vao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindVertexArray(0);
  glUseProgram(0);
  glEnable(GL_CULL_FACE);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
}
namespace {
GLuint rainProgram = 0, rainVao = 0;
GLint rainIntensityLocation = -1, rainTimeLocation = -1;
bool rainFailed = false;
const char* kRainFragment = R"(#version 300 es
precision mediump float;
in vec2 ndc;
uniform float intensity;
uniform float raintime;
out vec4 color;
float hash(float n){return fract(sin(n)*43758.5453);}
float layer(vec2 uv,float scale,float speed,float length_,float seed){
  // 2027: broadcast rain - hair-thin, motion-blurred streaks that fade along their length,
  // instead of thick white bars over a white veil (it looked like a cartoon).
  uv.x+=uv.y*.10;                       // slight wind slant
  float column=floor(uv.x*scale);
  float r=hash(column*12.9898+seed);
  if(r>.45)return 0.0;                  // sparse columns
  float y=fract(uv.y*.55+raintime*speed*(.85+.3*r)+r*7.0);
  float x=fract(uv.x*scale)-.5;
  float core=smoothstep(.022,.0,abs(x));
  float tail=smoothstep(0.0,length_,y)*(1.0-smoothstep(length_*.9,length_*1.25,y));
  return core*tail*tail;
}
void main(){
  vec2 uv=ndc*.5+.5;
  float s=layer(uv,110.0,2.3,.16,1.0)*.55+layer(uv*1.6,170.0,3.0,.12,7.0)*.35+layer(uv*2.4,260.0,3.8,.09,3.0)*.22;
  // Brighter against the dark top of the frame (stands), barely visible over the turf.
  float backdrop=mix(.55,1.0,smoothstep(.35,.85,uv.y));
  color=vec4(vec3(.82,.85,.90),min(.24,s*.30*intensity*backdrop));
})";
}  // namespace
void DrawMobileRain(float intensity, float timeSeconds) {
  if (intensity <= .01f || rainFailed)
    return;
  if (!rainProgram) {
    GLuint a = Compile(GL_VERTEX_SHADER, kVertex), b = Compile(GL_FRAGMENT_SHADER, kRainFragment);
    if (a && b) {
      rainProgram = glCreateProgram();
      glAttachShader(rainProgram, a);
      glAttachShader(rainProgram, b);
      glLinkProgram(rainProgram);
      GLint ok = 0;
      glGetProgramiv(rainProgram, GL_LINK_STATUS, &ok);
      if (!ok) {
        glDeleteProgram(rainProgram);
        rainProgram = 0;
      }
    }
    if (a)
      glDeleteShader(a);
    if (b)
      glDeleteShader(b);
    if (!rainProgram) {
      rainFailed = true;
      return;
    }
    rainIntensityLocation = glGetUniformLocation(rainProgram, "intensity");
    rainTimeLocation = glGetUniformLocation(rainProgram, "raintime");
    glGenVertexArrays(1, &rainVao);
  }
  glUseProgram(rainProgram);
  glUniform1f(rainIntensityLocation, intensity);
  glUniform1f(rainTimeLocation, timeSeconds);
  glDisable(GL_DEPTH_TEST);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glBindVertexArray(rainVao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindVertexArray(0);
  glUseProgram(0);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
}
void DrawMobileDip(float amount) {
  static GLuint program = 0, vao = 0;
  static GLint location = -1;
  static bool failed = false;
  if (amount <= .004f || failed)
    return;
  if (!program) {
    const char* fragment = "#version 300 es\nprecision mediump float;\nuniform float amount;\nout vec4 "
                           "color;\nvoid main(){color=vec4(0.0,0.0,0.0,amount);}";
    GLuint a = Compile(GL_VERTEX_SHADER, kVertex), b = Compile(GL_FRAGMENT_SHADER, fragment);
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
      return;
    }
    location = glGetUniformLocation(program, "amount");
    glGenVertexArrays(1, &vao);
  }
  glUseProgram(program);
  glUniform1f(location, amount > 1.f ? 1.f : amount);
  glDisable(GL_DEPTH_TEST);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glBindVertexArray(vao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindVertexArray(0);
  glUseProgram(0);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
}
}  // namespace ufg
