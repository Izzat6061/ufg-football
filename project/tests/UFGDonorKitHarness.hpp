// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "onthepitch/donorkit.hpp"
namespace boost {
template <class T>
using intrusive_ptr = std::shared_ptr<T>;
}
using Uint8 = unsigned char;
using Uint32 = unsigned;
struct Vector3 {
  float coords[3];
  Vector3(float r = 0, float g = 0, float b = 0) : coords{r, g, b} {}
  Vector3& operator+=(const Vector3& b) {
    for (int i = 0; i < 3; i++)
      coords[i] += b.coords[i];
    return *this;
  }
  Vector3 operator/(float s) const { return {coords[0] / s, coords[1] / s, coords[2] / s}; }
};
struct SDL_Surface {
  int w = 2, h = 2;
  void* format = nullptr;
  std::vector<Uint32> pixels = std::vector<Uint32>(4, 0xff563412);
};
Uint32 sdl_getpixel(SDL_Surface* s, int x, int y) {
  return s->pixels[y * s->w + x];
}
void sdl_putpixel(SDL_Surface* s, int x, int y, Uint32 v) {
  s->pixels[y * s->w + x] = v;
}
void SDL_GetRGBA(Uint32 v, void*, Uint8* r, Uint8* g, Uint8* b, Uint8* a) {
  *r = v & 255;
  *g = (v >> 8) & 255;
  *b = (v >> 16) & 255;
  *a = v >> 24;
}
Uint32 SDL_MapRGBA(void*, Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
  return r | (g << 8) | (b << 16) | (a << 24);
}
SDL_Surface* CreateSDLSurface(int, int) {
  return new SDL_Surface;
}
struct Surface {
  SDL_Surface surface;
  SDL_Surface* GetData() { return &surface; }
  void SetData(SDL_Surface*) { std::abort(); }
};
template <class T>
struct Resource {
  std::string name;
  T object;
  Resource(std::string n) : name(n) {}
  T* GetResource() { return &object; }
  std::string GetIdentString() const { return name; }
};
using Texture = boost::intrusive_ptr<Resource<Surface>>;
struct Material {
  Texture diffuseTexture;
  float specular_amount = 0, shininess = 0;
};
struct MaterializedTriangleMesh {
  Material material;
};
enum { e_ResourceType_Surface };
struct Manager {
  Texture Fetch(const std::string&, bool, bool) { std::abort(); }
  Texture Fetch(const std::string&, bool, bool&, bool) { std::abort(); }
};
struct ResourceManagerPool {
  static ResourceManagerPool& GetInstance() {
    static ResourceManagerPool p;
    return p;
  }
  template <class T>
  Manager* GetManager(int) {
    static Manager m;
    return &m;
  }
};
bool Verbose() {
  return false;
}
static void check(bool ok, const char* why) {
  if (!ok) {
    std::fprintf(stderr, "FAIL kit binding: %s\n", why);
    std::exit(1);
  }
}
