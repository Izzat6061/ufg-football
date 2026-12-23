// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_metrics.hpp"
#include "mobile_material_shader.hpp"
#include "mobile_mesh_lod.hpp"
#include <tuple>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../../../../../../project/vendor/meshoptimizer/allocator.cpp"
#include "../../../../../../project/vendor/meshoptimizer/vcacheoptimizer.cpp"
#include "../../../../../../project/vendor/meshoptimizer/simplifier.cpp"
#ifdef __ANDROID__
#include "mobile_pacing.hpp"
#endif
#include "systems/graphics/mobile_render_policy.hpp"
// Copyright 2019 Google LLC & Bastiaan Konings
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//     http://www.apache.org/licenses/LICENSE-2.0
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.


#include "opengl_renderer3d.hpp"
#ifdef __ANDROID__
#include "systems/graphics/mobile_player_visual.hpp"
#include "systems/graphics/mobile_player_detail.hpp"
#endif
#ifdef __ANDROID__
#include "mobile_runtime.hpp"
#include "mobile_canvas.hpp"
#include "../mobile_turf_map.hpp"
#include "onthepitch/mobilecrowd.hpp"
#include "onthepitch/mobiletraining.hpp"
#endif

#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl3.h>
#include <OpenGL/gl3ext.h>
#elif defined(__ANDROID__)
#include <GLES3/gl3.h>
#include <GLES3/gl3ext.h>
#include <GLES3/gl32.h>
#ifndef GL_FRAMEBUFFER_SRGB
#define GL_FRAMEBUFFER_SRGB 0x8DB9
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#include "systems/graphics/mobile_context_policy.hpp"
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif
#ifndef GL_RGB16
#define GL_RGB16 GL_RGB16F
#endif
#ifndef GL_RGBA16
#define GL_RGBA16 GL_RGBA16F
#endif
#ifndef GL_DEPTH_COMPONENT32
#define GL_DEPTH_COMPONENT32 GL_DEPTH_COMPONENT32F
#endif
#ifndef GL_FRONT_LEFT
#define GL_FRONT_LEFT GL_BACK
#endif
#ifndef GL_BACK_LEFT
#define GL_BACK_LEFT GL_BACK
#endif
typedef double GLclampd;
typedef double GLdouble;
#else
#include <SDL2/SDL_opengl.h>
#endif

#include <cmath>
#include <filesystem>
#include <vector>

#include <SDL2/SDL.h>

#include "../resources/texture.hpp"
#include "base/geometry/aabb.hpp"
#include "base/geometry/trianglemeshutils.hpp"
#include "base/log.hpp"
#include "base/math/bluntmath.hpp"
#include "base/sdl_surface.hpp"
#include "base/texture_upload_surface.hpp"
#include "base/utils.hpp"
#include "managers/environmentmanager.hpp"
#include "managers/usereventmanager.hpp"
#include "types/command.hpp"

#ifdef WIN32
#include <wingdi.h>
#endif

namespace blunted {

struct GLfunctions {
#undef APIENTRY
#undef APIENTRYP
#define APIENTRY
#define APIENTRYP *
#define SDL_PROC(ret, func, params) ret (*func) params;
#include "sdl_glfuncs.h"
#undef SDL_PROC
};

GLfunctions mapping;

#ifdef __ANDROID__
void MobileGLMessage(GLenum source,GLenum type,GLuint id,GLenum severity,GLsizei length,const GLchar* message,const void*) {
  static std::atomic<int> reports{0};
  if(type==0x824c && reports.fetch_add(1)<32)
    Log(e_Error,"MobileGPU","Driver",std::string(message,length));
}
// RGBA8 fallback keeps ES 3.0 devices without float render targets playable.
bool mobilePackedBuffers = false;
#ifdef __ANDROID__
Matrix4 mobileMaterialProjection,mobileMaterialView;
struct MobileSkinSource {std::vector<float> vertices;std::vector<unsigned> indices;};
struct MobileSkinLodBuffer {GLuint buffer=0;int count=0;float error=0;};
std::map<int,MobileSkinSource> mobileSkinSources;
std::map<std::tuple<int,int,int>,MobileSkinLodBuffer> mobileSkinLods;
// 2027.62: the 3D supporters, from the whole mesh to the one for the far side of the ground.
std::map<int,std::array<MobileSkinLodBuffer,ufg::kFanLods>> mobileFanLods;
// 2027.34 planar sun shadows: the skinned chunks drawn by the last full colour pass (the queue
// entries stay alive until the frame's overlays are drawn), replayed flattened onto the turf.
struct MobileShadowChunk {const VertexBufferQueueEntry* entry;VertexBuffer* buffer;int boundVao,start,count;};
std::vector<MobileShadowChunk> mobileShadowChunks;
// 2027.59: every near player has a square of his own in one depth picture, drawn from the sun.
struct MobileSelfShadow {Vector3 center;float x,y,size,strength;};
std::map<const VertexBufferQueueEntry*,MobileSelfShadow> mobileSelfShadows;
GLuint selfShadowTexture=0,selfShadowBuffer=0;
bool selfShadowReady=false;
constexpr int kSelfShadowSize=1024;
// 2027.59 SSAA: with 2x or 4x MSAA on the surface the colour of a player is computed for every
// sample, not once a pixel (GL_SAMPLE_SHADING, ES 3.2 or OES_sample_shading); the rest of the
// picture keeps the plain MSAA.
constexpr GLenum kSampleShading=0x8C36;
using MinSampleShading=void(*)(GLfloat);
MinSampleShading minSampleShading=nullptr;
bool sampleShadingOn=false;
float sampleShadingShare=0.f;
// `height`: of the player on the picture, pixels; 0 for everything that is not a player.
void SampleShading(float height){
  const float share=minSampleShading&&height>0.f?ufg::PlayerSampleShare(ufg::playerDetailLevel.load(),height):0.f;
  const bool on=share>0.f;
  if(on&&share!=sampleShadingShare){sampleShadingShare=share;minSampleShading(share);}
  if(on!=sampleShadingOn){sampleShadingOn=on;if(on)glEnable(kSampleShading);else glDisable(kSampleShading);}
}
void ClearMobileSkinLod(int vao){
  for(auto i=mobileFanLods.begin();i!=mobileFanLods.end();){
    if(vao<0||i->first==vao){for(auto& lod:i->second)if(lod.buffer)glDeleteBuffers(1,&lod.buffer);i=mobileFanLods.erase(i);}else ++i;
  }
  for(auto i=mobileSkinLods.begin();i!=mobileSkinLods.end();){
    if(vao<0||std::get<0>(i->first)==vao){if(i->second.buffer)glDeleteBuffers(1,&i->second.buffer);i=mobileSkinLods.erase(i);}else ++i;
  }
  if(vao<0)mobileSkinSources.clear();else mobileSkinSources.erase(vao);
}
#endif
bool mobileManualGamma = true;
template<typename T> T GlesNoopResult() { return T{}; }
template<> void GlesNoopResult<void>() {}
bool IsGlesLegacyFunction(const std::string& name) {
  static const char* legacy[] = {
    "glBegin", "glEnd", "glColor3f", "glColor4f", "glColorMaterial",
    "glLightfv", "glLoadIdentity", "glLoadMatrixf", "glMaterialfv", "glMateriali",
    "glMatrixMode", "glNormal3f", "glOrtho", "glPolygonMode", "glPopAttrib",
    "glPopClientAttrib", "glPopMatrix", "glPushAttrib", "glPushClientAttrib",
    "glPushMatrix", "glShadeModel", "glTexCoord2f", "glTexCoord3f", "glTexEnvf",
    "glTranslatef", "glVertex2f", "glVertex2i", "glVertex3f", "glBindFragDataLocation"
  };
  for (const auto* candidate : legacy) if (name == candidate) return true;
  return false;
}
#endif


namespace {

SDL_Surface* CreateFallbackNoiseSurface() {
  SDL_Surface* surface = CreateSDLSurface(2, 2);
  if (!surface) {
    return nullptr;
  }

  SDL_LockSurface(surface);
  sdl_putpixel(surface, 0, 0, SDL_MapRGB(surface->format, 96, 96, 96));
  sdl_putpixel(surface, 1, 0, SDL_MapRGB(surface->format, 160, 160, 160));
  sdl_putpixel(surface, 0, 1, SDL_MapRGB(surface->format, 192, 192, 192));
  sdl_putpixel(surface, 1, 1, SDL_MapRGB(surface->format, 128, 128, 128));
  SDL_UnlockSurface(surface);

  return surface;
}

}  // namespace

OpenGLRenderer3D::OpenGLRenderer3D()
    : context(nullptr), window(nullptr), contextIsActive(true), noiseTexID(-1) {
  const char* capturePath = SDL_getenv("GF_CAPTURE_DIRECTORY");
  if (capturePath) captureDirectory = capturePath;
  FOV = 45;
  overallBrightness = 128;

  _cache_activeTextureUnit = -1;

  currentShader = shaders.end();

  // SetPriorityClass(thread.native_handle(), HIGH_PRIORITY_CLASS);
};

OpenGLRenderer3D::~OpenGLRenderer3D(){
#ifdef __ANDROID__
  ufg::DestroyMobilePacing();
#endif
};

#if defined(__ANDROID__) && !defined(__aarch64__) && !defined(__arm__)
// PC preview only (tools/film): the film of the trailer, every frame of it, into a program
// (UFG_FILM_PIPE, for instance ffmpeg reading raw rgba); UFG_FILM_FRAMES=<first>:<last>:<step>.
static void DumpFilm(SDL_Window* window) {
  static const char* const command = std::getenv("UFG_FILM_PIPE");
  if (!command || !ufg::filmRecording.load())
    return;
  static int first = 0, last = 1 << 30, step = 1;
  static FILE* const pipe = [&] {
    if (const char* frames = std::getenv("UFG_FILM_FRAMES"))
      std::sscanf(frames, "%d:%d:%d", &first, &last, &step);
    ufg::filmWritten.store(first);
    return popen(command, "w");
  }();
  if (!pipe || ufg::filmFrame.load() != ufg::filmWritten.load())
    return;
  int w = 0, h = 0;
  SDL_GL_GetDrawableSize(window, &w, &h);
  static std::vector<unsigned char> pixels;
  pixels.resize(size_t(w) * h * 4);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
  for (int y = h - 1; y >= 0; y--)
    std::fwrite(pixels.data() + size_t(y) * w * 4, 4, size_t(w), pipe);
  ufg::filmWritten.fetch_add(step);
  if (ufg::filmWritten.load() > last) {
    pclose(pipe);
    std::_Exit(0);
  }
}
#endif

void OpenGLRenderer3D::SwapBuffers() {
  ufg::metrics::Scope metric(ufg::metrics::Swap);
#ifdef __ANDROID__
  ufg::DrawControlCanvas(context_width,context_height);
  _cache_activeTextureUnit=-1; // Direct GLES overlay ends on texture unit zero.
#if !defined(__aarch64__) && !defined(__arm__)
  DumpFilm(window);
#endif
#endif
  CaptureFrame();
#ifdef __ANDROID__
  // glGetError can flush the driver queue on some Android GLES drivers.
  // Keep it for explicit diagnostic builds, never the release frame loop.
  static const bool gpuDiagnostics = SDL_getenv("UFG_PROFILE_RENDER") != nullptr;
  if (gpuDiagnostics) {
    const GLenum error = mapping.glGetError();
    if (error != GL_NO_ERROR) {
      ufg::renderError.store(error);
      static unsigned int reports = 0;
      if (reports++ < 8) Log(e_Warning, "MobileRenderer", "Swap", "GLES error " + std::to_string(error));
    }
  }
#endif
#ifdef __ANDROID__
  // 2027.39: a paused match under a menu presents three more frames, then keeps the last one on
  // the surface (no render, no swap) and idles at ~30 Hz until the menu closes.
  if(ufg::mobileFreezeFrame.load()){
    if(ufg::mobileFrozenFrames.load()>=3){SDL_Delay(33);return;}
    ufg::mobileFrozenFrames.fetch_add(1);
  }else ufg::mobileFrozenFrames.store(0);
  const bool live=ufg::mobilePlaying.load()||ufg::mobileLiveScene.load();
  ufg::PresentMobileFrame(window,live?ufg::targetFps.load():30);
#if defined(__aarch64__) || defined(__arm__)
  {  // 2027.59: 60 fps come first, the finest detail of the players second.
    static ufg::PlayerDetailGovernor governor;
    static Uint64 before=0;
    const Uint64 now=SDL_GetPerformanceCounter();
    const float interval=before?float(double(now-before)*1000./double(SDL_GetPerformanceFrequency())):1000.f;
    before=now;
    ufg::playerDetailLevel.store(governor.Frame(interval,1000.f/std::max(1,ufg::targetFps.load()),live));
  }
#else
  static const char* const detail=std::getenv("UFG_PLAYER_DETAIL");  // preview and tests on a PC
  if(detail)ufg::playerDetailLevel.store(std::atoi(detail));
#endif
#else
  SDL_GL_SwapWindow(window);
#endif
#ifdef __ANDROID__
  int bw=0,bh=0;SDL_GL_GetDrawableSize(window,&bw,&bh);
  if(bw>0&&bh>0&&(bw!=context_width||bh!=context_height)){
    const float sx=bw/static_cast<float>(context_width),sy=bh/static_cast<float>(context_height);
    for(auto& view:views){
      view.x=std::lround(view.x*sx);view.y=std::lround(view.y*sy);
      view.width=std::lround(view.width*sx);view.height=std::lround(view.height*sy);
      view.renderWidth=view.width;view.renderHeight=view.height;
    }
    context_width=bw;context_height=bh;
    Log(e_Notice,"MobileSurface","Resize",std::to_string(bw)+"x"+std::to_string(bh));
  }
  ufg::presentedFrames.fetch_add(1,std::memory_order_relaxed);
  if(ufg::metrics::kOverlayBuild){
    // Refreshed every second: GPU, drawable size, quality/FPS settings, MSAA.
    static unsigned long overlayFrame=0;
    if(overlayFrame++%60==0){
      GLint samples=0;glGetIntegerv(GL_SAMPLES,&samples);
      const char* gpu=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
      const int quality=ufg::graphicsQuality.load();
      ufg::metrics::SetDeviceText(std::string(gpu?gpu:"?")+" | "+std::to_string(bw)+"x"+
          std::to_string(bh)+" | quality "+(quality==2?"high":quality==1?"balanced":"light")+
          " | target "+std::to_string(ufg::targetFps.load())+" fps | MSAA "+std::to_string(samples));
    }
  }
#endif
  ufg::metrics::Report();
}

void OpenGLRenderer3D::CaptureFrame() {
  // Bound disk use and avoid per-frame GPU stalls. Captures include the HUD.
  // Optional GF_CAPTURE_INTERVAL_MS / GF_CAPTURE_MAX for camera reviews (defaults 2000 / 60).
  static const Uint32 interval = SDL_getenv("GF_CAPTURE_INTERVAL_MS")
                                     ? Uint32(std::atoi(SDL_getenv("GF_CAPTURE_INTERVAL_MS")))
                                     : 2000u;
  static const int maximum =
      SDL_getenv("GF_CAPTURE_MAX") ? std::atoi(SDL_getenv("GF_CAPTURE_MAX")) : 60;
  if (captureDirectory.empty() || captureCount >= maximum) return;
  const Uint32 now = SDL_GetTicks();
  if (captureCount != 0 && now - lastCaptureTime < interval) return;
  lastCaptureTime = now;

  int width = 0, height = 0;
  SDL_GL_GetDrawableSize(window, &width, &height);
  if (width <= 0 || height <= 0) return;
  std::error_code error;
  std::filesystem::create_directories(captureDirectory, error);
  if (error) {
    Log(e_Warning, "OpenGLRenderer3D", "CaptureFrame", error.message());
    captureDirectory.clear();
    return;
  }
  SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 24,
                                                       SDL_PIXELFORMAT_RGB24);
  if (!surface) {
    Log(e_Warning, "OpenGLRenderer3D", "CaptureFrame", SDL_GetError());
    captureDirectory.clear();
    return;
  }

  GLint framebuffer, alignment, readBuffer;
  mapping.glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &framebuffer);
  mapping.glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
  mapping.glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
  mapping.glGetIntegerv(GL_READ_BUFFER, &readBuffer);
  mapping.glReadBuffer(GL_BACK);
  mapping.glPixelStorei(GL_PACK_ALIGNMENT, 4);
  mapping.glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, surface->pixels);
  mapping.glPixelStorei(GL_PACK_ALIGNMENT, alignment);
  mapping.glReadBuffer(readBuffer);
  mapping.glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);

  // OpenGL's origin is bottom-left; image rows start at the top.
  auto* pixels = static_cast<Uint8*>(surface->pixels);
  for (int y = 0; y < height / 2; ++y) {
    Uint8* top = pixels + y * surface->pitch;
    Uint8* bottom = pixels + (height - 1 - y) * surface->pitch;
    for (int x = 0; x < surface->pitch; ++x) std::swap(top[x], bottom[x]);
  }
  const std::string filename = (std::filesystem::path(captureDirectory) /
      ("frame-" + int_to_str(captureCount++) + ".png")).string();
  if (IMG_SavePNG(surface, filename.c_str()) != 0) {
    Log(e_Warning, "OpenGLRenderer3D", "CaptureFrame", IMG_GetError());
    captureDirectory.clear();
  } else {
    Log(e_Notice, "OpenGLRenderer3D", "CaptureFrame", filename);
  }
  SDL_FreeSurface(surface);
}

void OpenGLRenderer3D::SetMatrix(const std::string& shaderUniformName, const Matrix4& matrix) {
  SetUniformMatrix4(currentShader->first, shaderUniformName, matrix);
}

// void OpenGLRenderer3D::RenderOverlay2D(MessageQueue<Overlay2DQueueEntry> &overlay2DQueue) {
void OpenGLRenderer3D::RenderOverlay2D(const std::vector<Overlay2DQueueEntry>& overlay2DQueue) {
#ifdef __ANDROID__
  if (!ufg::mobilePlaying.load()) return; // Opaque native Canvas owns every menu.
#endif
  assert(context);

  if (overlay2DQueue.empty()) {
    return;
  }

  mapping.glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  mapping.glEnable(GL_BLEND);
  mapping.glDisable(GL_DEPTH_TEST);
  SetDepthMask(false);
  mapping.glDisable(GL_CULL_FACE);

  UseShader("overlay");

  // VK: TODO: check window size instead?
  Matrix4 orthoMatrix = CreateOrthoMatrix(0.0f, static_cast<real>(overlayLogicalWidth?overlayLogicalWidth:context_width),
                                          static_cast<real>(overlayLogicalHeight?overlayLogicalHeight:context_height), 0.0f, 0.1f, 10.0f);
  SetMatrix("projection", orthoMatrix);

  mapping.glBindVertexArray(overlayBuffer.vertexArrayID);
  SetTextureUnit(0);

  for (const auto& queueEntry : overlay2DQueue) {
    if (!queueEntry.texture) {
      continue;
    }
#ifdef __ANDROID__
    // Canvas presents the same live engine notification beside the scoreboard.
    // Suppress only its desktop image; retain player HUDs and all match logic.
    if (queueEntry.texture->GetIdentString() == "game_messages") continue;
#endif

    Matrix4 modelMatrix(MATRIX4_IDENTITY);
    modelMatrix.SetTranslation(Vector3(static_cast<real>(queueEntry.position[0]),
                                       static_cast<real>(queueEntry.position[1]), -1.0f));
    modelMatrix.SetScale(Vector3(static_cast<real>(queueEntry.size[0]),
                                 static_cast<real>(queueEntry.size[1]), 1.0f));
    SetMatrix("model", modelMatrix);

    BindTexture(queueEntry.texture->GetResource()->GetID());
    mapping.glDrawArrays(GL_TRIANGLES, 0, 6);
  }

  mapping.glBindVertexArray(0);

  mapping.glEnable(GL_DEPTH_TEST);
  mapping.glEnable(GL_CULL_FACE);
  SetDepthMask(true);
  mapping.glDisable(GL_BLEND);
}

void OpenGLRenderer3D::RenderOverlay2D() {
  assert(context);

  Matrix4 orthoMatrix = CreateOrthoMatrix(-1, 1, -1, 1, 0.0f, 1.0f);
  SetMatrix("orthoProjectionMatrix", orthoMatrix);
  Matrix4 viewMatrix(MATRIX4_IDENTITY);
  viewMatrix.SetTranslation(Vector3(0, 0, -0.5f));
  SetMatrix("orthoViewMatrix", viewMatrix);

  SetCullingMode(e_CullingMode_Off);

  SetTextureUnit(4);  // noise
  BindTexture(noiseTexID);
  SetTextureUnit(0);

  mapping.glBindVertexArray(quadBuffer.vertexArrayID);
  mapping.glDrawArrays(GL_TRIANGLES, 0, 6);
  mapping.glBindVertexArray(0);

  // unbind noise
  SetTextureUnit(4);
  BindTexture(0);

  SetCullingMode(e_CullingMode_Back);
}

void drawSphere(float r, int lats, int longs) {
  // Never called (because light.type is always set to 0) and uses deprecated methods.
  // Possible implementation, that uses modern OpenGl can be found here:
  // https://gist.github.com/zwzmzd/0195733fa1210346b00d
  /*
    int i, j;
    for (i = 0; i <= lats; i++) {
      float lat0 = pi * (-0.5 + (float) (i - 1) / lats);
      float z0 = std::sin(lat0);
      float zr0 = std::cos(lat0);

      float lat1 = pi * (-0.5 + (float) i / lats);
      float z1 = std::sin(lat1);
      float zr1 = std::cos(lat1);

      mapping.glBegin(GL_QUAD_STRIP);
      for (j = 0; j <= longs; j++) {
          float lng = 2 * pi * (float) (j - 1) / longs;
          float x = std::cos(lng);
          float y = std::sin(lng);

          mapping.glNormal3f(x * zr0, y * zr0, z0);
          mapping.glVertex3f(x * zr0 * r, y * zr0 * r, z0 * r);
          mapping.glNormal3f(x * zr1, y * zr1, z1);
          mapping.glVertex3f(x * zr1 * r, y * zr1 * r, z1 * r);
      }
      mapping.glEnd();
    }
   */
}

void OpenGLRenderer3D::RenderLights(std::deque<LightQueueEntry>& lightQueue,
                                    const Matrix4& projectionMatrix, const Matrix4& viewMatrix) {
  Vector3 cameraPos = viewMatrix.GetInverse().GetTranslation();

  SetUniformFloat3(currentShader->first, "cameraPosition", cameraPos.coords[0], cameraPos.coords[1],
                   cameraPos.coords[2]);

  std::deque<LightQueueEntry>::iterator lightIter = lightQueue.begin();

  while (lightIter != lightQueue.end()) {
    const LightQueueEntry& light = (*lightIter);

    // todo: add light types SetUniformInt("lighting", "lightType", (int)light.type);

    // bind shadow map
    SetUniformInt(currentShader->first, "has_shadow", (int)light.hasShadow);
    if (light.hasShadow) {
      SetTextureUnit(7);
      mapping.glBindTexture(GL_TEXTURE_2D, light.shadowMapTexture->GetResource()->GetID());

      Matrix4 toTexCoords(MATRIX4_IDENTITY);
      toTexCoords.SetTranslation(Vector3(0.5f, 0.5f, 0.5f));
      toTexCoords.SetScale(Vector3(0.5f, 0.5f, 0.5f));
      SetUniformMatrix4(
          currentShader->first, "lightViewProjectionMatrix",
          toTexCoords * (*lightIter).lightProjectionMatrix * (*lightIter).lightViewMatrix);
    }

    SetUniformFloat3(currentShader->first, "lightColor", light.color.coords[0],
                     light.color.coords[1], light.color.coords[2]);
    SetUniformFloat(currentShader->first, "lightRadius", light.radius);
    SetUniformFloat3(currentShader->first, "lightPosition", light.position.coords[0],
                     light.position.coords[1], light.position.coords[2]);

    int quad_or_sphere = 1;
    if (light.type == 0) {
      quad_or_sphere = 0;  // directional light: visible anyway, everywhere.
                           // draw fullscreen quad

    } else if (light.type == 1) {  // sphere
      AABB aabb = light.aabb;
      // get the spherical bounding box of the aabb
      // if the camera is inside this sphere, draw a fullscreen quad instead of a sphere
      // else, the sphere wouldn't be rendered..
      // float boundingSphereRadius =
      // aabb.GetRadius();//light.position.GetDistance(Vector3(aabb.minxyz.coords[0],
      // aabb.minxyz.coords[1], aabb.minxyz.coords[2]));
      if (cameraPos.GetDistance(light.position) <= aabb.GetRadius()) {
        // cam is within light radius, draw all
        quad_or_sphere = 0;
      } else {
        quad_or_sphere = 1;
      }
    }

    if (quad_or_sphere == 0) {
      // QUAD

      SetCullingMode(e_CullingMode_Off);
      SetDepthFunction(e_DepthFunction_Always);

      Matrix4 orthoMatrix = CreateOrthoMatrix(-1, 1, -1, 1, 0.0f, 1.0f);
      SetMatrix("projectionMatrix", orthoMatrix);
      Matrix4 xviewMatrix(MATRIX4_IDENTITY);
      xviewMatrix.SetTranslation(Vector3(0, 0, -0.5f));
      SetMatrix("viewMatrix", xviewMatrix);
      Matrix4 modelMatrix(MATRIX4_IDENTITY);
      SetMatrix("modelMatrix", modelMatrix);

      mapping.glBindVertexArray(quadBuffer.vertexArrayID);
      mapping.glDrawArrays(GL_TRIANGLES, 0, 6);
      mapping.glBindVertexArray(0);
    } else {  // Never called (because light.type is always set to 0)
      // SPHERE

      SetCullingMode(e_CullingMode_Back);
      SetDepthFunction(e_DepthFunction_Less);

      AABB aabb = light.aabb;

      SetMatrix("projectionMatrix", projectionMatrix);
      SetMatrix("viewMatrix", viewMatrix);
      Matrix4 modelMatrix(MATRIX4_IDENTITY);
      modelMatrix.SetTranslation(light.position);
      SetMatrix("modelMatrix", modelMatrix);
      drawSphere(aabb.GetRadius() * 0.52f, 6, 6);
    }

    if (light.hasShadow) {
      mapping.glBindTexture(GL_TEXTURE_2D, 0);
      SetTextureUnit(0);
    }

    lightIter++;
  }
}

// --- new & improved

// init & exit

VertexBufferID OpenGLRenderer3D::CreateSimpleVertexBuffer(GLfloat* vertices, unsigned int size) {
  GLuint VBO, VAO;
  mapping.glGenVertexArrays(1, &VAO);
  mapping.glGenBuffers(1, &VBO);

  mapping.glBindVertexArray(VAO);

  mapping.glBindBuffer(GL_ARRAY_BUFFER, VBO);
  mapping.glBufferData(GL_ARRAY_BUFFER, size, vertices, GL_STATIC_DRAW);

  mapping.glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (GLvoid*)0);
  mapping.glEnableVertexAttribArray(0);

  mapping.glBindBuffer(GL_ARRAY_BUFFER, 0);
  mapping.glBindVertexArray(0);

  VertexBufferID vertexBufferId;
  vertexBufferId.bufferID = VBO;
  vertexBufferId.vertexArrayID = VAO;
  return vertexBufferId;
}

void OpenGLRenderer3D::DeleteSimpleVertexBuffer(VertexBufferID vertexBufferID) {
  if (vertexBufferID.bufferID == -1) {
    return;
  }

  GLuint glVertexBufferID = vertexBufferID.bufferID;
  mapping.glDeleteBuffers(1, &glVertexBufferID);

  GLuint glVertexArrayID = vertexBufferID.vertexArrayID;
  mapping.glDeleteVertexArrays(1, &glVertexArrayID);
}

// This method was introduced to replace OpenGL's fixed function pipeline
// (e.g. glBegin, glEnd, etc.) that was used for overlay rendering.
void OpenGLRenderer3D::InitializeOverlayAndQuadBuffers() {
  GLfloat overlayVertices[] = {
      0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f,

      0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f};
  overlayBuffer = CreateSimpleVertexBuffer(overlayVertices, sizeof(overlayVertices));

  GLfloat quadVertices[] = {
      -1.0f, 1.0f, 0.0f, 1.0f, 1.0f, -1.0f, 0.0f, 1.0f, -1.0f, -1.0f, 0.0f, 1.0f,

      -1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f,  0.0f, 1.0f, 1.0f,  -1.0f, 0.0f, 1.0f};
  quadBuffer = CreateSimpleVertexBuffer(quadVertices, sizeof(quadVertices));
}

bool OpenGLRenderer3D::CreateContext(int width, int height, int bpp, bool fullscreen) {
  this->context_width = width;
  this->context_height = height;
  this->context_bpp = bpp;

  // default values
  this->cameraNear = 30.0;
  this->cameraFar = 270.0;

  // #ifdef __linux__
  //     #include <X11/Xlib.h>
  //     XInitThreads();
  // #endif

  // #ifdef WIN32
  //  SDL subsystems must be initialized before setting attributes
#ifdef __APPLE__
  SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, "0");
  SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");
#endif
#ifdef WIN32
  // Windows: allow SDL window creation from a non-main thread and handle DPI correctly
  SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
  SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
#endif
  SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);

  SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

  SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);

  // SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  // SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
  // SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

  // todo: remember to enable this later on, after migrating to sdl 2 (though it is on by default
  // with most drivers, or so it seems)
  // SDL_GL_SetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, 1);

  //    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  //    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
  //    SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);
  // recently disabled  SDL_GL_SetAttribute(SDL_GL_SWAP_CONTROL, 1); // wait for vsync?
  //  int SDLerror = SDL_GL_SetSwapInterval(-1);
  //  if (SDLerror == -1) SDL_GL_SetSwapInterval(1);

#ifdef __ANDROID__
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, 1);
#endif

  auto createWindow=[&](){return SDL_CreateWindow(
      "UFG Football 2027", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height,
      SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_SHOWN |
          (fullscreen ? SDL_WINDOW_FULLSCREEN : 0));};
#ifdef __ANDROID__
  window=nullptr;context=nullptr;
  bool fourSamples=true;
  ufg::CreateMobileContext(ufg::graphicsQuality.load(),[&](int samples,bool srgb){
    if(samples==4&&!fourSamples)return false;
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,samples?1:0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,samples);
    SDL_GL_SetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE,srgb?1:0);
    window=createWindow();if(window)context=SDL_GL_CreateContext(window);
    if(window&&context&&samples==4)
      fourSamples=ufg::CanTakeFourSamples(reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    if(window&&context&&(samples!=4||fourSamples))return true;
    if(context){SDL_GL_DeleteContext(context);context=nullptr;}
    if(window){SDL_DestroyWindow(window);window=nullptr;}
    return false;
  });
#else
  window=createWindow();if(window)context=SDL_GL_CreateContext(window);
#endif
  if(!window||!context){
    Log(e_FatalError,"OpenGLRenderer3D","CreateContext","Failed to create SDL GL context: "+std::string(SDL_GetError()));
    if(window)SDL_DestroyWindow(window);window=nullptr;return false;
  }
  SDL_RaiseWindow(window);SDL_SetWindowTitle(window,"UFG Football 2027");

#ifdef __APPLE__
  SDL_GL_MakeCurrent(window, context);
#endif

  int drawable_w = width;
  int drawable_h = height;
  SDL_GL_GetDrawableSize(window, &drawable_w, &drawable_h);
  if (drawable_w != width || drawable_h != height) {
    Log(e_Notice, "OpenGLRenderer3D", "CreateContext",
        "HiDPI display detected: logical " + std::to_string(width) + "x" + std::to_string(height) +
            " -> drawable " + std::to_string(drawable_w) + "x" + std::to_string(drawable_h));
    this->context_width = drawable_w;
    this->context_height = drawable_h;
  }
  overlayLogicalWidth=context_width;overlayLogicalHeight=context_height;

#ifdef __ANDROID__
  GLint encoding=GL_LINEAR;
  glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,GL_BACK,GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING,&encoding);
  mobileManualGamma=glGetError()!=GL_NO_ERROR||encoding!=GL_SRGB;
  ufg::surfaceNeedsEncoding.store(mobileManualGamma);
  Log(e_Notice,"OpenGLRenderer3D","ColourOutput",mobileManualGamma?"Linear EGL surface: shader sRGB encoding":"sRGB EGL surface: hardware encoding");

  static auto gles_cleardepth = +[](GLclampd d) { glClearDepthf((GLclampf)d); };
  static auto gles_clientactivetex = +[](GLenum t) { glActiveTexture(t); };
#define SDL_PROC(ret, func, params) \
  do { \
    if (std::string(#func) == "glClearDepth") { \
      *reinterpret_cast<void**>(&(mapping.func)) = (void*)gles_cleardepth; \
    } else if (std::string(#func) == "glClientActiveTexture") { \
      *reinterpret_cast<void**>(&(mapping.func)) = (void*)gles_clientactivetex; \
    } else if (IsGlesLegacyFunction(#func)) { \
      mapping.func = +[] params -> ret { return GlesNoopResult<ret>(); }; \
    } else { \
      *reinterpret_cast<void**>(&(mapping.func)) = SDL_GL_GetProcAddress(#func); \
      if (!mapping.func) { \
        Log(e_FatalError, "OpenGLRenderer3D", "CreateContext", "Missing required GLES function: " #func); \
        return false; \
      } \
    } \
  } while (0);
#else
#define SDL_PROC(ret, func, params)                                               \
  do {                                                                            \
    *reinterpret_cast<void**>(&(mapping.func)) = SDL_GL_GetProcAddress(#func);    \
    if (!mapping.func) {                                                          \
      Log(e_FatalError, "OpenGLRenderer3D", "CreateContext",                      \
          "Couldn't load GL function " #func ": " + std::string(SDL_GetError())); \
      SDL_GL_DeleteContext(context);                                              \
      context = nullptr;                                                          \
      SDL_DestroyWindow(window);                                                  \
      window = nullptr;                                                           \
      return false;                                                               \
    }                                                                             \
  } while (0);
#endif
#include "sdl_glfuncs.h"
#undef SDL_PROC

  std::string glVersionString = (char*)mapping.glGetString(GL_VERSION);
  Log(e_Notice, "OpenGLRenderer3D", "CreateContext", "Using OpenGL version " + glVersionString);

  int glVersion[2] = {0, 0};
  mapping.glGetIntegerv(GL_MAJOR_VERSION, &glVersion[0]);
  mapping.glGetIntegerv(GL_MINOR_VERSION, &glVersion[1]);

  Log(e_Notice, "OpenGLRenderer3D", "CreateContext",
      "OpenGL major/minor " + int_to_str(glVersion[0]) + "." + int_to_str(glVersion[1]));
#ifdef __ANDROID__
  if(SDL_getenv("UFG_PROFILE_RENDER") && SDL_GL_ExtensionSupported("GL_KHR_debug")) {
    using DebugCallback=void(*)(void(*)(GLenum,GLenum,GLuint,GLenum,GLsizei,const GLchar*,const void*),const void*);
    auto callback=reinterpret_cast<DebugCallback>(SDL_GL_GetProcAddress("glDebugMessageCallbackKHR"));
    if(callback){mapping.glEnable(0x92e0);callback(MobileGLMessage,nullptr);}
  }
#endif
  bool higherThan32 = false;
#ifdef __ANDROID__
  if (glVersion[0] >= 3)
    higherThan32 = true;
#else
  if (glVersion[0] < 4) {
    if (glVersion[0] == 3 && glVersion[1] >= 2)
      higherThan32 = true;
  } else
    higherThan32 = true;
#endif

#ifdef __ANDROID__
  // GLES3 forward pipeline uses original meshes/textures, but skips the
  // desktop G-buffer, float attachment allocation, SSAO and postprocessing.
  // The Android surface (not the 2D controls Canvas) owns resolution scaling.
  // Using float-color support as a proxy for GPU performance caused lag on
  // extension-rich but bandwidth-constrained mobile devices.
  mobilePackedBuffers = true;
  ufg::mobileFullQuality.store(false);
  Log(e_Notice, "OpenGLRenderer3D", "CreateContext",
      "UFG forward mobile renderer (one geometry pass, preserved material textures)");
#endif
  if (!higherThan32)
    Log(e_Warning, "OpenGLRenderer3D", "CreateContext",
        "OpenGL version not equal to or higher than 3.2 (or not reported as such)");

#ifdef WIN32
    // VK: TODO check if centering is still required with SDL2
    /*
    SDL_VERSION(&wmInfo.version);
    if (SDL_GetWMInfo(&wmInfo)) {

      HWND hWnd = wmInfo.window;
      // center window
      // todo: needs linux version for centering as well. not sure how. find out.
      if (!fullscreen) {
        //#undef _WIN32_WINNT
        //#define _WIN32_WINNT 0x0500
        //#undef WINVER
        //#define WINVER 0x0500
        //#include <windows.h>
        //#include <winuser.h>
        HMONITOR mon = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO monInfo;
        monInfo.cbSize = sizeof(MONITORINFO);
        bool getMonInfo = GetMonitorInfo(mon, &monInfo);
        if (getMonInfo != 0) {
          RECT rect = monInfo.rcWork;
          int xSize = rect.right - rect.left;
          int xCenter = rect.left + (xSize * 0.5f);
          int ySize = rect.bottom - rect.top;
          int yCenter = rect.top + (ySize * 0.5f);
          int xWin = xCenter - (width * 0.5f);
          int yWin = yCenter - (height * 0.5f);
          xWin = std::max(xWin, 0); // super annoying to have a window's controls being unreachable
          yWin = std::max(yWin, 0);
          xWin -= 3;   // window border size (educated guess - is a user setting, after all)
          yWin -= 12;  // window border size + taskbar (educated guess - user setting)
          SetWindowPos(hWnd, nullptr, xWin, yWin, 0, 0, SWP_NOSIZE);
        }
        //SetWindowPos(hWnd, nullptr, 976, 0, 0, 0, SWP_NOSIZE);
      }

      //HDC hDC = GetDC(wmInfo.window);
      //wglMakeCurrent(hDC, wmInfo.hglrc);
    }
     */
#endif

#if defined(WIN32) || defined(__ANDROID__)
  const int swapIntervalResult = SDL_GL_SetSwapInterval(1);
  (void)swapIntervalResult;
  // if (swapIntervalResult != 0) printf("ANTI TEAR NOT SUPPORTED\n\n\n\n\n");
#endif

#ifdef __linux__
  // VK TODO: investigate it
  bool success = false;  // glXSwapIntervalSGI(-1); // anti-tear blah
  // if (!success) mapping.glXSwapIntervalSGI(1);
  // if (!success) printf("ANTI TEAR NOT SUPPORTED\n\n\n\n\n");
#endif

  // SDL_ShowCursor(SDL_DISABLE); // todo: make customizable
  // SDL_WarpMouse(1280 * 3, 1024);
  largest_supported_anisotropy = 1;
  if (SDL_GL_ExtensionSupported("GL_EXT_texture_filter_anisotropic"))
    mapping.glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &largest_supported_anisotropy);
  // largest_supported_anisotropy = clamp(largest_supported_anisotropy, 0, 8); // don't overdo it

  // GLfloat color[4] = { 0, 0, 0, 0 };
  // mapping.glMaterialfv(GL_FRONT, GL_SPECULAR, color);
  // mapping.glMateriali(GL_FRONT, GL_SHININESS, 80);

  // enable color tracking
  // mapping.glEnable(GL_COLOR_MATERIAL);
  // mapping.glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);

#ifndef __ANDROID__
  mapping.glDisable(GL_MULTISAMPLE);
#endif
  mapping.glCullFace(GL_BACK);

  // shaders

  LoadShader("simple", "media/shaders/simple");
#ifdef __ANDROID__
  LoadShader("mobile", "media/shaders/simple");
  for(auto kind:{ufg::MaterialShader::Static,ufg::MaterialShader::Player,ufg::MaterialShader::Pitch,ufg::MaterialShader::Atlas,ufg::MaterialShader::Vat,ufg::MaterialShader::Shadow,ufg::MaterialShader::Cutout,ufg::MaterialShader::Depth})LoadShader(ufg::MaterialShaderName(kind),"media/shaders/simple");
#else
  // Android uses a forward material shader; do not compile PC deferred passes.
  LoadShader("lighting", "media/shaders/lighting");
  LoadShader("ambient", "media/shaders/ambient");
  LoadShader("zphase", "media/shaders/zphase");
  LoadShader("postprocess", "media/shaders/postprocess");
#endif
  LoadShader("overlay", "media/shaders/overlay");

  currentShader = shaders.begin();

#ifndef __ANDROID__
  // Noise LUT is used only by the desktop post-process pipeline.
  SDL_Surface* noise = IMG_Load("media/shaders/noise.png");
  if (!noise) {
    Log(e_Warning, "OpenGLRenderer3D", "CreateContext",
        "Failed to load media/shaders/noise.png, using a generated fallback texture");
    noise = CreateFallbackNoiseSurface();
  }
  if (!noise) {
    Log(e_FatalError, "OpenGLRenderer3D", "CreateContext",
        "Unable to create the post-process noise texture");
    SDL_GL_DeleteContext(context);
    context = nullptr;
    SDL_DestroyWindow(window);
    window = nullptr;
    return false;
  }

  noiseTexID = CreateTexture(e_InternalPixelFormat_RGB8, e_PixelFormat_RGB, noise->w, noise->h,
                             false, true, false, false, false);
  UpdateTexture(noiseTexID, noise, false, false);
  SDL_FreeSurface(noise);
#endif

  // create buffers for overlay and simple quad rendering to use shaders instead of fixed pipeline
  InitializeOverlayAndQuadBuffers();
#ifdef __ANDROID__
  InitializePitchDetail(); // Upload once during renderer startup, never at a kick.
  InitializePlayerDetail();
#endif

  mapping.glClearColor(0, 0, 0, 0);
  mapping.glClearDepth(1.0);
  mapping.glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

#ifndef __ANDROID__
  mapping.glDisable(GL_MULTISAMPLE);
#endif

  return true;
}

void OpenGLRenderer3D::Exit() {
#ifdef __ANDROID__
  if(pitchDetailTexture>=0){DeleteTexture(pitchDetailTexture);pitchDetailTexture=-1;}
  if(turfMapTexture){glDeleteTextures(1,&turfMapTexture);turfMapTexture=0;}
  if(reliefTexture>=0){DeleteTexture(reliefTexture);reliefTexture=-1;}
  if(meshTexture>=0){DeleteTexture(meshTexture);meshTexture=-1;}
  if(selfShadowBuffer)glDeleteFramebuffers(1,&selfShadowBuffer);
  if(selfShadowTexture)glDeleteTextures(1,&selfShadowTexture);
  selfShadowBuffer=selfShadowTexture=0;selfShadowReady=false;sampleShadingOn=false;minSampleShading=nullptr;
  pitchTextureSampling.clear();pitchDetailInvMean=0.f;
  ufg::DestroyMobilePacing(); // Stop pacing workers/fences before deleting EGL.
#endif
#ifdef __ANDROID__
  ufg::DestroyControlCanvas();
#endif
  if (noiseTexID != -1) {
    DeleteTexture(noiseTexID);
    noiseTexID = -1;
  }

  auto shaderIter = shaders.begin();
  while (shaderIter != shaders.end()) {
    mapping.glDeleteShader((*shaderIter).second.vertexShaderID);
    mapping.glDeleteShader((*shaderIter).second.fragmentShaderID);
    mapping.glDeleteProgram((*shaderIter).second.programID);
    shaderIter++;
  }

  currentShader = shaders.end();
#ifdef __ANDROID__
  ClearMobileSkinLod(-1);
#endif
  knownUniforms.clear();texturePixelFormats.clear();
  DeleteSimpleVertexBuffer(overlayBuffer);
  DeleteSimpleVertexBuffer(quadBuffer);

  if (context) {
    SDL_GL_DeleteContext(context);
    context = nullptr;
  }
  if (window) {
    SDL_DestroyWindow(window);
    window = nullptr;
  }

  // assert(views.size() == 0);
  // todo: make views erase-able, as for now a views vector index is used when requesting views,
  // which prohibits erasion (actually, erasion 'works', but it does leave 'empty' records in the
  // views vector, which is ugly and memory-leaky)
}

int OpenGLRenderer3D::CreateView(float x_percent, float y_percent, float width_percent,
                                 float height_percent) {
  Log(e_Notice, "OpenGLRenderer3D", "CreateView",
      "Creating new view, id " + int_to_str(static_cast<int>(views.size())));

  View view{};

  view.target = e_ViewRenderTarget_Context;
  view.targetTexID = 0;
  view.x = int(floor(x_percent * 0.01 * context_width));
  view.y = int(floor(y_percent * 0.01 * context_height));
  view.width = int(floor(width_percent * 0.01 * context_width));
  view.height = int(floor(height_percent * 0.01 * context_height));
  view.renderWidth = view.width;
  view.renderHeight = view.height;

#ifdef __ANDROID__
  // The Android Surface already applies the quality budget.
  view.renderWidth = view.width;
  view.renderHeight = view.height;
  // Preserve HDR, SSAO and lighting when the phone supports float targets.
  if(!ufg::mobileFullQuality.load()) {
    views.push_back(view);
    return static_cast<int>(views.size()) - 1;
  }
#endif
  bool framebufferValid=true;
  // init FBO

  int gBufWidth = view.renderWidth;
  int gBufHeight = view.renderHeight;

  view.gBufferID = CreateFrameBuffer();
  BindFrameBuffer(view.gBufferID);

  // texture buffers
  view.gBuffer_DepthTexID =
      CreateTexture(e_InternalPixelFormat_DepthComponent24, e_PixelFormat_DepthComponent, gBufWidth,
                    gBufHeight, false, false, false, false, false);
  SetFrameBufferTexture2D(e_TargetAttachment_Depth, view.gBuffer_DepthTexID);

  // view.gBuffer_AlbedoTexID = CreateTexture(e_InternalPixelFormat_RGBA8, e_PixelFormat_RGBA,
  // gBufWidth, gBufHeight, false, false, false, false, false);
  view.gBuffer_AlbedoTexID =
      CreateTexture(e_InternalPixelFormat_RGBA16F, e_PixelFormat_RGBA, gBufWidth, gBufHeight, false,
                    false, false, false, false);
  // view.gBuffer_AlbedoTexID = CreateTexture(e_InternalPixelFormat_RGBA32F, e_PixelFormat_RGBA,
  // gBufWidth, gBufHeight, false, false, false, false, false);
  SetFrameBufferTexture2D(e_TargetAttachment_Color0, view.gBuffer_AlbedoTexID);

  // view.gBuffer_NormalTexID = CreateTexture(e_InternalPixelFormat_RGBA8, e_PixelFormat_RGBA,
  // gBufWidth, gBufHeight, false, false, false, false, false);
  view.gBuffer_NormalTexID =
      CreateTexture(e_InternalPixelFormat_RGBA16F, e_PixelFormat_RGBA, gBufWidth, gBufHeight, false,
                    false, false, false, false);
  // view.gBuffer_NormalTexID = CreateTexture(e_InternalPixelFormat_RGBA32F, e_PixelFormat_RGBA,
  // gBufWidth, gBufHeight, false, false, false, false);
  SetFrameBufferTexture2D(e_TargetAttachment_Color1, view.gBuffer_NormalTexID);

  // view.gBuffer_AuxTexID = CreateTexture(e_InternalPixelFormat_RGBA8, e_PixelFormat_RGBA,
  // gBufWidth, gBufHeight, false, false, false, false, false);
#ifdef __ANDROID__
  // Only illumination is stored here. Keep its original half-float precision
  // without transferring three unused channels at every pixel.
  view.gBuffer_AuxTexID = CreateTexture(e_InternalPixelFormat_R16F, e_PixelFormat_R,
                                        gBufWidth, gBufHeight, false, false, false, false, false);
#else
  view.gBuffer_AuxTexID = CreateTexture(e_InternalPixelFormat_RGBA16F, e_PixelFormat_RGBA,
                                        gBufWidth, gBufHeight, false, false, false, false, false);
#endif
  // view.gBuffer_AuxTexID = CreateTexture(e_InternalPixelFormat_RGBA32F, e_PixelFormat_RGBA,
  // gBufWidth, gBufHeight, false, false, false, false, false);
  SetFrameBufferTexture2D(e_TargetAttachment_Color2, view.gBuffer_AuxTexID);

  std::vector<e_TargetAttachment> targets;
  targets.push_back(e_TargetAttachment_Color0);
  targets.push_back(e_TargetAttachment_Color1);
  targets.push_back(e_TargetAttachment_Color2);
  SetRenderTargets(targets);
  targets.clear();

  if (!CheckFrameBufferStatus()) {
#ifdef __ANDROID__
    // Some ES drivers expose half-float but not every attachment combination.
    // Retry the original format before selecting the compatibility renderer.
    DeleteTexture(view.gBuffer_AuxTexID);
    view.gBuffer_AuxTexID = CreateTexture(e_InternalPixelFormat_RGBA16F, e_PixelFormat_RGBA,
        gBufWidth, gBufHeight, false, false, false, false, false);
    SetFrameBufferTexture2D(e_TargetAttachment_Color2, view.gBuffer_AuxTexID);
    framebufferValid=CheckFrameBufferStatus();
#else
    Log(e_FatalError, "OpenGLRenderer3D", "CreateView", "Could not create G-buffer");
#endif
  }

  BindFrameBuffer(0);

  targets.push_back(e_TargetAttachment_Back);
  SetRenderTargets(targets);
  targets.clear();

  // accumulation buffer

  int accumBufWidth = view.renderWidth;
  int accumBufHeight = view.renderHeight;

  view.accumBufferID = CreateFrameBuffer();
  BindFrameBuffer(view.accumBufferID);

  // view.accumBuffer_DepthTexID = CreateTexture(e_InternalPixelFormat_DepthComponent32F,
  // e_PixelFormat_DepthComponent, accumBufWidth, accumBufHeight, false, false, false, false);
  // SetFrameBufferTexture2D(e_TargetAttachment_Depth, view.accumBuffer_DepthTexID);

  // view.accumBuffer_AccumTexID = CreateTexture(e_InternalPixelFormat_RGB8, e_PixelFormat_RGB,
  // accumBufWidth, accumBufHeight, false, false, false, false, false);
  view.accumBuffer_AccumTexID =
      CreateTexture(e_InternalPixelFormat_RGBA16F, e_PixelFormat_RGBA, accumBufWidth,
                    accumBufHeight, false, false, false, true, false);
  // view.accumBuffer_AccumTexID = CreateTexture(e_InternalPixelFormat_RGBA32F, e_PixelFormat_RGBA,
  // accumBufWidth, accumBufHeight, false, false, false, false, false);
  SetFrameBufferTexture2D(e_TargetAttachment_Color0, view.accumBuffer_AccumTexID);

  // Geforce GT 230 doesn't seem to be too happy about e_InternalPixelFormat_RGBA16 for some reason.
  // Very slow framerates ensue
  // view.accumBuffer_ModifierTexID = CreateTexture(e_InternalPixelFormat_RGBA8, e_PixelFormat_RGB,
  // accumBufWidth, accumBufHeight, false, false, false, false, false);
#ifdef __ANDROID__
  // Edge strength + SSAO: two half-float channels, same precision as v3.
  view.accumBuffer_ModifierTexID =
      CreateTexture(e_InternalPixelFormat_RG16F, e_PixelFormat_RG, accumBufWidth,
                    accumBufHeight, false, false, false, true, false);
#else
  view.accumBuffer_ModifierTexID =
      CreateTexture(e_InternalPixelFormat_RGBA16F, e_PixelFormat_RGBA, accumBufWidth,
                    accumBufHeight, false, false, false, true, false);
#endif
  // view.accumBuffer_ModifierTexID = CreateTexture(e_InternalPixelFormat_RGBA32F,
  // e_PixelFormat_RGBA, accumBufWidth, accumBufHeight, false, false, false, false, false);
  SetFrameBufferTexture2D(e_TargetAttachment_Color1, view.accumBuffer_ModifierTexID);

  targets.push_back(e_TargetAttachment_Color0);
  targets.push_back(e_TargetAttachment_Color1);
  SetRenderTargets(targets);
  targets.clear();

  if (!CheckFrameBufferStatus()) {
#ifdef __ANDROID__
    DeleteTexture(view.accumBuffer_ModifierTexID);
    view.accumBuffer_ModifierTexID = CreateTexture(e_InternalPixelFormat_RGBA16F, e_PixelFormat_RGBA,
        accumBufWidth, accumBufHeight, false, false, false, true, false);
    SetFrameBufferTexture2D(e_TargetAttachment_Color1, view.accumBuffer_ModifierTexID);
    framebufferValid=CheckFrameBufferStatus() && framebufferValid;
#else
    Log(e_FatalError, "OpenGLRenderer3D", "CreateView", "Could not create Accumulation buffer");
#endif
  }

  BindFrameBuffer(0);

  targets.push_back(e_TargetAttachment_Back);
  SetRenderTargets(targets);
  targets.clear();

  views.push_back(view);
#ifdef __ANDROID__
  if(!framebufferValid) {
    const int id=static_cast<int>(views.size())-1;
    DeleteView(id);
    view.gBufferID=view.gBuffer_DepthTexID=view.gBuffer_AlbedoTexID=0;
    view.gBuffer_NormalTexID=view.gBuffer_AuxTexID=0;
    view.accumBufferID=view.accumBuffer_AccumTexID=view.accumBuffer_ModifierTexID=0;
    views[id]=view;ufg::mobileFullQuality=false;
    Log(e_Warning,"OpenGLRenderer3D","CreateView","Using mobile compatibility renderer: incomplete float framebuffer");
  }
#endif

  return static_cast<int>(views.size()) - 1;
}

View& OpenGLRenderer3D::GetView(int viewID) {
  return views.at(viewID);
}

void OpenGLRenderer3D::DeleteView(int viewID) {
  Log(e_Notice, "OpenGLRenderer3D", "DeleteView", "Deleting view, id " + int_to_str(viewID));

#ifdef __ANDROID__
  if(views.at(viewID).gBufferID==0){views.at(viewID)=View{};return;}
#endif
  View* view = &views.at(viewID);

  BindFrameBuffer(view->gBufferID);
  SetFrameBufferTexture2D(e_TargetAttachment_Depth, 0);
  SetFrameBufferTexture2D(e_TargetAttachment_Color0, 0);
  SetFrameBufferTexture2D(e_TargetAttachment_Color1, 0);
  SetFrameBufferTexture2D(e_TargetAttachment_Color2, 0);
  DeleteFrameBuffer(view->gBufferID);

  BindFrameBuffer(view->accumBufferID);
  SetFrameBufferTexture2D(e_TargetAttachment_Color0, 0);
  SetFrameBufferTexture2D(e_TargetAttachment_Color1, 0);
  DeleteFrameBuffer(view->accumBufferID);

  DeleteTexture(view->gBuffer_AlbedoTexID);
  DeleteTexture(view->gBuffer_NormalTexID);
  DeleteTexture(view->gBuffer_DepthTexID);
  DeleteTexture(view->gBuffer_AuxTexID);

  DeleteTexture(view->accumBuffer_AccumTexID);
  DeleteTexture(view->accumBuffer_ModifierTexID);
  *view=View{};
  // printf("done deleting view %i\n", viewID);
}

// general

void OpenGLRenderer3D::SetCullingMode(e_CullingMode cullingMode) {
  switch (cullingMode) {
    case e_CullingMode_Off:
      mapping.glDisable(GL_CULL_FACE);
      break;

    case e_CullingMode_Front:
      mapping.glEnable(GL_CULL_FACE);
      mapping.glCullFace(GL_FRONT);
      break;

    case e_CullingMode_Back:
      mapping.glEnable(GL_CULL_FACE);
      mapping.glCullFace(GL_BACK);
      break;
  }
}

void OpenGLRenderer3D::SetBlendingMode(e_BlendingMode blendingMode) {
  switch (blendingMode) {
    case e_BlendingMode_Off:
      mapping.glDisable(GL_BLEND);
      break;

    case e_BlendingMode_On:
      mapping.glEnable(GL_BLEND);
      break;
  }
}

GLenum GetGLBlendingFunction(e_BlendingFunction blendingFunction) {
  GLenum GLfunc = GL_ONE;

  switch (blendingFunction) {
    case e_BlendingFunction_Zero:
      GLfunc = GL_ZERO;
      break;

    case e_BlendingFunction_One:
      GLfunc = GL_ONE;
      break;
  }

  return GLfunc;
}

void OpenGLRenderer3D::SetBlendingFunction(e_BlendingFunction blendingFunction1,
                                           e_BlendingFunction blendingFunction2) {
  GLenum func1 = GetGLBlendingFunction(blendingFunction1);
  GLenum func2 = GetGLBlendingFunction(blendingFunction2);

  mapping.glBlendFunc(func1, func2);
}

void OpenGLRenderer3D::SetDepthFunction(e_DepthFunction depthFunction) {
  switch (depthFunction) {
    case e_DepthFunction_Never:
      mapping.glDepthFunc(GL_NEVER);
      break;

    case e_DepthFunction_Equal:
      mapping.glDepthFunc(GL_EQUAL);
      break;

    case e_DepthFunction_Greater:
      mapping.glDepthFunc(GL_GREATER);
      break;

    case e_DepthFunction_Less:
      mapping.glDepthFunc(GL_LESS);
      break;

    case e_DepthFunction_GreaterOrEqual:
      mapping.glDepthFunc(GL_GEQUAL);
      break;

    case e_DepthFunction_LessOrEqual:
      mapping.glDepthFunc(GL_LEQUAL);
      break;

    case e_DepthFunction_NotEqual:
      mapping.glDepthFunc(GL_NOTEQUAL);
      break;

    case e_DepthFunction_Always:
      mapping.glDepthFunc(GL_ALWAYS);
      break;
  }
}

void OpenGLRenderer3D::SetDepthTesting(bool OnOff) {
  if (OnOff) {
    mapping.glEnable(GL_DEPTH_TEST);
  } else {
    mapping.glDisable(GL_DEPTH_TEST);
  }
}

void OpenGLRenderer3D::SetDepthMask(bool OnOff) {
  if (OnOff) {
    mapping.glDepthMask(GL_TRUE);
  } else {
    mapping.glDepthMask(GL_FALSE);
  }
}

void OpenGLRenderer3D::SetTextureMode(e_TextureMode textureMode) {
  // todo: err its not a mode i guess
  // Never called. Uses deprecated methods
  /*
    switch (textureMode) {

      case e_TextureMode_Off:     mapping.glDisable(GL_TEXTURE_2D);
                                  break;

      case e_TextureMode_2D:      mapping.glEnable(GL_TEXTURE_2D);
                                  break;
    }
   */
}

void OpenGLRenderer3D::SetColor(const Vector3& color, float alpha) {
  mapping.glColor4f(color.coords[0], color.coords[1], color.coords[2], alpha);
}

void OpenGLRenderer3D::SetColorMask(bool r, bool g, bool b, bool alpha) {
  mapping.glColorMask(r, g, b, alpha);
}

void OpenGLRenderer3D::ClearBuffer(const Vector3& color, bool clearDepth, bool clearColor) {
  // xx    glClearColor(color.coords[0], color.coords[1], color.coords[2], 0.0);
  // REDUNDANT? deprecated?
  // xx    glClearDepth(1.0f);
  // glClear((GL_COLOR_BUFFER_BIT && clearColor) | (GL_DEPTH_BUFFER_BIT && clearDepth));
#ifdef __ANDROID__
  mapping.glClearColor(color.coords[0], color.coords[1], color.coords[2], 1.0f);
#endif
  GLbitfield mask = 0;
  if (clearDepth)
    mask |= GL_DEPTH_BUFFER_BIT;
  if (clearColor)
    mask |= GL_COLOR_BUFFER_BIT;
  mapping.glClear(mask);
}

Matrix4 OpenGLRenderer3D::CreatePerspectiveMatrix(float aspectRatio, float nearCap, float farCap) {
  // XX deprecated glMatrixMode(GL_PROJECTION);
  // XX deprecated glLoadIdentity();
  float Xnear = nearCap;
  if (Xnear == -1)
    Xnear = cameraNear;
  float Xfar = farCap;
  if (Xfar == -1)
    Xfar = cameraFar;
  // XX deprecated gluPerspective(FOV, aspectRatio, Xnear, Xfar);

  Matrix4 projectionMatrix;
  projectionMatrix.ConstructProjection(FOV, aspectRatio, Xnear, Xfar);

  return projectionMatrix;
}

Matrix4 OpenGLRenderer3D::CreateOrthoMatrix(float left, float right, float bottom, float top,
                                            float nearCap, float farCap) {
  // XX deprecated glMatrixMode(GL_PROJECTION);
  // XX deprecated glLoadIdentity();
  float Xnear = nearCap;
  if (Xnear == -1)
    Xnear = cameraNear;
  float Xfar = farCap;
  if (Xfar == -1)
    Xfar = cameraFar;
  // XX deprecated glOrtho(left, right, bottom, top, Xnear, Xfar);

  Matrix4 orthoMatrix;
  orthoMatrix.ConstructOrtho(left, right, bottom, top, Xnear, Xfar);

  return orthoMatrix;
}

// vertex buffers

GLenum GetGLVertexBufferUsage(e_VertexBufferUsage usage) {
  GLenum GLfunc = GL_STREAM_DRAW;

  switch (usage) {
    case e_VertexBufferUsage_StreamDraw:
      GLfunc = GL_STREAM_DRAW;
      break;

    case e_VertexBufferUsage_StreamRead:
      GLfunc = GL_STREAM_READ;
      break;

    case e_VertexBufferUsage_StreamCopy:
      GLfunc = GL_STREAM_COPY;
      break;

    case e_VertexBufferUsage_StaticDraw:
      GLfunc = GL_STATIC_DRAW;
      break;

    case e_VertexBufferUsage_StaticRead:
      GLfunc = GL_STATIC_READ;
      break;

    case e_VertexBufferUsage_StaticCopy:
      GLfunc = GL_STATIC_COPY;
      break;

    case e_VertexBufferUsage_DynamicDraw:
      GLfunc = GL_DYNAMIC_DRAW;
      break;

    case e_VertexBufferUsage_DynamicRead:
      GLfunc = GL_DYNAMIC_READ;
      break;

    case e_VertexBufferUsage_DynamicCopy:
      GLfunc = GL_DYNAMIC_COPY;
      break;
  }

  return GLfunc;
}

VertexBufferID OpenGLRenderer3D::CreateVertexBuffer(float* vertices, unsigned int verticesDataSize,
                                                    const std::vector<unsigned int>& indices,
                                                    e_VertexBufferUsage usage) {
  GLuint iid;  // element indices
  unsigned int vertexArrayID;
  std::vector<unsigned int> effectiveIndices = indices;

  bool pingPong = false;
  if (usage == e_VertexBufferUsage_DynamicDraw || usage == e_VertexBufferUsage_DynamicRead ||
      usage == e_VertexBufferUsage_DynamicCopy || usage == e_VertexBufferUsage_StreamDraw ||
      usage == e_VertexBufferUsage_StreamRead || usage == e_VertexBufferUsage_StreamCopy)
    pingPong = true;
  pingPong = false;  // use orphaning instead
  int number = 1;
  if (pingPong)
    number = 2;

  int firstBuffer_id = 0;
  int firstArray_id = 0;

  for (int b = 0; b < number; b++) {
    GLuint vid;
    mapping.glGenVertexArrays(1, &vid);
    mapping.glBindVertexArray(vid);
    vertexArrayID = vid;
    if (b == 0)
      firstArray_id = vertexArrayID;

    GLuint bid;
    mapping.glGenBuffers(1, &bid);
    int buffer_id = bid;
    if (b == 0)
      firstBuffer_id = buffer_id;
    // printf("array size: %i\n", triangleCount * 3 * 3);
    mapping.glBindBuffer(GL_ARRAY_BUFFER, buffer_id);
    mapping.glBufferData(GL_ARRAY_BUFFER, verticesDataSize * sizeof(float), nullptr,
                         GetGLVertexBufferUsage(usage));
    mapping.glBufferSubData(GL_ARRAY_BUFFER, 0, verticesDataSize * sizeof(float), vertices);

    // generate a buffer for the indices

    if (effectiveIndices.size() == 0) {
      for (unsigned int i = 0; i < verticesDataSize / GetTriangleMeshElementCount() / 3; i++) {
        effectiveIndices.push_back(i);
      }
    }
#ifdef __ANDROID__
    // 2027.62: a supporter is drawn with shared vertices, and with fewer of them from afar.
    if(ufg::IsFanStream(vertices,verticesDataSize)){
      const int all=int(effectiveIndices.size());
      auto shared=ufg::BuildFanLod(vertices,verticesDataSize,effectiveIndices,0,all,0);
      if(int(shared.indices.size())==all){
        auto& lods=mobileFanLods[vertexArrayID];
        for(int level=1;level<ufg::kFanLods;level++){
          const auto lod=ufg::BuildFanLod(vertices,verticesDataSize,effectiveIndices,0,all,level);
          if(lod.indices.empty())continue;
          glGenBuffers(1,&lods[level].buffer);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,lods[level].buffer);
          glBufferData(GL_ELEMENT_ARRAY_BUFFER,lod.indices.size()*sizeof(unsigned),lod.indices.data(),GL_STATIC_DRAW);
          lods[level].count=int(lod.indices.size());lods[level].error=lod.error;
        }
        lods[0].count=all;
        SDL_Log("UFG supporter: %d triangles, from afar %d, %d, %d",all/3,lods[1].count/3,lods[2].count/3,lods[3].count/3);
        effectiveIndices.swap(shared.indices);
      }
    }
#endif
    mapping.glGenBuffers(1, &iid);
    mapping.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, iid);
    mapping.glBufferData(GL_ELEMENT_ARRAY_BUFFER, effectiveIndices.size() * sizeof(unsigned int),
                         nullptr, GetGLVertexBufferUsage(usage));
    mapping.glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0,
                            effectiveIndices.size() * sizeof(unsigned int), &effectiveIndices[0]);

#define BUFFER_OFFSET(i) ((char*)nullptr + (i))
    for (int i = 0; i < GetTriangleMeshElementCount(); i++) {
      mapping.glVertexAttribPointer(
          (GLuint)i, 3, GL_FLOAT, GL_FALSE, 0,
          BUFFER_OFFSET(verticesDataSize / GetTriangleMeshElementCount() * i * sizeof(float)));
      mapping.glEnableVertexAttribArray(i);
    }

    if (b == 1) {
      VAOReadIndex.insert(std::pair<int, int>(firstArray_id, 0));
      VBOPingPongMap.insert(std::pair<int, int>(firstBuffer_id, buffer_id));
      VAOPingPongMap.insert(std::pair<int, int>(firstArray_id, vertexArrayID));
    }
  }

  mapping.glBindVertexArray(0);

  mapping.glBindBuffer(GL_ARRAY_BUFFER, 0);
  mapping.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

#ifdef __ANDROID__
  auto& skinInput=mobileSkinSources[firstArray_id];skinInput.indices=effectiveIndices;
  if(ufg::IsSkinLodStream(vertices,verticesDataSize))skinInput.vertices.assign(vertices,vertices+verticesDataSize);
#endif
  VertexBufferID vertexBufferID;
  vertexBufferID.bufferID = firstBuffer_id;
  vertexBufferID.vertexArrayID = firstArray_id;
  vertexBufferID.elementArrayID = iid;

  // vertexArrayID = firstArray_id;
  return vertexBufferID;
}

void OpenGLRenderer3D::UpdateVertexBuffer(VertexBufferID vertexBufferID, float* vertices,
                                          unsigned int verticesDataSize) {
#ifdef __ANDROID__
  // Immutable CPU copy taken on the graphics thread, before the upload ends.
  // Worker animation data is never read concurrently by the simplifier.
  auto skinSource=mobileSkinSources.find(vertexBufferID.vertexArrayID);
  if(skinSource!=mobileSkinSources.end()){
    for(auto i=mobileSkinLods.begin();i!=mobileSkinLods.end();){if(std::get<0>(i->first)==vertexBufferID.vertexArrayID){if(i->second.buffer)glDeleteBuffers(1,&i->second.buffer);i=mobileSkinLods.erase(i);}else ++i;}
    if(ufg::IsSkinLodStream(vertices,verticesDataSize))skinSource->second.vertices.assign(vertices,vertices+verticesDataSize);else skinSource->second.vertices.clear();
  }
#endif
  int writeVertexBufferID = vertexBufferID.bufferID;
  int writeVertexArrayID = vertexBufferID.vertexArrayID;

  int pingPongReadSwitch = 0;
  // bool pingPong = false;
  std::map<int, int>::iterator pingPongIter = VAOReadIndex.find(vertexBufferID.vertexArrayID);
  if (pingPongIter != VAOReadIndex.end()) {
    pingPongReadSwitch = pingPongIter->second;
    // pingPong = true;

    pingPongIter->second++;
    if (pingPongIter->second == 2)
      pingPongIter->second = 0;
  }

  if (pingPongReadSwitch == 0) {
    pingPongIter = VBOPingPongMap.find(vertexBufferID.bufferID);
    if (pingPongIter != VBOPingPongMap.end()) {
      writeVertexBufferID = pingPongIter->second;
    }

    pingPongIter = VAOPingPongMap.find(vertexBufferID.vertexArrayID);
    if (pingPongIter != VAOPingPongMap.end()) {
      writeVertexArrayID = pingPongIter->second;
    }
  }

  mapping.glBindVertexArray((GLuint)writeVertexArrayID);
  mapping.glBindBuffer(
      GL_ARRAY_BUFFER,
      writeVertexBufferID);  // todo: why is this necessary? shouldn't this be part of the vao?

  // glBufferData(GL_ARRAY_BUFFER, verticesDataSize * sizeof(float), vertices, GL_DYNAMIC_DRAW);

  //    glBufferData(GL_ARRAY_BUFFER, verticesDataSize * sizeof(float), nullptr, GL_DYNAMIC_DRAW);

  //    if (!pingPong) {
  // i don't think we can use glMapBufferRange with GL_MAP_UNSYNCHRONIZED_BIT in a non-pingponged
  // situation, but may want to test this sometimes
  //      glBufferSubData(GL_ARRAY_BUFFER, 0, verticesDataSize * sizeof(float), vertices);
  //    } else {
  // glBufferData(GL_ARRAY_BUFFER, verticesDataSize * sizeof(float), nullptr, GL_STREAM_DRAW);
  // float *ptr = (float*)glMapBuffer(GL_ARRAY_BUFFER, GL_WRITE_ONLY);

  // the next 2 statements, as well as the invalidate_bit stuff in the 3rd statement, should do the
  // same thing: orphaning the vertexbuffer. however, on my current AMD (HD 6850), only the first
  // seems to actually work! is this an AMD driver bug? can't find anything about it on the
  // interwebz..

#ifdef __ANDROID__
  // Orphan once, then upload the original vertices without a CPU mapping/driver wait.
  mapping.glBufferData(GL_ARRAY_BUFFER, verticesDataSize * sizeof(float), nullptr, GL_STREAM_DRAW);
  mapping.glBufferSubData(GL_ARRAY_BUFFER, 0, verticesDataSize * sizeof(float), vertices);
#else
  mapping.glBufferData(GL_ARRAY_BUFFER, verticesDataSize * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
  // glInvalidateBufferData(vertexBufferID.bufferID);
  float* ptr = (float*)mapping.glMapBufferRange(
      GL_ARRAY_BUFFER, 0, verticesDataSize * sizeof(float),
      GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT);  // GL_MAP_INVALIDATE_BUFFER_BIT |
                                                      // GL_MAP_INVALIDATE_RANGE_BIT |
  if (ptr) {
    memcpy(ptr, vertices, verticesDataSize * sizeof(float));
    if (!mapping.glUnmapBuffer(GL_ARRAY_BUFFER))
      mapping.glBufferData(GL_ARRAY_BUFFER, verticesDataSize * sizeof(float), vertices, GL_DYNAMIC_DRAW);
  } else {
    mapping.glBufferSubData(GL_ARRAY_BUFFER, 0, verticesDataSize * sizeof(float), vertices);
  }
#endif

  //      glBufferData(GL_ARRAY_BUFFER, verticesDataSize * sizeof(float), vertices,
  //      GL_DYNAMIC_DRAW);

  //    }

  // this fence doesn't seem necessary. the frame swap will glflush things anyway, so as long as you
  // don't update the mesh and render stuff in the same frame, you should be okay. ^ investigate if
  // this is correct thinking. not sure. hairstyles seem to be late, so there is something wrong
  // with omitting the fence. if it's true, users of the engine will need to make sure to not update
  // and render in parallel. maybe make this an option? maybe put something about it in a future
  // manual?
  // GLsync syncObj = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
  /*fenceoff
      // delete possible previous sync object
      std::map<int, GLsync>::iterator syncIter = VAOfence.find(writeVertexArrayID);
      if (syncIter != VAOfence.end()) {
        glDeleteSync(syncIter->second);
        VAOfence.erase(syncIter);
      }
  */
  // VAOfence.insert(std::pair<int, GLsync>(writeVertexArrayID, syncObj));

  mapping.glBindVertexArray(0);
  mapping.glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void OpenGLRenderer3D::DeleteVertexBuffer(VertexBufferID vertexBufferID) {
#ifdef __ANDROID__
  ClearMobileSkinLod(vertexBufferID.vertexArrayID);
#endif
  GLuint glVertexBufferID = vertexBufferID.bufferID;
  mapping.glDeleteBuffers(1, &glVertexBufferID);

  GLuint glElementArrayID = vertexBufferID.elementArrayID;
  mapping.glDeleteBuffers(1, &glElementArrayID);

  GLuint glVertexArrayID = vertexBufferID.vertexArrayID;
  mapping.glDeleteVertexArrays(1, &glVertexArrayID);

  std::map<int, int>::iterator pingPongIter = VBOPingPongMap.find(vertexBufferID.bufferID);
  if (pingPongIter != VBOPingPongMap.end()) {
    glVertexBufferID = pingPongIter->second;
    mapping.glDeleteBuffers(1, &glVertexBufferID);
    VBOPingPongMap.erase(pingPongIter);
  }

  pingPongIter = VAOPingPongMap.find(vertexBufferID.vertexArrayID);
  if (pingPongIter != VAOPingPongMap.end()) {
    glVertexArrayID = pingPongIter->second;
    mapping.glDeleteVertexArrays(1, &glVertexArrayID);
    VAOPingPongMap.erase(pingPongIter);
  }

  pingPongIter = VAOReadIndex.find(vertexBufferID.vertexArrayID);
  if (pingPongIter != VAOReadIndex.end()) {
    VAOReadIndex.erase(pingPongIter);
  }

  /*fenceoff
      // delete sync object
      std::map<int, GLsync>::iterator syncIter = VAOfence.find(vertexBufferID.vertexArrayID);
      if (syncIter != VAOfence.end()) {
        glDeleteSync(syncIter->second);
        VAOfence.erase(syncIter);
      }
  */
}

void DrawBufferChunk(int startIndex, int count) {
  // draw buffer
  if (count > 0) {
#define BUFFER_OFFSET(i) ((char*)nullptr + (i))
#ifdef __ANDROID__
    glDrawElements(GL_TRIANGLES,count,GL_UNSIGNED_INT,BUFFER_OFFSET(startIndex*sizeof(unsigned int)));
#else
    mapping.glDrawRangeElements(GL_TRIANGLES, startIndex, startIndex + count, count,
                                GL_UNSIGNED_INT, BUFFER_OFFSET(startIndex * sizeof(unsigned int)));
#endif
  }
}

void OpenGLRenderer3D::RenderMobilePlanarShadows() {
#ifdef __ANDROID__
  // 2027.34: each player's real silhouette, flattened onto the turf along the sun (mobile_shadow
  // variant of the player shader). The shadow plane is written to depth at 1.6 cm with LESS, so
  // where limbs or two players overlap a pixel is darkened once; anything standing on the turf
  // in front of it hides it. Far LOD indices (40% of the triangles) are enough for a shadow.
  // Off on the lowest graphics setting (bodies hidden on the result page cast nothing).
  if(mobileShadowChunks.empty()||ufg::graphicsQuality.load()<1){
    mobileShadowChunks.clear();
    return;
  }
  const std::string name=ufg::MaterialShaderName(ufg::MaterialShader::Shadow);
  if(shaders.find(name)==shaders.end()){mobileShadowChunks.clear();return;}
  const std::string previous=currentShader==shaders.end()?"":currentShader->first;
  UseShader(name);
  SetMatrix("projectionMatrix",mobileMaterialProjection);SetMatrix("viewMatrix",mobileMaterialView);
  SetUniformFloat(name,"rain",ufg::rainIntensity.load());  // 2027.60: clouds take the sun
  SetUniformFloat(name,"evening",ufg::eveningMatch.load()?1.0f:0.0f);
  glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
  glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  // With a close camera (near plane 0.3 m) 1.6 cm above the turf is below depth precision at
  // 30 m: pull the plane towards the camera in depth only.
  glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1.f,-6.f);
  const VertexBufferQueueEntry* lastEntry=nullptr;int boundVao=-1,shadowLod=2;
  Matrix4 transform;
  for(const auto& chunk:mobileShadowChunks){
    if(chunk.boundVao!=boundVao){boundVao=chunk.boundVao;mapping.glBindVertexArray(boundVao);}
    if(chunk.entry!=lastEntry){
      lastEntry=chunk.entry;
      float x=0,y=0,z=0,w=0;mobileMaterialView.MultiplyVec4(chunk.entry->position.coords[0],chunk.entry->position.coords[1],chunk.entry->position.coords[2],1,x,y,z,w);
      shadowLod=z<-.3f&&1.85f*mobileMaterialProjection.elements[5]*.5f*context_height/-z<200.f?2:1;  // 2027.62
      transform.Construct(chunk.entry->position,ufg::MobilePlayerVisualScale(true),chunk.entry->rotation);
      SetMatrix("modelMatrix",transform);
      auto columns=chunk.entry->mobileSkinColumns;SetUniformFloat3Array(name,"skinColumns[0]",52,columns.data());
    }
    const auto lod=mobileSkinLods.find(std::make_tuple(chunk.buffer->GetVaoID(),chunk.start*4+shadowLod,chunk.count));
    if(lod!=mobileSkinLods.end()&&lod->second.buffer){
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,lod->second.buffer);
      glDrawElements(GL_TRIANGLES,lod->second.count,GL_UNSIGNED_INT,nullptr);
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,chunk.buffer->GetElementID());
    }else DrawBufferChunk(chunk.start,chunk.count);
  }
  mobileShadowChunks.clear();
  mapping.glBindVertexArray(0);
  glDisable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(0.f,0.f);
  glDisable(GL_BLEND);glEnable(GL_CULL_FACE);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
  UseShader(previous);
#endif
}

void OpenGLRenderer3D::RenderMobileSelfShadows(const std::deque<VertexBufferQueueEntry>& queue,
                                               const Matrix4& projection, const Matrix4& view) {
#ifdef __ANDROID__
  mobileSelfShadows.clear();
  if(!selfShadowReady||!ufg::PlayerSelfShadows(ufg::playerDetailLevel.load(),ufg::graphicsQuality.load()))return;
  // Who is large enough on the screen for a shadow of an arm to be seen, the largest first.
  struct Seen {const VertexBufferQueueEntry* entry;float height;};
  std::vector<Seen> seen;
  Matrix4 eye=view;  // MultiplyVec4 is not const
  float largest=0;
  for(const auto& entry:queue){
    if(!entry.mobileSkinned)continue;
    float x=0,y=0,z=0,w=0;
    eye.MultiplyVec4(entry.position.coords[0],entry.position.coords[1],entry.position.coords[2]+1.f,1,x,y,z,w);
    if(z>=-.2f)continue;
    const float height=1.85f*projection.elements[5]*.5f*context_height/-z;
    if(std::fabs(x*projection.elements[0]/-z)>1.f+height/context_height)continue;
    largest=std::max(largest,height);
    if(ufg::SelfShadowStrength(height)<=0.f)continue;
    seen.push_back({&entry,height});
  }
  static const bool tell=std::getenv("UFG_SHADOW_STATS")!=nullptr;
  static unsigned long frames=0;
  if(tell&&frames++%30==0)SDL_Log("UFG own shadows: %d players, the largest on the picture %.0f px",int(seen.size()),double(largest));
  if(seen.empty())return;
  std::sort(seen.begin(),seen.end(),[](const Seen& a,const Seen& b){return a.height>b.height;});
  const int side=std::min(ufg::SelfShadowGrid(int(seen.size())),ufg::graphicsQuality.load()>1?4:3),tile=kSelfShadowSize/side;
  if(int(seen.size())>side*side)seen.resize(side*side);
  const std::string name=ufg::MaterialShaderName(ufg::MaterialShader::Depth);
  if(shaders.find(name)==shaders.end())return;
  glBindFramebuffer(GL_FRAMEBUFFER,selfShadowBuffer);
  glDepthMask(GL_TRUE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDisable(GL_BLEND);
  glViewport(0,0,kSelfShadowSize,kSelfShadowSize);glClear(GL_DEPTH_BUFFER_BIT);
  glDisable(GL_CULL_FACE);  // sleeves and shorts are open at their ends
  glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.6f,3.f);
  UseShader(name);
  Matrix4 transform;
  for(size_t i=0;i<seen.size();i++){
    const auto& entry=*seen[i].entry;
    const int column=int(i)%side,row=int(i)/side;
    const Vector3 center=entry.position+Vector3(0,0,1.02f);
    mobileSelfShadows[&entry]={center,column/float(side),row/float(side),1.f/side,ufg::SelfShadowStrength(seen[i].height)};
    glViewport(column*tile,row*tile,tile,tile);
    transform.Construct(entry.position,ufg::MobilePlayerVisualScale(true),entry.rotation);
    SetMatrix("modelMatrix",transform);
    SetUniformFloat3(name,"shadowcenter",center.coords[0],center.coords[1],center.coords[2]);
    auto columns=entry.mobileSkinColumns;SetUniformFloat3Array(name,"skinColumns[0]",52,columns.data());
    VertexBuffer* buffer=entry.vertexBuffer->GetResource();
    int vao=buffer->GetVaoID();
    const auto second=VAOReadIndex.find(vao);
    if(second!=VAOReadIndex.end()&&second->second==1){const auto other=VAOPingPongMap.find(vao);if(other!=VAOPingPongMap.end())vao=other->second;}
    mapping.glBindVertexArray(vao);
    for(const auto& part:entry.vertexBufferIndices){
      // The coarse body is enough where the player is small.
      const auto lod=seen[i].height<330.f?mobileSkinLods.find(std::make_tuple(buffer->GetVaoID(),part.startIndex*4+1,part.size)):mobileSkinLods.end();
      if(lod!=mobileSkinLods.end()&&lod->second.buffer){
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,lod->second.buffer);
        glDrawElements(GL_TRIANGLES,lod->second.count,GL_UNSIGNED_INT,nullptr);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,buffer->GetElementID());
      }else DrawBufferChunk(part.startIndex,part.size);
    }
  }
  mapping.glBindVertexArray(0);
  glDisable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(0.f,0.f);glEnable(GL_CULL_FACE);
  glBindFramebuffer(GL_FRAMEBUFFER,0);
  UseShader("");
#endif
}

void OpenGLRenderer3D::RenderVertexBuffer(
    const std::deque<VertexBufferQueueEntry>& vertexBufferQueue, e_RenderMode renderMode) {
#ifdef __ANDROID__
  if(renderMode==e_RenderMode_Full&&currentShader!=shaders.end()&&(currentShader->first=="simple"||currentShader->first=="mobile")){
    SetUniformFloat2(currentShader->first,"pitchdetailparams",pitchDetailInvMean,80.f);
    SetUniformFloat(currentShader->first,"pitchdetailanisotropy",std::max(1.f,std::min(16.f,largest_supported_anisotropy)));
    if(pitchDetailTexture>=0){SetTextureUnit(4);mapping.glBindTexture(GL_TEXTURE_2D,pitchDetailTexture);SetTextureUnit(0);}
  }
#endif
#ifdef __ANDROID__
  if(currentShader!=shaders.end()&&(currentShader->first=="simple"||currentShader->first=="mobile")){
    const uint32_t colors[]={ufg::crowdHomePrimary.load(),ufg::crowdHomeSecondary.load(),ufg::crowdAwayPrimary.load(),ufg::crowdAwaySecondary.load()};
    const char* names[]={"crowdhomeprimary","crowdhomesecondary","crowdawayprimary","crowdawaysecondary"};
    for(int i=0;i<4;i++)SetUniformFloat3(currentShader->first,names[i],std::pow(float((colors[i]>>16)&255)/255.f,2.2f),std::pow(float((colors[i]>>8)&255)/255.f,2.2f),std::pow(float(colors[i]&255)/255.f,2.2f));
  }
#endif
  /*
  CPrecisionTimer myTimer;
  std::this_thread::yield();
  myTimer.Start();

  printf("it took %f milliseconds\n", myTimer.Stop() * 1000.0);
  */

  // glMatrixMode(GL_MODELVIEW);

  VertexBuffer* vertexBuffer;

  // Deprecated
  //  if (renderMode != e_RenderMode_GeometryOnly) {
  //    DO_VALIDATION;
  //    mapping.glEnable(GL_TEXTURE_2D);
  //  } else {
  //    mapping.glDisable(GL_TEXTURE_2D);
  //  }

#ifdef __ANDROID__
  const std::string originalMaterialShader=currentShader==shaders.end()?"":currentShader->first;
  const bool splitMobileMaterials=renderMode==e_RenderMode_Full&&originalMaterialShader=="mobile";
  if(splitMobileMaterials)mobileShadowChunks.clear();
  static bool materialProfileDone=false;
  const bool materialProfile=splitMobileMaterials&&!materialProfileDone&&ufg::mobilePlaying.load()&&SDL_getenv("UFG_PROFILE_MATERIAL");
  std::map<std::string,std::pair<unsigned long long,unsigned>> materialTimes;
  if(materialProfile)glFinish();
#endif
  signed int currentDiffuseTextureID = -1;
  signed int currentNormalTextureID = -1;
  signed int currentSpecularTextureID = -1;
  signed int currentIlluminationTextureID = -1;
  signed int currentBoundBuffer = -1;

  // int bufferSize = vertexBufferQueue.size();
  int bufferSwitches = 0;

  // glPolygonMode(GL_FRONT, GL_FILL);
  // glColor3f(1, 1, 1);

  // glEnableClientState(GL_VERTEX_ARRAY);

  Matrix4 transform;

  std::deque<VertexBufferQueueEntry>::const_iterator vertexBufferQueueIter =
      vertexBufferQueue.begin();
  while (vertexBufferQueueIter != vertexBufferQueue.end()) {
    const VertexBufferQueueEntry* queueEntry = &(*vertexBufferQueueIter);
    auto nextEntry=vertexBufferQueueIter+1;
    int crowdInstances=1;
#ifdef __ANDROID__
    const auto selectMaterial=[&](const VertexBufferIndex& index){
      if(!splitMobileMaterials)return false;
      const auto& material=index.material;
      const std::string desired=ufg::MaterialShaderName(ufg::MobileMaterialShader(queueEntry->mobileSkinned,material.pitchSurface,material.crowdAtlas,material.crowdVAT,material.cutout||material.goalNet));
      if(currentShader->first==desired)return false;
      UseShader(desired);
      if(!queueEntry->mobileSkinned)SampleShading(0.f);
      if(queueEntry->mobileSkinned)BindPlayerDetail(desired);
      SetMatrix("projectionMatrix",mobileMaterialProjection);SetMatrix("viewMatrix",mobileMaterialView);
      SetUniformFloat2(desired,"pitchdetailparams",pitchDetailInvMean,80.f);
      SetUniformFloat(desired,"pitchdetailanisotropy",std::max(1.f,std::min(16.f,largest_supported_anisotropy)));
      if(material.pitchSurface){  // 2027.37 original League Soccer turf inputs
        glActiveTexture(GL_TEXTURE0+8);glBindTexture(GL_TEXTURE_2D,turfMapTexture);glActiveTexture(GL_TEXTURE0);_cache_activeTextureUnit=0;
        SetUniformFloat3(desired,"origsunpos",ufg::origSunX.load(),ufg::origSunY.load(),ufg::origSunZ.load());
        SetUniformFloat3(desired,"origsuncolor",ufg::origSunR.load(),ufg::origSunG.load(),ufg::origSunB.load());
        SetUniformFloat(desired,"origsunradius",ufg::origSunRadius.load());
        SetUniformFloat(desired,"origfogscale",ufg::origFogScale.load());
        SetUniformFloat2(desired,"origviewport",ufg::origViewW.load(),ufg::origViewH.load());
      }
      const uint32_t colors[]={ufg::crowdHomePrimary.load(),ufg::crowdHomeSecondary.load(),ufg::crowdAwayPrimary.load(),ufg::crowdAwaySecondary.load()};
      const char* names[]={"crowdhomeprimary","crowdhomesecondary","crowdawayprimary","crowdawaysecondary"};
      for(int i=0;i<4;i++)SetUniformFloat3(desired,names[i],std::pow(float((colors[i]>>16)&255)/255.f,2.2f),std::pow(float((colors[i]>>8)&255)/255.f,2.2f),std::pow(float(colors[i]&255)/255.f,2.2f));
      currentDiffuseTextureID=currentNormalTextureID=currentSpecularTextureID=currentIlluminationTextureID=-1;
      return true;
    };
    if(!queueEntry->vertexBufferIndices.empty())selectMaterial(queueEntry->vertexBufferIndices.front());
    const bool instanceCrowd=renderMode==e_RenderMode_Full&&currentShader!=shaders.end()&&
        (currentShader->first=="simple"||currentShader->first.rfind("mobile",0)==0)&&!queueEntry->mobileSkinned&&
        queueEntry->vertexBufferIndices.size()==1&&queueEntry->vertexBufferIndices.front().material.crowdVAT;
    if(instanceCrowd){
      const auto& first=queueEntry->vertexBufferIndices.front();
      while(nextEntry!=vertexBufferQueue.end()&&crowdInstances<16){
        if(nextEntry->mobileSkinned||nextEntry->vertexBuffer!=queueEntry->vertexBuffer||nextEntry->vertexBufferIndices.size()!=1)break;
        const auto& other=nextEntry->vertexBufferIndices.front();
        if(!other.material.crowdVAT||other.startIndex!=first.startIndex||other.size!=first.size||
            other.material.diffuseTexture!=first.material.diffuseTexture||other.material.normalTexture!=first.material.normalTexture)break;
        ++crowdInstances;++nextEntry;
      }
    }
    SetUniformInt(currentShader->first,"crowdinstancecount",instanceCrowd&&crowdInstances>1?crowdInstances:0);
    if(instanceCrowd&&crowdInstances>1){
      std::array<float,192> columns{};int n=0;
      for(auto i=vertexBufferQueueIter;i!=nextEntry;++i){
        Matrix4 m;m.Construct(i->position,Vector3(1,1,1),i->rotation);
        for(int c=0;c<4;c++)for(int row=0;row<3;row++)columns[n++]=m.elements[row*4+c];
      }
      SetUniformFloat3Array(currentShader->first,"crowdInstanceColumns[0]",crowdInstances*4,columns.data());
    }
#endif
#ifdef __ANDROID__
    float eyeX=0,eyeY=0,eyeZ=0,eyeW=0;
    if(splitMobileMaterials&&queueEntry->mobileSkinned)mobileMaterialView.MultiplyVec4(queueEntry->position.coords[0],queueEntry->position.coords[1],queueEntry->position.coords[2],1,eyeX,eyeY,eyeZ,eyeW);
    if(splitMobileMaterials&&queueEntry->mobileSkinned)
      SampleShading(eyeZ<-.3f?1.85f*mobileMaterialProjection.elements[5]*.5f*context_height/-eyeZ:1e6f);
    // 2027: no LOD during close-ups (the intro camera flew into the line-ups and all 22
    // players popped between levels at once - a visible blink), and hysteresis per mesh so a
    // player on a threshold does not flip every frame.
    int skinLodLevel=0;
    if(splitMobileMaterials&&queueEntry->mobileSkinned&&!ufg::mobileCloseUps.load()){
      static std::map<int,int> lodMemory;
      const int vaoKey=queueEntry->vertexBuffer->GetResource()->GetVaoID();
      const int wanted=ufg::SkinLodLevel(-eyeZ,mobileMaterialProjection.elements[5],context_height);
      auto& last=lodMemory[vaoKey];
      // Moving to less detail needs a clear margin (player 15% smaller than the threshold).
      if(wanted>last&&ufg::SkinLodLevel(-eyeZ*.87f,mobileMaterialProjection.elements[5],context_height)<wanted)skinLodLevel=last;
      else skinLodLevel=wanted;
      last=skinLodLevel;
    }
    const bool skinLod=skinLodLevel>0;
#endif
    const auto drawChunk=[&](int start,int count){
      if(count<=0)return;
#ifdef __ANDROID__
      if(splitMobileMaterials&&queueEntry->mobileSkinned)
        mobileShadowChunks.push_back({queueEntry,vertexBuffer,currentBoundBuffer,start,count});
      const auto profileStart=materialProfile?ufg::metrics::Clock():0;
      const auto recordMaterial=[&](){if(materialProfile){glFinish();auto& value=materialTimes[currentShader->first];value.first+=ufg::metrics::Clock()-profileStart;++value.second;}};
      // 2026.21.5: LODs used to be built lazily the first time a level was needed - for all
      // 22 players in the same frame when the camera pulled back after the intro, a visible
      // hitch. Now both levels are prepared the first time a skinned chunk is drawn at all
      // (under the intro fade), and the simplification itself runs once per model and is
      // shared by every player using it (CPU cache keyed by mesh content).
      const auto ensureLod=[&](int vao,const MobileSkinSource& src,int level)->MobileSkinLodBuffer&{
        const auto key=std::make_tuple(vao,start*4+level,count);auto found=mobileSkinLods.find(key);
        if(found!=mobileSkinLods.end())return found->second;
        std::uint64_t sig=1469598103934665603ull;
        const auto mixIn=[&](std::uint64_t v){sig=(sig^v)*1099511628211ull;};
        mixIn(src.vertices.size());mixIn(src.indices.size());mixIn(start);mixIn(count);mixIn(level);
        for(int k=start;k<start+count&&k<(int)src.indices.size();k+=61)mixIn(src.indices[k]);
        for(size_t k=0;k<src.vertices.size();k+=997){std::uint32_t bits;std::memcpy(&bits,&src.vertices[k],4);mixIn(bits);}
        static std::map<std::uint64_t,std::pair<std::vector<unsigned>,float>> shared;
        auto cached=shared.find(sig);
        const auto began=SDL_GetPerformanceCounter();
        if(cached==shared.end()){
          const auto params=ufg::SkinLodParams(level);
          auto lod=ufg::BuildSkinLod(src.vertices.data(),src.vertices.size(),src.indices,start,count,params.ratio,params.maxError);
          cached=shared.emplace(sig,std::make_pair(std::move(lod.indices),lod.error)).first;
        }
        MobileSkinLodBuffer entry;
        if(!cached->second.first.empty()){
          glGenBuffers(1,&entry.buffer);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,entry.buffer);
          glBufferData(GL_ELEMENT_ARRAY_BUFFER,cached->second.first.size()*sizeof(unsigned),cached->second.first.data(),GL_STATIC_DRAW);
          glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,vertexBuffer->GetElementID());entry.count=cached->second.first.size();entry.error=cached->second.second;
        }
        SDL_Log("UFG skin LOD level=%d original=%d reduced=%d errorM=%.6f buildMs=%.3f",level,count,entry.count?entry.count:count,entry.error,1000.0*(SDL_GetPerformanceCounter()-began)/SDL_GetPerformanceFrequency());
        return mobileSkinLods.emplace(key,entry).first->second;
      };
      if(splitMobileMaterials&&queueEntry->mobileSkinned){
        const int vao=vertexBuffer->GetVaoID();auto source=mobileSkinSources.find(vao);
        if(source!=mobileSkinSources.end()){
          ensureLod(vao,source->second,1);ensureLod(vao,source->second,2);
        }
      }
      if(skinLod){
        const int vao=vertexBuffer->GetVaoID();auto source=mobileSkinSources.find(vao);
        if(source!=mobileSkinSources.end()){
          auto* found=&*mobileSkinLods.find(std::make_tuple(vao,start*4+skinLodLevel,count));
          if(found->second.buffer){
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,found->second.buffer);glDrawElements(GL_TRIANGLES,found->second.count,GL_UNSIGNED_INT,nullptr);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,vertexBuffer->GetElementID());recordMaterial();return;
          }
        }
      }
      if(instanceCrowd){
        const auto fan=mobileFanLods.find(vertexBuffer->GetVaoID());
        if(fan!=mobileFanLods.end()&&fan->second[0].count==count){
          float nearest=1e9f;  // the nearest of them decides for all
          for(auto i=vertexBufferQueueIter;i!=nextEntry;++i){
            float x=0,y=0,z=0,w=0;mobileMaterialView.MultiplyVec4(i->position.coords[0],i->position.coords[1],i->position.coords[2]+1.f,1,x,y,z,w);
            if(-z>-2.f)nearest=std::min(nearest,std::max(1.f,std::sqrt(x*x+y*y+z*z)));
          }
          const auto& lod=fan->second[ufg::FanLodLevel(nearest,mobileMaterialProjection.elements[5],context_height)];
          if(lod.buffer){
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,lod.buffer);
            if(crowdInstances>1)glDrawElementsInstanced(GL_TRIANGLES,lod.count,GL_UNSIGNED_INT,nullptr,crowdInstances);
            else glDrawElements(GL_TRIANGLES,lod.count,GL_UNSIGNED_INT,nullptr);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,vertexBuffer->GetElementID());
            recordMaterial();
            if(ufg::metrics::Enabled()){ufg::metrics::Add(ufg::metrics::CrowdDraw,0);for(int i=0;i<crowdInstances;i++)ufg::metrics::Add(ufg::metrics::CrowdInstance,0);}
            return;
          }
        }
      }
      if(instanceCrowd&&crowdInstances>1){
        glDrawElementsInstanced(GL_TRIANGLES,count,GL_UNSIGNED_INT,reinterpret_cast<const void*>(size_t(start)*sizeof(unsigned)),crowdInstances);
        recordMaterial();
        if(ufg::metrics::Enabled()){ufg::metrics::Add(ufg::metrics::CrowdDraw,0);for(int i=0;i<crowdInstances;i++)ufg::metrics::Add(ufg::metrics::CrowdInstance,0);}
        return;
      }
      if(instanceCrowd&&ufg::metrics::Enabled()){ufg::metrics::Add(ufg::metrics::CrowdDraw,0);ufg::metrics::Add(ufg::metrics::CrowdInstance,0);}
#endif
      DrawBufferChunk(start,count);
#ifdef __ANDROID__
      recordMaterial();
#endif
    };

    vertexBuffer = queueEntry->vertexBuffer->GetResource();
    if (currentBoundBuffer != vertexBuffer->GetVaoID()) {
      bufferSwitches++;

      int vaoID = vertexBuffer->GetVaoID();
      int pingPongReadSwitch = 0;
      std::map<int, int>::iterator pingPongIter = VAOReadIndex.find(vaoID);
      if (pingPongIter != VAOReadIndex.end()) {
        pingPongReadSwitch = pingPongIter->second;
      }

      if (pingPongReadSwitch == 1) {
        std::map<int, int>::iterator pingPongIter = VAOPingPongMap.find(vaoID);
        if (pingPongIter != VAOPingPongMap.end()) {
          vaoID = pingPongIter->second;
        }
      }

      /*
              // block on VAO update
              std::map<int, GLsync>::iterator syncIter = VAOfence.find(vaoID);
              if (syncIter != VAOfence.end()) {
                //glFlush();
                //glWaitSync(syncIter->second, 0, GL_TIMEOUT_IGNORED);
                GLenum returnVal = GL_WAIT_FAILED;
                while (returnVal != GL_ALREADY_SIGNALED && returnVal != GL_CONDITION_SATISFIED) {
                  returnVal = glClientWaitSync(syncIter->second, GL_SYNC_FLUSH_COMMANDS_BIT,
         1000000);
                  //returnVal = glClientWaitSync(syncIter->second, 0, 1000);
                  //if (returnVal == GL_TIMEOUT_EXPIRED) printf("TIMEOUT EXPIRED!\n");
                  assert(returnVal != GL_INVALID_VALUE);
                }
              }
      */

      currentBoundBuffer = vaoID;
      mapping.glBindVertexArray(vaoID);
      // glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, vertexBuffer->GetElementID());
      /*
              if (renderMode != e_RenderMode_GeometryOnly) {
                if (renderMode == e_RenderMode_Full) {
                }
              }
      */
    }

    // glPushMatrix();

    // slow, why?
#ifdef __ANDROID__
    // Shared by colour/depth passes. Native skeleton and contact coordinates stay unchanged.
    transform.Construct(queueEntry->position, ufg::MobilePlayerVisualScale(queueEntry->mobileSkinned), queueEntry->rotation);
#else
    transform.Construct(queueEntry->position, Vector3(1, 1, 1), queueEntry->rotation);
#endif
    // transform.Transpose();
    // glMultMatrixf((float*)transform.elements);
    SetMatrix("modelMatrix", transform);
#ifdef __ANDROID__
    // This also applies in the depth/shadow pass, not just the colour pass.
    SetUniformFloat(currentShader->first,"playerskin",queueEntry->mobileSkinned?1.f:0.f);
    if(queueEntry->mobileSkinned){auto columns=queueEntry->mobileSkinColumns;SetUniformFloat3Array(currentShader->first,"skinColumns[0]",52,columns.data());}
    if(splitMobileMaterials&&queueEntry->mobileSkinned){
      const auto own=mobileSelfShadows.find(queueEntry);
      const bool has=own!=mobileSelfShadows.end();
      SetUniformFloat2(currentShader->first,"shadowstate",has?own->second.strength:0.f,1.f/kSelfShadowSize);
      if(has){
        const auto& c=own->second.center.coords;
        SetUniformFloat3(currentShader->first,"shadowcenter",c[0],c[1],c[2]);
        SetUniformFloat3(currentShader->first,"shadowtile",own->second.x,own->second.y,own->second.size);
      }
      SetUniformFloat2(currentShader->first,"playerdetail",reliefTexture>=0&&meshTexture>=0&&ufg::graphicsQuality.load()>0?1.f:0.f,
                       queueEntry->vertexBuffer->GetResource()->GetVaoID()%2?1.f:-1.f);
    }
#endif

    bool sequential = true;  // buffer vertexbuffer chunks until a change happens (in texture or
                             // index, for example)
    struct BufferChunk {
      BufferChunk() {
        startIndex = 0;
        count = 0;
      }
      int startIndex;
      int count;
    };
    BufferChunk bufferChunk;

    std::deque<VertexBufferIndex>::const_iterator vertexBufferIter =
        queueEntry->vertexBufferIndices.begin();
    while (vertexBufferIter != queueEntry->vertexBufferIndices.end()) {
      // VertexBufferIndex *vbIndex = (*vertexBufferIter).get();
      const VertexBufferIndex* vbIndex = &(*vertexBufferIter);
#ifdef __ANDROID__
      // 2027.47: no supporters in training - the stands' crowd layers (atlas and VAT) are part
      // of the stadium model, so they are skipped here (match.cpp only removes detailed fans).
      if((vbIndex->material.crowdAtlas||vbIndex->material.crowdVAT)&&ufg::training::IsCrowdDisabled()){
        if(sequential&&bufferChunk.count>0)drawChunk(bufferChunk.startIndex,bufferChunk.count);
        bufferChunk.count=0;sequential=false;
        ++vertexBufferIter;
        continue;
      }
      if(splitMobileMaterials){
        const auto& m=vbIndex->material;
        const std::string desired=ufg::MaterialShaderName(ufg::MobileMaterialShader(queueEntry->mobileSkinned,m.pitchSurface,m.crowdAtlas,m.crowdVAT,m.cutout||m.goalNet));
        if(currentShader->first!=desired){
          if(sequential&&bufferChunk.count>0)drawChunk(bufferChunk.startIndex,bufferChunk.count);
          bufferChunk.count=0;sequential=false;
          selectMaterial(*vbIndex);SetMatrix("modelMatrix",transform);
          SetUniformInt(currentShader->first,"crowdinstancecount",0);
          if(queueEntry->mobileSkinned){auto columns=queueEntry->mobileSkinColumns;SetUniformFloat3Array(currentShader->first,"skinColumns[0]",52,columns.data());}
        }
      }
#endif

      if (renderMode != e_RenderMode_GeometryOnly) {
        int diffuseTextureID = 0;
        int normalTextureID = 0;
        int specularTextureID = 0;
        int illuminationTextureID = 0;
        if (vbIndex->material.diffuseTexture) {
          diffuseTextureID = vbIndex->material.diffuseTexture->GetResource()->GetID();
        }

        if (renderMode == e_RenderMode_Full) {
          if (vbIndex->material.normalTexture) {
            normalTextureID = vbIndex->material.normalTexture->GetResource()->GetID();
          }
          if (vbIndex->material.specularTexture) {
            specularTextureID = vbIndex->material.specularTexture->GetResource()->GetID();
          }
          if (vbIndex->material.illuminationTexture) {
            illuminationTextureID = vbIndex->material.illuminationTexture->GetResource()->GetID();
          }
        }

        if (diffuseTextureID != currentDiffuseTextureID ||
            normalTextureID != currentNormalTextureID ||
            specularTextureID != currentSpecularTextureID ||
            illuminationTextureID != currentIlluminationTextureID) {
          if (sequential) {
            drawChunk(bufferChunk.startIndex, bufferChunk.count);
            sequential = false;
          }

          bool has_normal = false;
          bool has_specular = false;
          bool has_illumination = false;
          if (normalTextureID != 0)
            has_normal = true;
          if (specularTextureID != 0)
            has_specular = true;
          if (illuminationTextureID != 0)
            has_illumination = true;

          if (renderMode == e_RenderMode_Full) {
            if (has_normal && normalTextureID != currentNormalTextureID) {
              SetTextureUnit(1);
              mapping.glBindTexture(GL_TEXTURE_2D, normalTextureID);
            }
            if (has_specular && specularTextureID != currentSpecularTextureID) {
              SetTextureUnit(2);
              mapping.glBindTexture(GL_TEXTURE_2D, specularTextureID);
            }
            if (has_illumination && illuminationTextureID != currentIlluminationTextureID) {
              SetTextureUnit(3);
              mapping.glBindTexture(GL_TEXTURE_2D, illuminationTextureID);
            }
          }

          SetTextureUnit(0);
          mapping.glBindTexture(GL_TEXTURE_2D, diffuseTextureID);
#ifdef __ANDROID__
          if(vbIndex->material.pitchSurface&&diffuseTextureID>0)ConfigurePitchTexture(diffuseTextureID);
#endif

          if (renderMode == e_RenderMode_Full) {
            // SetUniformFloat("simple", "shininess", vbIndex->material.shininess * 60 + 1);
            // SetUniformFloat("simple", "specular", vbIndex->material.specular_amount);
            // SetUniformFloat("simple", "self_illumination",
            // vbIndex->material.self_illumination.coords[0]); SetUniformFloat3("simple",
            // "materialparams", vbIndex->material.shininess * 60 + 1,
            // vbIndex->material.specular_amount, vbIndex->material.self_illumination.coords[0]);
            SetUniformFloat3(currentShader->first, "materialparams", vbIndex->material.shininess,
                             vbIndex->material.specular_amount,
                             vbIndex->material.self_illumination.coords[0]);

            // SetUniformInt("simple", "has_normal", (int)has_normal);
            // SetUniformInt("simple", "has_specular", (int)has_specular);
            // SetUniformInt("simple", "has_illumination", (int)has_illumination);
            SetUniformFloat3(currentShader->first, "materialbools", static_cast<float>(has_normal),
                             static_cast<float>(has_specular),
                             static_cast<float>(has_illumination));
#ifdef __ANDROID__
            // One shared clock animates every rear supporter in the vertex/fragment
            // shader. The world-position hash offsets rows so they never clap in lockstep.
            // 2027.57: people and boards live in real time; the net and the posts of the goal are
            // moved by the ball, on the clock of the match.
            const bool stands = vbIndex->material.crowdVAT || vbIndex->material.crowdAtlas ||
                                vbIndex->material.adBoardAtlas || vbIndex->material.adBoard;
            SetUniformFloat2(currentShader->first, "crowdparams",
                             vbIndex->material.crowdVAT ? 2.0f : (vbIndex->material.crowdAtlas ? 1.0f : 0.0f),
                             stands ? ufg::standsSeconds.load() : ufg::crowdTimeSeconds.load());
            SetUniformFloat(currentShader->first, "crowdenergy", ufg::crowdExcitement.load());
            SetUniformFloat(currentShader->first, "crowdjoyside", ufg::crowdJoySide.load());
            SetUniformFloat(currentShader->first, "pitchsurface", vbIndex->material.pitchSurface ? 1.0f : 0.0f);
            SetUniformFloat(currentShader->first, "goalnet", vbIndex->material.goalNet ? 1.0f : 0.0f);
            SetUniformFloat(currentShader->first, "adboard", vbIndex->material.adBoardAtlas ? 2.0f : vbIndex->material.adBoard ? 1.0f : 0.0f);
            SetUniformFloat(currentShader->first, "rain", ufg::rainIntensity.load());
            SetUniformFloat(currentShader->first, "kitsoak", ufg::kitSoak.load());
            if (vbIndex->material.pitchSurface)  // 2027.37 original / UFG turf
              SetUniformFloat(currentShader->first, "turforiginal", ufg::turfOriginal.load() ? 1.0f : 0.0f);
            SetUniformFloat(currentShader->first, "evening", ufg::eveningMatch.load() ? 1.0f : 0.0f);
            SetUniformFloat(currentShader->first, "keylight", ufg::mobileKeyLight.load());
            const bool ringing = vbIndex->material.goalNet || vbIndex->material.goalFrame;
            SetUniformFloat(currentShader->first, "goalframe", ringing ? 1.0f : 0.0f);
            if (ringing)
              SetUniformFloat3(currentShader->first, "frameshake", ufg::frameShakeSide.load(),
                               ufg::frameShakeStrength.load(), ufg::frameShakeStart.load());
            if (vbIndex->material.goalNet) {
              SetUniformFloat3(currentShader->first, "netimpact", ufg::netImpactX.load(),
                               ufg::netImpactY.load(), ufg::netImpactZ.load());
              SetUniformFloat2(currentShader->first, "netimpactparams",
                               ufg::netImpactStrength.load(), ufg::netImpactStart.load());
            }
            SetUniformFloat(currentShader->first, "crowddetailcolumns",
                float(ufg::crowdDetailColumns.load()));
#endif
          }

          currentDiffuseTextureID = diffuseTextureID;
          currentNormalTextureID = normalTextureID;
          currentSpecularTextureID = specularTextureID;
          currentIlluminationTextureID = illuminationTextureID;
        }
      }  // if !GeometryOnly

      int start = vbIndex->startIndex;
      int count = vbIndex->size;

      // if (currentShader->first == "zphase") printf("drawing %i elements in zphase
      // mode\n", count);

      if (sequential)
        if (bufferChunk.startIndex + bufferChunk.count != start) {
          drawChunk(bufferChunk.startIndex, bufferChunk.count);
          sequential = false;
        }

      // if (sequential) if (vertexBufferIter + 1 == queueEntry->vertexBufferIndices.end())
      // sequential = false; // data end
      if (sequential) {
        // add to buffer
        bufferChunk.count += count;
      } else {
        // reset buffer
        bufferChunk.startIndex = start;
        bufferChunk.count = count;
        sequential = true;
      }

      vertexBufferIter++;

      if (sequential)
        if (vertexBufferIter == queueEntry->vertexBufferIndices.end()) {
          drawChunk(bufferChunk.startIndex, bufferChunk.count);
          sequential = false;
        }
    }

    vertexBufferQueueIter=nextEntry;
  }
#ifdef __ANDROID__
  if(splitMobileMaterials)UseShader(originalMaterialShader);
  SampleShading(0.f);  // 2027.62: it used to stay on for the seats, the sky, the shadows and the rain
  if(materialProfile){materialProfileDone=true;for(const auto& entry:materialTimes)SDL_Log("UFG material probe %s draws=%u forcedFinishMs=%.3f",entry.first.c_str(),entry.second.second,entry.second.first/1e6);}
#endif
#ifdef __ANDROID__
  if(currentShader!=shaders.end())SetUniformInt(currentShader->first,"crowdinstancecount",0);
#endif

  // printf("%i buffer switches\n", bufferSwitches);

  if (renderMode != e_RenderMode_GeometryOnly) {
    if (renderMode == e_RenderMode_Full) {
      SetTextureUnit(1);
      mapping.glBindTexture(GL_TEXTURE_2D, 0);
      SetTextureUnit(2);
      mapping.glBindTexture(GL_TEXTURE_2D, 0);
      SetTextureUnit(3);
      mapping.glBindTexture(GL_TEXTURE_2D, 0);
    }
    SetTextureUnit(0);
    mapping.glBindTexture(GL_TEXTURE_2D, 0);
  }

  mapping.glBindVertexArray(0);
}

void OpenGLRenderer3D::RenderAABB(std::list<VertexBufferQueueEntry>& vertexBufferQueue) {
  /* VK: Not used. Delete it
#ifndef __ANDROID__
  mapping.glDisable(GL_LIGHTING);
#endif
  mapping.glPolygonMode(GL_FRONT, GL_FILL);
  mapping.glColor3f(0, 1, 0);

  mapping.glBegin(GL_LINES);

  auto vertexBufferQueueIter = vertexBufferQueue.begin();
  while (vertexBufferQueueIter != vertexBufferQueue.end()) {
    VertexBufferQueueEntry *queueEntry = &(*vertexBufferQueueIter);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.minxyz.coords[1], queueEntry->aabb.minxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.maxxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.minxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.maxxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.minxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.maxxyz.coords[1],
  queueEntry->aabb.maxxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);


    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.minxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.minxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.maxxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.maxxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);


    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0],
  queueEntry->aabb.minxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.minxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.maxxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0], queueEntry->aabb.maxxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    vertexBufferQueueIter++;
  }

  mapping.glEnd();
  */
}

void OpenGLRenderer3D::RenderAABB(std::list<LightQueueEntry>& lightQueue) {
  /* VK: Not used. Delete it
#ifndef __ANDROID__
  mapping.glDisable(GL_LIGHTING);
#endif
  mapping.glPolygonMode(GL_FRONT, GL_FILL);
  mapping.glColor3f(0, 0, 1);

  mapping.glBegin(GL_LINES);

  auto lightQueueIter = lightQueue.begin();
  while (lightQueueIter != lightQueue.end()) {
    LightQueueEntry *queueEntry = &(*lightQueueIter);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.minxyz.coords[1], queueEntry->aabb.minxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.maxxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.minxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.maxxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.minxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.maxxyz.coords[1],
  queueEntry->aabb.maxxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);


    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.minxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.minxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.maxxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.maxxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);


    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0],
  queueEntry->aabb.minxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0], queueEntry->aabb.minxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.minxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0], queueEntry->aabb.maxxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.minxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0], queueEntry->aabb.maxxyz.coords[1],
  queueEntry->aabb.minxyz.coords[2]); mapping.glVertex3f(queueEntry->aabb.maxxyz.coords[0],
  queueEntry->aabb.maxxyz.coords[1], queueEntry->aabb.maxxyz.coords[2]);

    lightQueueIter++;
  }

  mapping.glEnd();
   */
}

// lights

void OpenGLRenderer3D::SetLight(const Vector3& position, const Vector3& color, float radius) {
  /* VK: Not used. Delete it
  Vector3 pos = position;

  //printf("%f %f %f\n", cameraPos.coords[0], cameraPos.coords[1], cameraPos.coords[2]);

  GLfloat positionF[4] = { pos.coords[0], pos.coords[1], pos.coords[2], 1.0 };
  mapping.glLightfv(GL_LIGHT0, GL_POSITION, positionF);
  SetUniformFloat3(currentShader->first, "lightPosition", pos.coords[0], pos.coords[1],
  pos.coords[2]);

  GLfloat diffuseF[4] = { color.coords[0], color.coords[1], color.coords[2], radius };
  mapping.glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuseF);

  GLfloat specular[3] = { 1, 1, 1 };
  mapping.glLightfv(GL_LIGHT0, GL_SPECULAR, specular);

  mapping.glEnable(GL_LIGHT0);
  */
}

// textures

GLenum GetGLPixelFormat(e_PixelFormat pixelFormat) {
  GLenum format = GL_RGB;

  switch (pixelFormat) {
    case e_PixelFormat_R: return GL_RED;
    case e_PixelFormat_RG: return GL_RG;
    case e_PixelFormat_Alpha:
      format = GL_ALPHA;
      break;
    case e_PixelFormat_RGB:
      format = GL_RGB;
      break;
    case e_PixelFormat_RGBA:
      format = GL_RGBA;
      break;  // todo: BGRA preferred on windows?
    case e_PixelFormat_DepthComponent:
      format = GL_DEPTH_COMPONENT;
      break;
    case e_PixelFormat_Luminance:
      Log(e_Error, "OpenGLRenderer3D", "GetGLPixelFormat", "e_PixelFormat_Luminance not supported");
      break;
  }

  return format;
}

GLenum GetGLInternalPixelFormat(e_InternalPixelFormat pixelFormat) {
#ifdef __ANDROID__
  if (mobilePackedBuffers && (pixelFormat == e_InternalPixelFormat_RGBA16F ||
      pixelFormat == e_InternalPixelFormat_RGBA16 || pixelFormat == e_InternalPixelFormat_RGBA32F))
    return GL_RGBA8;
#endif
  GLenum format = GL_RGB8;

  switch (pixelFormat) {
    case e_InternalPixelFormat_R16F: return GL_R16F;
    case e_InternalPixelFormat_RG16F: return GL_RG16F;
    case e_InternalPixelFormat_RGB8:
#ifdef __ANDROID__
      format = GL_RGBA8; // Three-channel targets cannot generate mipmaps on some Adreno drivers.
#else
      format = GL_RGB8;
#endif
      break;
    case e_InternalPixelFormat_SRGB8:
#ifdef __ANDROID__
      format = GL_SRGB8_ALPHA8;
#else
      format = GL_SRGB8;
#endif
      break;
    case e_InternalPixelFormat_RGB16:
      format = GL_RGB16;
      break;
    case e_InternalPixelFormat_RGBA4:
      format = GL_RGBA4;
      break;
    case e_InternalPixelFormat_RGBA8:
      format = GL_RGBA8;
      break;
    case e_InternalPixelFormat_SRGBA8:
      format = GL_SRGB8_ALPHA8;
      break;
    case e_InternalPixelFormat_RGBA16:
      format = GL_RGBA16;
      break;
    case e_InternalPixelFormat_RGBA16F:
      format = GL_RGBA16F;
      break;
    case e_InternalPixelFormat_RGBA32F:
      format = GL_RGBA32F;
      break;
    case e_InternalPixelFormat_RGB5_A1:
      format = GL_RGB5_A1;
      break;
    case e_InternalPixelFormat_DepthComponent:
      format = GL_DEPTH_COMPONENT;
      break;
    case e_InternalPixelFormat_DepthComponent16:
      format = GL_DEPTH_COMPONENT16;
      break;
    case e_InternalPixelFormat_DepthComponent24:
      format = GL_DEPTH_COMPONENT24;
      break;
    case e_InternalPixelFormat_DepthComponent32:
      format = GL_DEPTH_COMPONENT32;
      break;
    case e_InternalPixelFormat_DepthComponent32F:
      format = GL_DEPTH_COMPONENT32F;
      break;
    case e_InternalPixelFormat_StencilIndex8:
      format = GL_STENCIL_INDEX8;
      break;
  }

  return format;
}

int OpenGLRenderer3D::CreateTexture(e_InternalPixelFormat internalPixelFormat,
                                    e_PixelFormat pixelFormat, int width, int height, bool alpha,
                                    bool repeat, bool mipmaps, bool filter, bool multisample,
                                    bool compareDepth) {
  /*
      if (pot(source->w) != source->w || pot(source->h) != source->h) {
        Log(e_Warning, "OpenGLRenderer3D", "CreateTexture", "Non-power-of-2 texture!");
      }
  */

  GLuint texID;
  mapping.glGenTextures(1, &texID);
  const GLenum allocatedFormat=GetGLInternalPixelFormat(internalPixelFormat);
  GLenum uploadFormat=GetGLPixelFormat(pixelFormat);
#ifdef __ANDROID__
  if(allocatedFormat==GL_RGBA8||allocatedFormat==GL_SRGB8_ALPHA8)uploadFormat=GL_RGBA;
#endif
  texturePixelFormats[texID]=uploadFormat==GL_RGBA?e_PixelFormat_RGBA:pixelFormat;
  BindTexture(texID);

  GLint filter_min, filter_mag;

  if (filter == true) {
    filter_min = (mipmaps) ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
    filter_mag = GL_LINEAR;
  } else {
    filter_min = (mipmaps) ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
    filter_mag = GL_NEAREST;
  }

  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
                          (repeat) ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
                          (repeat) ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter_min);
  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter_mag);
  if (internalPixelFormat == e_InternalPixelFormat_DepthComponent16 ||
      internalPixelFormat == e_InternalPixelFormat_DepthComponent24 ||
      internalPixelFormat == e_InternalPixelFormat_DepthComponent32 ||
      internalPixelFormat == e_InternalPixelFormat_DepthComponent32F) {
    // XXglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    if (compareDepth) {
      mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
      mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    }
    //      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    //      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    // glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    // Post-GLSL 1.3, DEPTH_TEXTURE_MODE is deprecated and GLSL behaves as if its always set to
    // LUMINANCE
    // glTexParameteri(GL_TEXTURE_2D, GL_DEPTH_TEXTURE_MODE, GL_INTENSITY);
    // glTexParameteri(GL_TEXTURE_2D, GL_DEPTH_TEXTURE_MODE, GL_LUMINANCE);
  }

  if (filter) {
    SetMaxAnisotropy();
  }

  GLenum uploadType = GL_UNSIGNED_BYTE;
#ifdef __ANDROID__
  switch (internalPixelFormat) {
    case e_InternalPixelFormat_R16F:
    case e_InternalPixelFormat_RG16F:
    case e_InternalPixelFormat_RGBA16F:
    case e_InternalPixelFormat_RGBA16:
    case e_InternalPixelFormat_RGB16: uploadType = GL_HALF_FLOAT; break;
    case e_InternalPixelFormat_RGBA32F:
    case e_InternalPixelFormat_DepthComponent32F:
    case e_InternalPixelFormat_DepthComponent32: uploadType = GL_FLOAT; break;
    case e_InternalPixelFormat_DepthComponent16: uploadType = GL_UNSIGNED_SHORT; break;
    case e_InternalPixelFormat_DepthComponent24: uploadType = GL_UNSIGNED_INT; break;
    default: break;
  }
#endif
#ifdef __ANDROID__
  if (mobilePackedBuffers && GetGLInternalPixelFormat(internalPixelFormat) == GL_RGBA8)
    uploadType = GL_UNSIGNED_BYTE;
#endif
  if (!multisample) {
    mapping.glTexImage2D(GL_TEXTURE_2D, 0, allocatedFormat, width,
                         height, 0, uploadFormat, uploadType, nullptr);
  } else {
    // todo: needs opengl 3.2 libs!
    // glTexImage2DMultiSample(GL_TEXTURE_2D_MULTISAMPLE_ARRAY, 5,
    // GetGLInternalPixelFormat(internalPixelFormat), width, height, GL_TRUE);
  }

  /* test if this actually helps
      GLclampf prior = (width * height) / 1048576.0; // 1024*1024 tex = max priority
      //printf("%f\n", (pot(source->w) * pot(source->h)) / 1048576.0);
      glPrioritizeTextures(1, (const GLuint*)&texID, &prior);
  */
  BindTexture(0);

  return texID;
}

void OpenGLRenderer3D::ResizeTexture(int textureID, SDL_Surface* source,
                                     e_InternalPixelFormat internalPixelFormat,
                                     e_PixelFormat pixelFormat, bool alpha, bool mipmaps) {
#ifdef __ANDROID__
  pitchTextureSampling.erase(textureID);
#endif
  BindTexture(textureID);
  int x = 0;
  int y = 0;
  int width = source->w;
  int height = source->h;

  const GLenum allocatedFormat=GetGLInternalPixelFormat(internalPixelFormat);
  GLenum format=GetGLPixelFormat(pixelFormat);
#ifdef __ANDROID__
  if(allocatedFormat==GL_RGBA8||allocatedFormat==GL_SRGB8_ALPHA8)format=GL_RGBA;
#endif
  TextureUploadSurface upload(source,format==GL_RGB);
  if(!upload.image){Log(e_Error,"OpenGLRenderer3D","ResizeTexture",SDL_GetError());return;}
  texturePixelFormats[textureID]=format==GL_RGBA?e_PixelFormat_RGBA:pixelFormat;
  mapping.glPixelStorei(GL_UNPACK_ALIGNMENT,4);
  mapping.glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
  mapping.glTexImage2D(GL_TEXTURE_2D, 0, allocatedFormat, width,
                       height, 0, format, GL_UNSIGNED_BYTE, upload.image->pixels);

  if (mipmaps) {
    mapping.glGenerateMipmap(GL_TEXTURE_2D);
  }

  bool repeat = false;
  bool filter = true;
  if (!mipmaps)
    filter = false;  // <-- todo: hack
  GLint filter_min, filter_mag;

  if (filter == true) {
    filter_min = (mipmaps) ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
    filter_mag = GL_LINEAR;
    // glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &largest_supported_anisotropy);
    SetMaxAnisotropy();
  } else {
    filter_min = (mipmaps) ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
    filter_mag = GL_NEAREST;
  }

  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
                          (repeat) ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
                          (repeat) ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter_min);
  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter_mag);
  if (internalPixelFormat == e_InternalPixelFormat_DepthComponent16 ||
      internalPixelFormat == e_InternalPixelFormat_DepthComponent24 ||
      internalPixelFormat == e_InternalPixelFormat_DepthComponent32 ||
      internalPixelFormat == e_InternalPixelFormat_DepthComponent32F) {
    mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    // Post-GLSL 1.3, DEPTH_TEXTURE_MODE is deprecated and GLSL behaves as if
    // its always set to LUMINANCE
    // mapping.glTexParameteri(GL_TEXTURE_2D, GL_DEPTH_TEXTURE_MODE, GL_INTENSITY);
  }

  // GLclampf prior = (width * height) / 1048576.0; // 1024*1024 tex = max priority
  // printf("%f\n", (pot(source->w) * pot(source->h)) / 1048576.0);
  // glPrioritizeTextures(1, (const GLuint*)&textureID, &prior);

  BindTexture(0);
}

void OpenGLRenderer3D::UpdateTexture(int textureID, SDL_Surface* source, bool alpha, bool mipmaps) {
#ifdef __ANDROID__
  pitchTextureSampling.erase(textureID);
#endif
  mapping.glBindTexture(GL_TEXTURE_2D, textureID);

  GLint type1 = GL_RGBA8;
  const auto allocated=texturePixelFormats.find(textureID);
  const GLenum type2=allocated!=texturePixelFormats.end()?GetGLPixelFormat(allocated->second):((alpha)?GL_RGBA:GL_RGB);

  int x = 0;
  int y = 0;
  int w = source->w;
  int h = source->h;

  TextureUploadSurface upload(source,type2==GL_RGB);
  if(!upload.image){Log(e_Error,"OpenGLRenderer3D","UpdateTexture",SDL_GetError());return;}
  mapping.glPixelStorei(GL_UNPACK_ALIGNMENT,4);
  mapping.glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
  mapping.glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, type2, GL_UNSIGNED_BYTE, upload.image->pixels);

  if (mipmaps) {
    mapping.glGenerateMipmap(GL_TEXTURE_2D);
  }
  GLint filter_min, filter_mag;

  bool filter = true;

  if (filter == true) {
    filter_min = (mipmaps) ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
    filter_mag = GL_LINEAR;
    // glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &largest_supported_anisotropy);
    SetMaxAnisotropy();
  } else {
    filter_min = (mipmaps) ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
    filter_mag = GL_NEAREST;
  }

  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter_min);
  mapping.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter_mag);

  BindTexture(0);
}

void OpenGLRenderer3D::DeleteTexture(int textureID) {
#ifdef __ANDROID__
  pitchTextureSampling.erase(textureID);
#endif
  texturePixelFormats.erase(textureID);
  GLuint texID = textureID;
  // printf("deleting tex id: %i\n", textureID);
  mapping.glDeleteTextures(1, &texID);
}

void OpenGLRenderer3D::CopyFrameBufferToTexture(int textureID, int width, int height) {
  mapping.glBindTexture(GL_TEXTURE_2D, textureID);
  mapping.glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
}

void OpenGLRenderer3D::BindTexture(int textureID) {
  mapping.glBindTexture(GL_TEXTURE_2D, (GLuint)textureID);
}

void OpenGLRenderer3D::SetTextureUnit(int textureUnit) {
  if (textureUnit != _cache_activeTextureUnit) {
    // assert(glActiveTexture);
    mapping.glActiveTexture(GL_TEXTURE0 + (GLuint)textureUnit);
    _cache_activeTextureUnit = textureUnit;
  }
}

void OpenGLRenderer3D::SetClientTextureUnit(int textureUnit) {
  // assert(glClientActiveTexture);
  mapping.glClientActiveTexture(GL_TEXTURE0 + (GLuint)textureUnit);
}

void OpenGLRenderer3D::SetMaxAnisotropy() {
  // #ifndef __gl_glcorearb_h_  // Can be used to check for Core Profile Mode on Linux
  if (largest_supported_anisotropy > 1)
    mapping.glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT,
                            std::min(largest_supported_anisotropy, 16.0f));
  // #endif
}
#ifdef __ANDROID__
void OpenGLRenderer3D::ConfigurePitchTexture(int textureID){
  // Called with this texture bound. Cache per object; reset on resize/delete.
  if(textureID<=0||!pitchTextureSampling.emplace(textureID,true).second)return;
  mapping.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
  mapping.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  if(largest_supported_anisotropy>1.f)
    mapping.glTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_MAX_ANISOTROPY_EXT,std::min(16.f,largest_supported_anisotropy));
}
void OpenGLRenderer3D::InitializePitchDetail(){
  {
    const auto began=SDL_GetPerformanceCounter();
    const auto map=ufg::turf::BuildMap();
    glGenTextures(1,&turfMapTexture);glActiveTexture(GL_TEXTURE0+8);glBindTexture(GL_TEXTURE_2D,turfMapTexture);
    glTexStorage2D(GL_TEXTURE_2D,8,GL_RGBA8,ufg::turf::kMapSize,ufg::turf::kMapSize);
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,ufg::turf::kMapSize,ufg::turf::kMapSize,GL_RGBA,GL_UNSIGNED_BYTE,map.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glActiveTexture(GL_TEXTURE0);_cache_activeTextureUnit=0;
    SDL_Log("UFG turf map: %.0f ms",1000.*double(SDL_GetPerformanceCounter()-began)/double(SDL_GetPerformanceFrequency()));
  }
  SDL_Surface* raw=IMG_Load("media/textures/pitch/seamlessgrass08.png");
  if(!raw){SDL_LogWarn(SDL_LOG_CATEGORY_RENDER,"Pitch detail unavailable; retaining base turf");return;}
  SDL_Surface* photo=SDL_ConvertSurfaceFormat(raw,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(raw);
  if(!photo)return;
  double sum=0;unsigned samples=0;
  const auto linear=[](float c){c/=255.f;return c<=.04045f?c/12.92f:std::pow((c+.055f)/1.055f,2.4f);};
  for(int y=0;y<photo->h;y+=std::max(1,photo->h/64))for(int x=0;x<photo->w;x+=std::max(1,photo->w/64)){
    const Uint8* p=static_cast<const Uint8*>(photo->pixels)+y*photo->pitch+x*4;
    sum+=linear(p[0])*.2126+linear(p[1])*.7152+linear(p[2])*.0722;++samples;
  }
  pitchDetailInvMean=float(1.0/std::max(.001,sum/std::max(1u,samples)));
  pitchDetailTexture=CreateTexture(e_InternalPixelFormat_SRGBA8,e_PixelFormat_RGBA,photo->w,photo->h,false,true,true,true,false);
  UpdateTexture(pitchDetailTexture,photo,false,true);SDL_FreeSurface(photo);
  BindTexture(pitchDetailTexture);ConfigurePitchTexture(pitchDetailTexture);
  mapping.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
  mapping.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);BindTexture(0);
  // Startup-only validation, never a per-frame driver synchronization.
  if(mapping.glGetError()!=GL_NO_ERROR){
    DeleteTexture(pitchDetailTexture);pitchDetailTexture=-1;pitchDetailInvMean=0;
    SDL_LogWarn(SDL_LOG_CATEGORY_RENDER,"Pitch detail upload failed; retaining base turf");
  }
}
void OpenGLRenderer3D::InitializePlayerDetail(){
  minSampleShading=nullptr;sampleShadingOn=false;sampleShadingShare=0.f;selfShadowReady=false;
  GLint samples=0,major=0,minor=0;
  glGetIntegerv(GL_SAMPLES,&samples);glGetIntegerv(GL_MAJOR_VERSION,&major);glGetIntegerv(GL_MINOR_VERSION,&minor);
  if(samples>1&&(major*10+minor>=32||SDL_GL_ExtensionSupported("GL_OES_sample_shading"))){
    minSampleShading=reinterpret_cast<MinSampleShading>(SDL_GL_GetProcAddress("glMinSampleShading"));
    if(!minSampleShading)minSampleShading=reinterpret_cast<MinSampleShading>(SDL_GL_GetProcAddress("glMinSampleShadingOES"));
  }
  const auto load=[this](const char* file){
    SDL_Surface* raw=IMG_Load(file);
    SDL_Surface* picture=raw?SDL_ConvertSurfaceFormat(raw,SDL_PIXELFORMAT_RGBA32,0):nullptr;
    if(raw)SDL_FreeSurface(raw);
    if(!picture)return -1;
    const int texture=CreateTexture(e_InternalPixelFormat_RGBA8,e_PixelFormat_RGBA,picture->w,picture->h,false,true,true,true,false);
    UpdateTexture(texture,picture,false,true);SDL_FreeSurface(picture);
    return texture;
  };
  reliefTexture=load("media/objects/players/textures/garment_relief.png");
  meshTexture=load("media/objects/players/textures/kit_mesh.png");
  if(meshTexture>=0){
    BindTexture(meshTexture);
    mapping.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    mapping.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);BindTexture(0);
  }
  // 2 MB of depth, compared by the sampler itself (four neighbours a look).
  glGenTextures(1,&selfShadowTexture);
  glActiveTexture(GL_TEXTURE0+6);glBindTexture(GL_TEXTURE_2D,selfShadowTexture);
  glTexStorage2D(GL_TEXTURE_2D,1,GL_DEPTH_COMPONENT16,kSelfShadowSize,kSelfShadowSize);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
  glActiveTexture(GL_TEXTURE0);_cache_activeTextureUnit=0;
  glGenFramebuffers(1,&selfShadowBuffer);glBindFramebuffer(GL_FRAMEBUFFER,selfShadowBuffer);
  glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,selfShadowTexture,0);
  const GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);
  selfShadowReady=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
  glBindFramebuffer(GL_FRAMEBUFFER,0);
  if(mapping.glGetError()!=GL_NO_ERROR)selfShadowReady=false;
  SDL_Log("UFG players: MSAA %d, SSAA %s, folds %s, own shadows %s",samples,minSampleShading?"yes":"no",
          reliefTexture>=0?"yes":"no",selfShadowReady?"yes":"no");
}
// What the player shader needs, once a frame and shader (uniforms) and again after other passes (units).
void OpenGLRenderer3D::BindPlayerDetail(const std::string& shader){
  glActiveTexture(GL_TEXTURE0+5);glBindTexture(GL_TEXTURE_2D,reliefTexture>=0?reliefTexture:0);
  glActiveTexture(GL_TEXTURE0+6);glBindTexture(GL_TEXTURE_2D,selfShadowTexture);
  glActiveTexture(GL_TEXTURE0+7);glBindTexture(GL_TEXTURE_2D,meshTexture>=0?meshTexture:0);
  glActiveTexture(GL_TEXTURE0);_cache_activeTextureUnit=0;
}
#endif
// frame buffer objects

GLenum GetGLTargetAttachment(e_TargetAttachment targetAttachment) {
  GLenum target = GL_FRONT;

  switch (targetAttachment) {
    case e_TargetAttachment_None:
      target = GL_NONE;
      break;
    case e_TargetAttachment_Front:
      target = GL_FRONT_LEFT;
      break;
    case e_TargetAttachment_Back:
      target = GL_BACK_LEFT;
      break;
    case e_TargetAttachment_Depth:
      target = GL_DEPTH_ATTACHMENT;
      break;
    case e_TargetAttachment_Stencil:
      target = GL_STENCIL_ATTACHMENT;
      break;
    case e_TargetAttachment_Color0:
      target = GL_COLOR_ATTACHMENT0;
      break;
    case e_TargetAttachment_Color1:
      target = GL_COLOR_ATTACHMENT1;
      break;
    case e_TargetAttachment_Color2:
      target = GL_COLOR_ATTACHMENT2;
      break;
    case e_TargetAttachment_Color3:
      target = GL_COLOR_ATTACHMENT3;
      break;
  }

  return target;
}

int OpenGLRenderer3D::CreateFrameBuffer() {
  GLuint id;
  mapping.glGenFramebuffers(1, &id);
  return id;
}

void OpenGLRenderer3D::DeleteFrameBuffer(int fbID) {
  const GLuint id = fbID;
  mapping.glDeleteFramebuffers(1, &id);
}

void OpenGLRenderer3D::BindFrameBuffer(int fbID) {
  mapping.glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fbID);
}

void OpenGLRenderer3D::SetFrameBufferRenderBuffer(e_TargetAttachment targetAttachment, int rbID) {
  mapping.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GetGLTargetAttachment(targetAttachment),
                                    GL_RENDERBUFFER, rbID);
}

void OpenGLRenderer3D::SetFrameBufferTexture2D(e_TargetAttachment targetAttachment, int texID) {
  mapping.glFramebufferTexture2D(GL_FRAMEBUFFER, GetGLTargetAttachment(targetAttachment),
                                 GL_TEXTURE_2D, texID, 0);
}

bool OpenGLRenderer3D::CheckFrameBufferStatus() {
  GLenum status = mapping.glCheckFramebufferStatus(GL_FRAMEBUFFER);
  if (status == GL_FRAMEBUFFER_COMPLETE) {
    Log(e_Notice, "OpenGLRenderer3D", "CheckFrameBufferStatus",
        "Framebuffer state #" + int_to_str(status));
    return true;
  } else {
    Log(e_FatalError, "OpenGLRenderer3D", "CheckFrameBufferStatus",
        "Framebuffer error state #" + int_to_str(status));
    return false;
  }
}

// render buffers

int OpenGLRenderer3D::CreateRenderBuffer() {
  GLuint id;
  mapping.glGenRenderbuffers(1, &id);
  return id;
}

void OpenGLRenderer3D::DeleteRenderBuffer(int rbID) {
  GLuint glrbID = rbID;
  mapping.glDeleteRenderbuffers(1, &glrbID);
}

void OpenGLRenderer3D::BindRenderBuffer(int rbID) {
  mapping.glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)rbID);
}

void OpenGLRenderer3D::SetRenderBufferStorage(e_InternalPixelFormat internalPixelFormat, int width,
                                              int height) {
  mapping.glRenderbufferStorage(GL_RENDERBUFFER, GetGLInternalPixelFormat(internalPixelFormat),
                                width, height);
}

// render targets

void OpenGLRenderer3D::SetRenderTargets(const std::vector<e_TargetAttachment>& targetAttachments) {
  std::vector<GLenum> targets(targetAttachments.size());
  for (int i = 0; i < (signed int)targetAttachments.size(); i++) {
    targets[i] = GetGLTargetAttachment(targetAttachments.at(i));
  }
  mapping.glDrawBuffers(static_cast<GLsizei>(targetAttachments.size()), targets.data());
}

// utility

void OpenGLRenderer3D::SetFOV(float angle) {
  FOV = angle;
}

void OpenGLRenderer3D::PushAttribute(int attr) {
  mapping.glPushAttrib((GLbitfield)attr);
}

void OpenGLRenderer3D::PopAttribute() {
  mapping.glPopAttrib();
}

void OpenGLRenderer3D::SetViewport(int x, int y, int width, int height) {
  mapping.glViewport(x, y, width, height);
}

void OpenGLRenderer3D::GetContextSize(int& width, int& height, int& bpp) {
  width = context_width;
  height = context_height;
  bpp = context_bpp;
}

void OpenGLRenderer3D::SetPolygonOffset(float scale, float bias) {
  mapping.glPolygonOffset(
      scale, bias);  // hint: doesn't work with glsl since i'm using my own calculations
}

// shaders

void LoadGLShader(GLuint shaderID, const std::string& filename, ufg::MaterialShader kind=ufg::MaterialShader::Generic) {
  std::vector<std::string> source;
  file_to_vector(filename, source);

  std::string source_flat;
  for (int i = 0; i < (signed int)source.size(); i++) {
    source_flat.append(source.at(i).c_str());
    source_flat.append("\n");
  }

#ifdef __ANDROID__
  source_flat=ufg::SpecializeMobileMaterial(source_flat,kind);
  std::string glsl;
  glsl.reserve(source_flat.size() + 256);
  glsl += "#version 300 es\n";
  glsl += "precision highp float;\n";
  glsl += "precision highp int;\n";
  glsl += "precision highp sampler2DShadow;\n";
  if (mobilePackedBuffers) glsl += "#define UFG_PACKED_BUFFERS 1\n";
  if (mobileManualGamma) glsl += "#define UFG_LINEAR_OUTPUT 1\n";
  glsl += "#define texture2D texture\n";

  size_t vpos = source_flat.find("#version");
  if (vpos != std::string::npos) {
    size_t eol = source_flat.find('\n', vpos);
    if (eol != std::string::npos) {
      source_flat.erase(vpos, eol - vpos + 1);
    }
  }

  if (filename.find(".frag") != std::string::npos) {
    std::string s0 = "out vec4 stdout0;";
    size_t p = source_flat.find(s0);
    if (p != std::string::npos) source_flat.replace(p, s0.length(), "layout(location = 0) out vec4 stdout0;");

    std::string s1 = "out vec4 stdout1;";
    p = source_flat.find(s1);
    if (p != std::string::npos) source_flat.replace(p, s1.length(), "layout(location = 1) out vec4 stdout1;");

    std::string s2 = "out vec4 stdout2;";
    p = source_flat.find(s2);
    if (p != std::string::npos) source_flat.replace(p, s2.length(), "layout(location = 2) out vec4 stdout2;");

    std::string sout = "out vec4 stdout;";
    p = source_flat.find(sout);
    if (p != std::string::npos) source_flat.replace(p, sout.length(), "layout(location = 0) out vec4 stdout;");
  }

  glsl += source_flat;
  const char* sourceChar = glsl.c_str();
#else
  const char* sourceChar = source_flat.c_str();
#endif

  mapping.glShaderSource(shaderID, 1, &sourceChar, nullptr);
  mapping.glCompileShader(shaderID);

  GLint compiled;
  mapping.glGetShaderiv(shaderID, GL_COMPILE_STATUS, &compiled);
  if (compiled == GL_FALSE) {
    // printf("shader compilation error (%s)\n", filename.c_str());
    Log(e_Warning, "", "LoadGLShader", "shader compilation error (" + filename + ")");
  }

  GLint blen = 0;
  GLsizei slen = 0;
  mapping.glGetShaderiv(shaderID, GL_INFO_LOG_LENGTH, &blen);
  if (blen > 1) {
    GLchar* compiler_log = (GLchar*)malloc(blen);
    mapping.glGetShaderInfoLog(shaderID, blen, &slen, compiler_log);
    // printf("shader compilation info: %s\n", compiler_log);
    Log(e_Warning, "", "LoadGLShader",
        "shader compilation info (" + filename + "):\n" + std::string(compiler_log));
    free(compiler_log);
  }
}

void GeneratePoissonKernel(float* kernel, unsigned int kernelSize) {
  bool usePrecalculatedSet = false;

  if (!usePrecalculatedSet || kernelSize != 32) {
    unsigned int candidateSize = 32;

    std::vector<Vector3> samples(kernelSize);
    std::vector<Vector3> candidates(candidateSize);

    for (unsigned int i = 0; i < kernelSize; i++) {
      // first, create a set of candidates. all these are on the 'hull' of a hemisphere.

      for (unsigned int candidate = 0; candidate < candidateSize; candidate++) {
        // candidates[candidate] = Vector3(random(-1.0f, 1.0f), random(-1.0f, 1.0f),
        // random(0.001f, 1.0f)); candidates[candidate] = candidates[candidate].GetNormalized(0) *
        // random(0.001f, 1.0f);

        // http://www.pouet.net/topic.php?which=9613&page=1 (evenly distributed points on
        // hemisphere) "To generate uniformly distributed random points on a sphere, you generate
        // them on a unit cylinder (but not the caps), and project onto the sphere. While it's not
        // intuitive to see, this actually gives uniform distribution." (also see page 2 for
        // corrections!)
        float s = random(0.0f, 2.0f * pi);
        float t = random(-1.0f, 1.0f);
        float m = sqrt(1.0f - t * t);
        candidates[candidate] = Vector3(sin(s) * m, cos(s) * m, fabs(t));  // fabs for hemi
      }

      // second, pick the candidate furthest away from the samples already there. this will
      // distribute them evenly all over the hull.

      int furthestCandidateID = 0;
      float furthestCandidateDistance = 0.0f;
      for (unsigned int candidate = 0; candidate < candidateSize; candidate++) {
        float distanceToClosestSample = 1.0f;
        for (unsigned int x = 0; x < i; x++) {
          float distance = candidates[candidate].GetDistance(samples[x]);
          if (distance < distanceToClosestSample)
            distanceToClosestSample = distance;
        }
        if (distanceToClosestSample > furthestCandidateDistance) {
          furthestCandidateDistance = distanceToClosestSample;
          furthestCandidateID = candidate;
        }
      }

      samples[i] = candidates[furthestCandidateID];
    }

    for (unsigned int i = 0; i < kernelSize; i++) {
      // third, randomize the length, so the samples fill the volume.

      float minDistance = 0.14f;
      samples[i] = samples[i].GetNormalized(0) * random(minDistance, 1.0f);

      // information around the normal vec is most useful
      samples[i] = samples[i] * 0.75f + Vector3(0, 0, 1) * 0.25f;

      kernel[i * 3 + 0] = samples[i].coords[0];
      kernel[i * 3 + 1] = samples[i].coords[1];
      kernel[i * 3 + 2] = samples[i].coords[2];

      // printf("samples[%i].Set(%f, %f, %f);\n", i, samples[i].coords[0], samples[i].coords[1],
      // samples[i].coords[2]);
    }

  } else {  // PRECALCULATED SET

    std::vector<Vector3> samples(kernelSize);

    // these samples seem relatively close to z = 0 (much 'ground effect' on flat surface)
    samples[0].Set(-0.164502f, 0.198563f, 0.847836f);
    samples[1].Set(-0.371169f, -0.311732f, 0.271810f);
    samples[2].Set(0.395387f, -0.169534f, 0.356410f);
    samples[3].Set(0.199861f, 0.154104f, 0.106548f);
    samples[4].Set(0.003958f, -0.331189f, 0.151894f);
    samples[5].Set(-0.128020f, 0.276624f, 0.133732f);
    samples[6].Set(-0.576721f, 0.032381f, 0.472200f);
    samples[7].Set(0.042701f, 0.189697f, 0.215682f);
    samples[8].Set(0.095873f, -0.029585f, 0.376675f);
    samples[9].Set(-0.018931f, -0.559727f, 0.723850f);
    samples[10].Set(0.354553f, -0.531634f, 0.250052f);
    samples[11].Set(0.211686f, 0.082632f, 0.250673f);
    samples[12].Set(-0.586181f, -0.060375f, 0.086480f);
    samples[13].Set(0.529458f, -0.009977f, 0.084485f);
    samples[14].Set(-0.452887f, -0.303541f, 0.721515f);
    samples[15].Set(-0.223906f, 0.180655f, 0.100284f);
    samples[16].Set(-0.278485f, -0.709826f, 0.082907f);
    samples[17].Set(0.195230f, 0.204728f, 0.573875f);
    samples[18].Set(-0.426917f, 0.460452f, 0.610940f);
    samples[19].Set(0.115942f, -0.134919f, 0.290054f);
    samples[20].Set(-0.089691f, -0.266767f, 0.910242f);
    samples[21].Set(0.259113f, 0.638836f, 0.159923f);
    samples[22].Set(0.621548f, -0.384182f, 0.089235f);
    samples[23].Set(0.261258f, 0.331540f, 0.306923f);
    samples[24].Set(0.170094f, -0.678424f, 0.471292f);
    samples[25].Set(-0.398759f, -0.300976f, 0.082431f);
    samples[26].Set(-0.291338f, 0.080905f, 0.159125f);
    samples[27].Set(-0.391219f, 0.082053f, 0.638896f);
    samples[28].Set(0.051567f, 0.476222f, 0.765788f);
    samples[29].Set(-0.181921f, 0.545340f, 0.430360f);
    samples[30].Set(0.542024f, 0.161835f, 0.173717f);
    samples[31].Set(-0.059420f, 0.778527f, 0.233026f);

    Vector3 average;
    for (unsigned int i = 0; i < kernelSize; i++) {
      average += samples[i];
    }
    average /= kernelSize;
    printf("SSAO kernel average position: ");
    average.Print();
    Vector3 newAverage;
    for (unsigned int i = 0; i < kernelSize; i++) {
      samples[i] -= average.Get2D();
      kernel[i * 3 + 0] = samples[i].coords[0];
      kernel[i * 3 + 1] = samples[i].coords[1];
      kernel[i * 3 + 2] = samples[i].coords[2];
      newAverage += samples[i];
    }
    newAverage /= kernelSize;
    printf("SSAO kernel average position (corrected): ");
    newAverage.Print();
  }
}

void OpenGLRenderer3D::LoadShader(const std::string& name, const std::string& filename) {
  GLint info;

  Shader shader;
  shader.name = filename;

  shader.vertexShaderID = mapping.glCreateShader(GL_VERTEX_SHADER);
  LoadGLShader(shader.vertexShaderID, filename + ".vert",ufg::MaterialShaderForName(name));
  mapping.glGetShaderiv(shader.vertexShaderID, GL_COMPILE_STATUS, &info);
  if (info != GL_TRUE || mapping.glIsShader(shader.vertexShaderID) != GL_TRUE) {
    Log(e_FatalError, "OpenGLRenderer3D", "LoadShader",
        "Could not compile vertex program: " + name);
  }

  shader.fragmentShaderID = mapping.glCreateShader(GL_FRAGMENT_SHADER);
#ifdef __ANDROID__
  LoadGLShader(shader.fragmentShaderID, name.rfind("mobile",0)==0 ? "media/shaders/mobile.frag" : filename + ".frag",ufg::MaterialShaderForName(name));
#else
  LoadGLShader(shader.fragmentShaderID, filename + ".frag");
#endif
  mapping.glGetShaderiv(shader.fragmentShaderID, GL_COMPILE_STATUS, &info);
  if (info != GL_TRUE || mapping.glIsShader(shader.fragmentShaderID) != GL_TRUE) {
    Log(e_FatalError, "OpenGLRenderer3D", "LoadShader",
        "Could not compile fragment program: " + name);
  }

  shader.programID = mapping.glCreateProgram();
  mapping.glAttachShader(shader.programID, shader.vertexShaderID);
  mapping.glAttachShader(shader.programID, shader.fragmentShaderID);

  shaders.insert(std::pair<std::string, Shader>(name, shader));

  if (name == "zphase") {
    mapping.glBindAttribLocation(shader.programID, 0, "position");
    mapping.glBindFragDataLocation(shader.programID, 0, "stdout");
  }
  if (name == "simple" || name.rfind("mobile",0)==0) {
    mapping.glBindAttribLocation(shader.programID, 0, "position");
    mapping.glBindAttribLocation(shader.programID, 1, "normal");
    mapping.glBindAttribLocation(shader.programID, 2, "texcoord");
    mapping.glBindAttribLocation(shader.programID, 3, "tangent");
    mapping.glBindAttribLocation(shader.programID, 4, "bitangent");
    mapping.glBindFragDataLocation(shader.programID, 0, "stdout0");
    mapping.glBindFragDataLocation(shader.programID, 1, "stdout1");
    mapping.glBindFragDataLocation(shader.programID, 2, "stdout2");
  }
  if (name == "ambient") {
    mapping.glBindAttribLocation(shader.programID, 0, "position");
    mapping.glBindFragDataLocation(shader.programID, 0, "stdout");
  }
  if (name == "lighting") {
    mapping.glBindFragDataLocation(shader.programID, 0, "stdout0");
    mapping.glBindFragDataLocation(shader.programID, 1, "stdout1");
  }
  if (name == "postprocess") {
    mapping.glBindAttribLocation(shader.programID, 0, "position");
    mapping.glBindFragDataLocation(shader.programID, 0, "stdout");
  }
  if (name == "overlay") {
    mapping.glBindAttribLocation(shader.programID, 0, "vertex");
    mapping.glBindFragDataLocation(shader.programID, 0, "stdout");
  }

  mapping.glLinkProgram(shader.programID);

  mapping.glUseProgram(shader.programID);

  if (name == "simple" || name.rfind("mobile",0)==0) {
    SetUniformInt(name, "map_albedo", 0);
    SetUniformInt(name, "map_normal", 1);
    SetUniformInt(name, "map_specular", 2);
    SetUniformInt(name, "map_illumination", 3);
    SetUniformInt(name, "map_pitchdetail", 4);
    SetUniformInt(name, "map_relief", 5);
    SetUniformInt(name, "map_selfshadow", 6);
    SetUniformInt(name, "map_mesh", 7);
    SetUniformInt(name, "map_turf", 8);
  }
  if (name == "ambient") {
    SetUniformInt("ambient", "map_albedo", 0);
    SetUniformInt("ambient", "map_normal", 1);
    SetUniformInt("ambient", "map_depth", 2);  // recently swapped with aux
    SetUniformInt("ambient", "map_aux", 3);
    SetUniformInt("ambient", "map_noise", 4);

    SetUniformFloat("ambient", "contextX", (float)0.0);
    SetUniformFloat("ambient", "contextY", (float)0.0);
    SetUniformFloat("ambient", "contextWidth", (float)context_width);
    SetUniformFloat("ambient", "contextHeight", (float)context_height);
    SetUniformFloat("ambient", "ssaoStrength", 1.0f);
    SetUniformFloat("ambient", "ssaoRadius", 0.18f);

    unsigned int kernelSize = 32;
    // SetUniformInt("ambient", "SSAO_kernelSize", kernelSize);
    std::vector<float> ssaoKernel(kernelSize * 3);
    GeneratePoissonKernel(ssaoKernel.data(), kernelSize);
    SetUniformFloat3Array("ambient", "SSAO_kernel", kernelSize, ssaoKernel.data());
  }
  if (name == "lighting") {
    // on (at least older) nvidia cards, we can't 'skip' id's, or so it seems. so make them
    // consecutive edit ^ not sure after all if that is the case
    SetUniformInt("lighting", "map_albedo", 0);
    SetUniformInt("lighting", "map_normal", 1);
    SetUniformInt("lighting", "map_depth", 2);  // was: 3
    // SetUniformInt("lighting", "map_aux", 3); // was: 2
    SetUniformInt("lighting", "map_shadow", 7);

    SetUniformFloat("lighting", "contextX", (float)0.0);
    SetUniformFloat("lighting", "contextY", (float)0.0);
    SetUniformFloat("lighting", "contextWidth", (float)context_width);
    SetUniformFloat("lighting", "contextHeight", (float)context_height);
  }
  if (name == "postprocess") {
    SetUniformInt("postprocess", "map_accumulation", 0);
    SetUniformInt("postprocess", "map_modifier", 1);
    SetUniformInt("postprocess", "map_depth", 2);

    SetUniformFloat("postprocess", "contextX", (float)0.0);
    SetUniformFloat("postprocess", "contextY", (float)0.0);
    SetUniformFloat("postprocess", "contextWidth", (float)context_width);
    SetUniformFloat("postprocess", "contextHeight", (float)context_height);
  }

  SetTextureUnit(0);

  UseShader("");
}

void OpenGLRenderer3D::SetFramebufferGammaCorrection(bool onOff) {
#ifdef __ANDROID__
  return; // GL_FRAMEBUFFER_SRGB is not a switch in GLES 3.0.
#endif
  if (onOff) {
    mapping.glEnable(GL_FRAMEBUFFER_SRGB);
  } else {
    mapping.glDisable(GL_FRAMEBUFFER_SRGB);
  }
}

void OpenGLRenderer3D::UseShader(const std::string& name) {
  std::map<std::string, Shader>::iterator shaderIter = shaders.find(name);
  if (shaderIter != shaders.end()) {
    currentShader = shaderIter;

    mapping.glUseProgram((*shaderIter).second.programID);
  } else {
    mapping.glUseProgram(0);
  }
}

// 2027.53: one lookup for all SetUniform*. A uniform that is absent is normal here - the specialised
// material programs (mobile_material_shader.hpp) turn many of them into constants - so it is
// remembered as -1 and skipped; it was reported as an error for every program at every start.
OpenGLRenderer3D::KnownUniform& OpenGLRenderer3D::Uniform(const std::string& shaderName,
                                                          const std::string& varName) {
  std::uint64_t key = 1469598103934665603ull;
  for (const char c : shaderName)
    key = (key ^ static_cast<unsigned char>(c)) * 1099511628211ull;
  key = (key ^ 256u) * 1099511628211ull;
  for (const char c : varName)
    key = (key ^ static_cast<unsigned char>(c)) * 1099511628211ull;
  auto& known = knownUniforms[key];
  if (!known.located) {
    known.located = true;
    const auto shader = shaders.find(shaderName);
    assert(shader != shaders.end());
    known.location = mapping.glGetUniformLocation(shader->second.programID, varName.c_str());
    if (known.location == -1 && std::getenv("UFG_GL_VERBOSE"))
      Log(e_Notice, "OpenGLRenderer3D", "Uniform",
          "Program '" + shaderName + "' has no uniform " + varName);
  }
  return known;
}

GLint OpenGLRenderer3D::UniformLocation(const std::string& shaderName, const std::string& varName) {
  return Uniform(shaderName, varName).location;
}

void OpenGLRenderer3D::SetUniformInt(const std::string& shaderName, const std::string& varName,
                                     int value) {
  auto& known = Uniform(shaderName, varName);
  if (known.location == -1)
    return;
#ifdef __ANDROID__
  if (known.sent && known.number == value)
    return;
  known.sent = true;
  known.number = value;
#endif
  mapping.glUniform1i(known.location, value);
}

void OpenGLRenderer3D::SetUniformInt3(const std::string& shaderName, const std::string& varName,
                                      int value1, int value2, int value3) {
  const GLint location = UniformLocation(shaderName, varName);
  if (location == -1)
    return;
  mapping.glUniform3i(location, value1, value2, value3);
}

void OpenGLRenderer3D::SetUniformFloat(const std::string& shaderName, const std::string& varName,
                                       float value) {
  auto& known = Uniform(shaderName, varName);
  if (known.location == -1)
    return;
#ifdef __ANDROID__
  if (known.sent && known.value[0] == value)
    return;
  known.sent = true;
  known.value[0] = value;
#endif
  mapping.glUniform1f(known.location, value);
}

void OpenGLRenderer3D::SetUniformFloat2(const std::string& shaderName, const std::string& varName,
                                        float value1, float value2) {
  auto& known = Uniform(shaderName, varName);
  if (known.location == -1)
    return;
#ifdef __ANDROID__
  const std::array<float, 3> value = {value1, value2, 0.f};
  if (known.sent && known.value == value)
    return;
  known.sent = true;
  known.value = value;
#endif
  mapping.glUniform2f(known.location, value1, value2);
}

void OpenGLRenderer3D::SetUniformFloat3(const std::string& shaderName, const std::string& varName,
                                        float value1, float value2, float value3) {
  auto& known = Uniform(shaderName, varName);
  if (known.location == -1)
    return;
#ifdef __ANDROID__
  const std::array<float, 3> value = {value1, value2, value3};
  if (known.sent && known.value == value)
    return;
  known.sent = true;
  known.value = value;
#endif
  mapping.glUniform3f(known.location, value1, value2, value3);
}

void OpenGLRenderer3D::SetUniformFloat3Array(const std::string& shaderName,
                                             const std::string& varName, int count, float* values) {
  const GLint location = UniformLocation(shaderName, varName);
  if (location == -1)
    return;
  mapping.glUniform3fv(location, count, values);
}

void OpenGLRenderer3D::SetUniformMatrix4(const std::string& shaderName, const std::string& varName,
                                         const Matrix4& mat) {
#ifdef __ANDROID__
  if(shaderName=="mobile"){
    if(varName=="projectionMatrix")mobileMaterialProjection=mat;
    if(varName=="viewMatrix")mobileMaterialView=mat;
  }
#endif
  const GLint location = UniformLocation(shaderName, varName);
  if (location == -1)
    return;
  // mapping.glUniformMatrix4fv(location, 1, false, (float*)mat.GetTransposed().elements);
#ifdef __ANDROID__
  // ES forbids transpose=true. Convert the engine's row-major matrix on CPU.
  const Matrix4 columnMajor = mat.GetTransposed();
  mapping.glUniformMatrix4fv(location, 1, GL_FALSE, (const float*)columnMajor.elements);
#else
  mapping.glUniformMatrix4fv(location, 1, GL_TRUE, (const float*)mat.elements);
#endif
}

void OpenGLRenderer3D::HDRCaptureOverallBrightness() {
  float brightness = 0.0;
  int count = 0;
  for (int i = 0; i < 2; i++) {
    //    for (int x = context_width * 0.2; x <= context_width * 0.8; x += context_width * 0.01) {
    //      for (int y = context_height * 0.2; y <= context_height * 0.8; y += context_height *
    //      0.01) {
    int x = random(context_width * 0.2f, context_width * 0.8f);
    int y = random(context_height * 0.2f, context_height * 0.8f);
    GLubyte pixel[3];
    mapping.glReadPixels(x, y, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, (void*)pixel);
    brightness += (pixel[0] + pixel[1] + pixel[2]) / 3.0f;
    count++;
  }
  brightness /= (float)count;
  // brightness /= 256.0;

  overallBrightness = overallBrightness * 0.99f + brightness * 0.01f;

  // printf("overall brightness: %f (%f)\n", overallBrightness, brightness);
}

float OpenGLRenderer3D::HDRGetOverallBrightness() {
  return overallBrightness;
}

// thread main loop

void OpenGLRenderer3D::operator()() {
  Log(e_Notice, "OpenGLRenderer3D", "operator()()", "Starting OpenGLRenderer3D thread");

  SDL_Init(SDL_INIT_VIDEO);

  int flags = IMG_INIT_JPG | IMG_INIT_PNG;
  int inited = IMG_Init(flags);

  if ((inited & flags) != flags) {
    printf("IMG_Init: Failed to init required jpg and png support!\n");
    printf("IMG_Init: %s\n", IMG_GetError());
  }

  // Explicitly show and bring the window to front now that the render thread is running
  if (window) {
    SDL_ShowWindow(window);
    SDL_RaiseWindow(window);
  }

  SDL_Event event;

  bool quit = false;
  while (!quit) {
    // process messages

    while (SDL_PollEvent(&event)) {
      // context losing/gaining focus
      if (event.type == SDL_WINDOWEVENT) {
        if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
          contextIsActive = false;
        } else if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
          contextIsActive = true;
        }
      }

      switch (event.type) {
        case SDL_QUIT:
          EnvironmentManager::GetInstance().SignalQuit();
          break;
        case SDL_KEYDOWN:
          switch (event.key.keysym.sym) {
            case SDLK_F12:
              EnvironmentManager::GetInstance().SignalQuit();
              break;
            default:
              break;
          }
          break;
        default:
          break;
      }

      if (contextIsActive || event.type == SDL_WINDOWEVENT || event.type == SDL_KEYUP ||
          event.type == SDL_APP_WILLENTERBACKGROUND || event.type == SDL_APP_DIDENTERBACKGROUND) {
        UserEventManager::GetInstance().InputSDLEvent(event);
      }
    }

    // todo: manual joy handling? see joy init in usereventmanager
    // SDL_JoystickUpdate();

    bool isMessage;
    boost::intrusive_ptr<Command> message = messageQueue.WaitForMessage(isMessage, 1);
    if (isMessage) {
      if (!message->Handle(this))
        quit = true;
      message.reset();
    }
  }

  Exit();

  IMG_Quit();
  SDL_QuitSubSystem(SDL_INIT_VIDEO);

  Log(e_Notice, "OpenGLRenderer3D", "operator()()", "Shutting down OpenGLRenderer3D thread");

  if (messageQueue.GetPending() > 0)
    Log(e_Error, "OpenGLRenderer3D", "operator()()",
        int_to_str(messageQueue.GetPending()) + " messages left on quit!");
}

}  // namespace blunted
