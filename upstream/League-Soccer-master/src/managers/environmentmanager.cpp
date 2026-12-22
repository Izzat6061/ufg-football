#include "environmentmanager.hpp"

#include <chrono>
#include <cstdlib>
#include <thread>

#include <SDL2/SDL.h>

namespace blunted {

template <>
EnvironmentManager* Singleton<EnvironmentManager>::singleton = nullptr;

EnvironmentManager::EnvironmentManager() {
  quit.SetData(false);
  startTime = std::chrono::steady_clock::now();
};

EnvironmentManager::~EnvironmentManager() {};

unsigned long EnvironmentManager::GetTime_ms() {
  auto now = std::chrono::steady_clock::now();
  return std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count();
}

unsigned long EnvironmentManager::GetGameTime_ms() {
  std::lock_guard<std::mutex> lock(gameClockMutex);
  const unsigned long wall = GetTime_ms();
  if (wall > gameWall_ms) {
    float scale = gameScale;
#if defined(__ANDROID__) && !defined(__aarch64__)
    // PC preview only: UFG_HOST_SPEED=6 plays balance matches that many times faster.
    static const char* speed = std::getenv("UFG_HOST_SPEED");
    static const float hostSpeed = speed ? float(std::atof(speed)) : 1.0f;
    if (hostSpeed > 0.0f)  // below 1: slow motion, to film a contact
      scale *= hostSpeed;
#endif
    gameTime_ms += double(wall - gameWall_ms) * scale;
    gameWall_ms = wall;
  }
  // Exactly the wall clock while no slow motion has ever run.
  return gameScale == 1.0f && gameTime_ms == double(gameWall_ms) ? wall
                                                                  : (unsigned long)gameTime_ms;
}

void EnvironmentManager::SetGameTimeScale(float scale) {
  GetGameTime_ms();  // settle the elapsed time at the old rate
  std::lock_guard<std::mutex> lock(gameClockMutex);
  gameScale = scale < 0.02f ? 0.02f : (scale > 1.0f ? 1.0f : scale);
}

float EnvironmentManager::GetGameTimeScale() {
  std::lock_guard<std::mutex> lock(gameClockMutex);
  return gameScale;
}

void EnvironmentManager::Pause_ms(int duration) {
  std::this_thread::sleep_for(std::chrono::milliseconds(duration));
}

void EnvironmentManager::SignalQuit() {
  quit.SetData(true);
}

bool EnvironmentManager::GetQuit() {
  return quit.GetData();
}

}  // namespace blunted
