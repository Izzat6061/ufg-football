#pragma once
#ifdef __ANDROID__
#include <SDL.h>
#include <GLES3/gl3.h>
#include "mobile_metrics.hpp"
namespace ufg {
namespace metrics {
// Asynchronous timer ring: never glFinish, never waits for an unavailable query.
class GpuTimer {
  using Gen = void(GL_APIENTRY*)(GLsizei, GLuint*);
  using Begin = void(GL_APIENTRY*)(GLenum, GLuint);
  using End = void(GL_APIENTRY*)(GLenum);
  using Ready = void(GL_APIENTRY*)(GLuint, GLenum, GLuint*);
  using Result = void(GL_APIENTRY*)(GLuint, GLenum, GLuint64*);
  Gen gen = nullptr;
  Begin begin = nullptr;
  End end = nullptr;
  Ready ready = nullptr;
  Result result = nullptr;
  GLuint ids[6]{};
  bool pending[6]{};
  unsigned slot = 0;
  bool running = false, initialized = false;
  SDL_GLContext currentContext = nullptr;

public:
  void BeginFrame() {
    if (!Enabled())
      return;
    const SDL_GLContext context = SDL_GL_GetCurrentContext();
    if (context != currentContext) {
      currentContext = context;
      initialized = false;
      gen = nullptr;
      running = false;
      slot = 0;
      for (unsigned i = 0; i < 6; ++i) {
        ids[i] = 0;
        pending[i] = false;
      }
    }
    if (!initialized) {
      initialized = true;
      if (!SDL_GL_ExtensionSupported("GL_EXT_disjoint_timer_query"))
        return;
      gen = reinterpret_cast<Gen>(SDL_GL_GetProcAddress("glGenQueriesEXT"));
      begin = reinterpret_cast<Begin>(SDL_GL_GetProcAddress("glBeginQueryEXT"));
      end = reinterpret_cast<End>(SDL_GL_GetProcAddress("glEndQueryEXT"));
      ready = reinterpret_cast<Ready>(SDL_GL_GetProcAddress("glGetQueryObjectuivEXT"));
      result = reinterpret_cast<Result>(SDL_GL_GetProcAddress("glGetQueryObjectui64vEXT"));
      if (!gen || !begin || !end || !ready || !result) {
        gen = nullptr;
        return;
      }
      gen(6, ids);
    }
    if (!gen)
      return;
    GLint disjoint = 0;
    glGetIntegerv(0x8FBB, &disjoint);
    for (unsigned i = 0; i < 6; ++i)
      if (pending[i]) {
        GLuint available = 0;
        ready(ids[i], GL_QUERY_RESULT_AVAILABLE, &available);
        if (available) {
          GLuint64 ns = 0;
          result(ids[i], GL_QUERY_RESULT, &ns);
          if (!disjoint && ns > 0)
            Add(Gpu, ns);
          pending[i] = false;
        }
      }
    if (pending[slot])
      return;
    begin(0x88BF, ids[slot]);
    running = true;
  }
  void EndFrame() {
    if (!running)
      return;
    end(0x88BF);
    pending[slot] = true;
    slot = (slot + 1) % 6;
    running = false;
  }
};
struct GpuScope {
  GpuTimer& timer;
  explicit GpuScope(GpuTimer& timer) : timer(timer) { timer.BeginFrame(); }
  ~GpuScope() { timer.EndFrame(); }
};
}
}
#endif
