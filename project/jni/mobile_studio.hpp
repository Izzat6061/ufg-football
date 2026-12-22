// UFG_MODIFIED_NOTICE: UFG Football 2027 film studio (PC preview), 2026-12-22.
#pragma once
// 2027.58. The trailer is a finished film in the app; this is the studio it is shot in. On the PC
// (tools/mobile_preview, never in the app) the frames of the film are drawn by the same renderer
// as the game, but lit like a film: four banks of floodlights with soft shadows, occlusion, blades
// of grass, depth of field, the blur of motion, bloom and a grade (tools/mobile_preview/studio).
#if defined(__ANDROID__) && !defined(__aarch64__) && !defined(__arm__)
#define UFG_STUDIO_BUILD 1
#include <GLES3/gl3.h>
#include "base/math/matrix4.hpp"
namespace ufg::studio {
// The environment variable UFG_FILM_STUDIO names the directory of the shaders.
bool On();
// How many pictures inside one opening of the shutter make a frame (UFG_FILM_SUBFRAMES).
int Subframes();
// The time of picture n of the film (n counts the pictures inside the shutter), in ms.
double TimeOf(int n);
struct Lens {
  float eye[3], focus[3], ball[3];
  int shot = -1;
  float ms = 0, blur = 1;  // blur: how wide the lens is open
  float sharp = 0;         // the distance of the focus (m), 0: of the point looked at
};
void SetLens(const Lens& lens);
// The picture of this frame: Begin gives the projection to draw with, Open the empty picture,
// Light after the opaque surfaces, End after the sky and the air. `casters` draws the players.
bool Begin(blunted::Matrix4& projection, const blunted::Matrix4& view, float zNear, float zFar);
void Open();
void Light(void (*casters)(void*), void* renderer);
void End();
struct Caster {
  GLint model, columns;
  float x, y, reach;  // only what stands here
};
const Caster* DrawingCasters();  // not null: the players into the shadow map that is bound
// All pictures of the frame are there: into the back buffer. False: the frame is not finished.
bool Develop();
}
#else
#define UFG_STUDIO_BUILD 0
#endif
