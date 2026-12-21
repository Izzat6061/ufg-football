// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef LEAGUE_SOCCER_PITCHSAMPLING_HPP
#define LEAGUE_SOCCER_PITCHSAMPLING_HPP

#include <algorithm>
#include <cmath>
#include <vector>

namespace pitchsampling {
// Periodic separable binomial filter before resampling a dense source into a
// pitch chunk. Suppresses undersampling/chroma noise, not the normal-map detail.
// Unit-sum weights retain the image mean, including across texture seams.
template<typename T>
void FilterGrassSource(T* image,int w,int h){
  if(w<=0||h<=0)return;
  std::vector<T> temporary(w*h);
  constexpr float weights[7]={1.f/64,6.f/64,15.f/64,20.f/64,15.f/64,6.f/64,1.f/64};
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){
    T value(0);for(int k=-3;k<=3;k++)value+=image[y*w+(x+k%w+w)%w]*weights[k+3];temporary[y*w+x]=value;
  }
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){
    T value(0);for(int k=-3;k<=3;k++)value+=temporary[((y+k%h+h)%h)*w+x]*weights[k+3];image[y*w+x]=value;
  }
}

// Tile the grass detail; clamp unique pitch markings and noise at their edges.
// Callers supply a non-empty texture and finite coordinates in texel units.
template <typename T>
T BilinearSample(const T* tex, float x, float y, int w, int h, bool repeat = false) {
  if (repeat) {
    x = std::fmod(x, static_cast<float>(w));
    y = std::fmod(y, static_cast<float>(h));
    if (x < 0) {
      x += w;
    }
    if (y < 0) {
      y += h;
    }
  } else {
    x = std::clamp(x, 0.0f, static_cast<float>(w - 1));
    y = std::clamp(y, 0.0f, static_cast<float>(h - 1));
  }
  const int x1 = std::min(static_cast<int>(std::floor(x)), w - 1);
  const int y1 = std::min(static_cast<int>(std::floor(y)), h - 1);
  const int x2 = repeat ? (x1 + 1) % w : std::min(x1 + 1, w - 1);
  const int y2 = repeat ? (y1 + 1) % h : std::min(y1 + 1, h - 1);
  const float fx = x - x1;
  const float fy = y - y1;
  return (tex[y1 * w + x1] * (1.0f - fx) + tex[y1 * w + x2] * fx) * (1.0f - fy) +
         (tex[y2 * w + x1] * (1.0f - fx) + tex[y2 * w + x2] * fx) * fy;
}

// 2027.12 (stage 0): the pitch texture size no longer follows the "debug" config flag (the
// shipped config has debug on, so phones got the 1024x512 debug pitch). Full 2048x1024 colour
// on every quality except the 720p "weak phone" mode, which keeps 1024x512 to save memory and
// load time. Specular stays 1024x512, normal 2048x1024 as before.
struct PitchTextureSize {
  int diffuseX, diffuseY, specularX, specularY, normalX, normalY;
};
inline PitchTextureSize PitchTextureSizeFor(int graphicsQuality) {
  if (graphicsQuality <= 0)
    return {1024, 512, 1024, 512, 2048, 1024};
  return {2048, 1024, 1024, 512, 2048, 1024};
}
}  // namespace pitchsampling
#endif
