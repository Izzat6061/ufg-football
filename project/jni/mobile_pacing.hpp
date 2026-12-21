// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
struct SDL_Window;
namespace ufg {
void PresentMobileFrame(SDL_Window* window, int fps);
void DestroyMobilePacing();
}
