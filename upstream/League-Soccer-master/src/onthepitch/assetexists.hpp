// UFG_MODIFIED_NOTICE: Asset lookup that works inside the Android APK, 2026-12-02.
#pragma once
#include <SDL.h>
#include <filesystem>
#include <string>
namespace ufg {
// std::filesystem cannot see files packed in the APK, so on Android every club kit
// "did not exist" and teams fell back to plain white (home) / black (away) shirts.
// SDL_RWFromFile reads the asset manager on Android and plain files elsewhere.
inline bool AssetExists(const std::string& path) {
  std::error_code error;
  if (std::filesystem::exists(path, error))
    return true;
  if (SDL_RWops* file = SDL_RWFromFile(path.c_str(), "rb")) {
    SDL_RWclose(file);
    return true;
  }
  return false;
}
}  // namespace ufg
