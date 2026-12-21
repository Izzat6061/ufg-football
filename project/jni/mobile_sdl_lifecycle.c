// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Compiled into the pinned SDL2 target, without modifying any vendor source.
// Retain the same lifecycle exclusion as Android_GLES_SwapWindow when Swappy
// replaces only its EGL swap. Internal SDL calls remain inside the SDL DSO.
#include <SDL.h>
extern void Android_ActivityMutex_Lock(void);
extern void Android_ActivityMutex_Unlock(void);
DECLSPEC void SDL_UFG_LockActivity(void) {
  Android_ActivityMutex_Lock();
}
DECLSPEC void SDL_UFG_UnlockActivity(void) {
  Android_ActivityMutex_Unlock();
}
