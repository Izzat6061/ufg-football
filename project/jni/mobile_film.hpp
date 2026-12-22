// UFG_MODIFIED_NOTICE: UFG Football 2027 recorder of the trailer, 2026-12-22; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
struct SDL_Window;
namespace ufg {
// Before a drawn frame is shown: while a film is recorded, the frame goes into the video first.
void RecordFilmFrame(SDL_Window* window);
}  // namespace ufg
