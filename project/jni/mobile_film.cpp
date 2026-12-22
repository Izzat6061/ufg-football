// UFG_MODIFIED_NOTICE: UFG Football 2027 recorder of the trailer, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
// 2027.57: hands every frame of a recorded film to the Java side (UFGFilmRecorder), which puts it
// into the video. The director (Match::PutTrailer) draws the next frame only after that.
#include "mobile_film.hpp"
#include <SDL.h>
#include <SDL_system.h>
#include <jni.h>
#include "mobile_runtime.hpp"
extern "C" void SDL_UFG_LockActivity(void);
extern "C" void SDL_UFG_UnlockActivity(void);
namespace {
// Looked up on a Java thread: a native thread would not find the classes of the app.
jclass activityClass = nullptr;
jmethodID filmFrame = nullptr;
}  // namespace
namespace ufg {
void RecordFilmFrame(SDL_Window* window) {
  if (!filmRecording.load())
    return;
  const int frame = ::ufg::filmFrame.load();
  if (frame < 0 || frame != filmWritten.load())
    return;  // still the loading picture, or this one is in the video already
  bool written = false;
  auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
  if (env && activityClass && ::filmFrame) {
    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(window, &w, &h);
    // The surface must not go away while its picture is copied (as in PresentMobileFrame).
    SDL_UFG_LockActivity();
    written = env->CallStaticBooleanMethod(activityClass, ::filmFrame, jint(frame), jint(w), jint(h));
    if (env->ExceptionCheck()) {
      env->ExceptionDescribe();
      env->ExceptionClear();
      written = false;
    }
    SDL_UFG_UnlockActivity();
  }
  if (written)
    filmWritten.store(frame + 1);
  else
    filmRecording.store(false);  // the film goes on by itself, without a video
}
}  // namespace ufg

extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeFilmRecorder(JNIEnv* env,
                                                                                     jclass type) {
  if (!activityClass)
    activityClass = static_cast<jclass>(env->NewGlobalRef(type));
  filmFrame = env->GetStaticMethodID(type, "filmFrame", "(III)Z");
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    filmFrame = nullptr;
  }
}
