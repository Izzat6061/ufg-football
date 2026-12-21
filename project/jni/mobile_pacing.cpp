// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_pacing.hpp"
#include <SDL.h>
#include <SDL_system.h>
#include <SDL_syswm.h>
#include <EGL/egl.h>
#ifndef UFG_NO_SWAPPY
#include <swappy/swappyGL.h>
#include <swappy/swappyGL_extra.h>
#endif
#include <algorithm>
extern "C" void SDL_UFG_LockActivity(void);
extern "C" void SDL_UFG_UnlockActivity(void);
namespace ufg {
namespace {
bool attempted = false, initialized = false;
ANativeWindow* nativeWindow = nullptr;
int configuredFps = 0;
Uint64 fallbackDeadline = 0;
struct ActivitySwapLock {
  ActivitySwapLock() { SDL_UFG_LockActivity(); }
  ~ActivitySwapLock() { SDL_UFG_UnlockActivity(); }
};
}
void PresentMobileFrame(SDL_Window* window, int fps) {
  fps = fps == 30 ? 30 : 60;
#ifndef UFG_NO_SWAPPY
  if (!attempted) {
    attempted = true;
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    auto activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (env && activity)
      initialized = SwappyGL_init(env, activity);
    if (env && activity)
      env->DeleteLocalRef(activity);
    if (initialized) {
      SwappyGL_setAutoSwapInterval(false);
      SwappyGL_setAutoPipelineMode(false);
      SwappyGL_enableStats(false);
    }
    SDL_Log("UFG pacing: Swappy 2.1.3 init=%d enabled=%d", initialized,
            initialized && SwappyGL_isEnabled());
  }
  if (initialized) {
    // SDL's normal Android swap holds this recursive activity mutex. Keep its
    // surface destroy/pause exclusion when using the Swappy EGL replacement.
    ActivitySwapLock lifecycle;
    SDL_SysWMinfo info{};
    SDL_VERSION(&info.version);
    if (SDL_GetWindowWMInfo(window, &info) && info.info.android.window != nativeWindow) {
      nativeWindow = info.info.android.window;
      SwappyGL_setWindow(nativeWindow);
    }
    if (configuredFps != fps) {
      configuredFps = fps;
      fallbackDeadline = 0;
      SwappyGL_setSwapIntervalNS(1000000000ULL / fps);
    }
    if (SwappyGL_isEnabled()) {
      // Exactly one owner of pacing; no extra SDL sleep/flush/swap on this path.
      if (!SwappyGL_swap(eglGetCurrentDisplay(), eglGetCurrentSurface(EGL_DRAW)))
        SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "UFG Swappy swap failed: EGL 0x%x", eglGetError());
      return;
    }
  }
#endif
  // Extension-disabled devices: swap first, then cap only time not already spent
  // in vsync. Never stack the old pre-swap sleep on the driver's vsync wait.
  SDL_GL_SwapWindow(window);
  const Uint64 frequency = SDL_GetPerformanceFrequency(), period = frequency / fps,
               now = SDL_GetPerformanceCounter();
  if (configuredFps != fps || !fallbackDeadline || now > fallbackDeadline + period) {
    configuredFps = fps;
    fallbackDeadline = now;
  }
  if (now < fallbackDeadline) {
    const auto ms = (fallbackDeadline - now) * 1000 / frequency;
    if (ms > 1)
      SDL_Delay(static_cast<Uint32>(ms - 1));
  }
  fallbackDeadline += period;
}
void DestroyMobilePacing() {
#ifndef UFG_NO_SWAPPY
  if (initialized)
    SwappyGL_destroy();
#endif

  attempted = initialized = false;
  nativeWindow = nullptr;
  configuredFps = 0;
  fallbackDeadline = 0;
}
}
