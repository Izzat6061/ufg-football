#pragma once
#include <SDL2/SDL.h>
namespace blunted {
// Preserve colors and padding while making SDL bytes match the GLES texture format.
class TextureUploadSurface {
public:
  SDL_Surface* image;
  SDL_Surface* converted=nullptr;
  TextureUploadSurface(SDL_Surface* source,bool rgb):image(source) {
    if(!source)return;
    const Uint32 pixelFormat=rgb?SDL_PIXELFORMAT_RGB24:SDL_PIXELFORMAT_RGBA32;
    if(source->format->format!=pixelFormat) {
      converted=SDL_ConvertSurfaceFormat(source,pixelFormat,0);image=converted;
    }
    if(image)SDL_LockSurface(image);
  }
  ~TextureUploadSurface(){if(image)SDL_UnlockSurface(image);if(converted)SDL_FreeSurface(converted);}
  TextureUploadSurface(const TextureUploadSurface&)=delete;
  TextureUploadSurface& operator=(const TextureUploadSurface&)=delete;
};
}
