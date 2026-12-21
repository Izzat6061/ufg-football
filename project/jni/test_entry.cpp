#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2_gfxPrimitives.h>
#include <sqlite3.h>
#include <boost/signals2.hpp>
#include <boost/smart_ptr/intrusive_ptr.hpp>
#include <GLES3/gl3.h>
#include <android/log.h>

extern "C" int SDL_main(int argc, char* argv[]) {
  __android_log_print(ANDROID_LOG_INFO, "GameplayFootball", "Test SDL_main started!");
  boost::signals2::signal<void()> sig;
  sig.connect(
      []() { __android_log_print(ANDROID_LOG_INFO, "GameplayFootball", "Boost signals2 works!"); });
  sig();
  return 0;
}
