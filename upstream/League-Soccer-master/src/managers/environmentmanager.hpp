#ifndef _HPP_MANAGERS_ENVIRONMENT
#define _HPP_MANAGERS_ENVIRONMENT

#include "defines.hpp"
#include <chrono>
#include <mutex>
#include "types/lockable.hpp"
#include "types/singleton.hpp"

namespace blunted {

class EnvironmentManager : public Singleton<EnvironmentManager> {
public:
  EnvironmentManager();
  virtual ~EnvironmentManager();

  void SignalQuit();
  bool GetQuit();

  unsigned long GetTime_ms();
  // UFG 2027.7 trailer slow motion: the clock of the "game" task sequence and of the
  // match's render interpolation. Equal to GetTime_ms() while the scale stays 1.
  unsigned long GetGameTime_ms();
  void SetGameTimeScale(float scale);  // 1 = real time, 0.25 = four times slower
  float GetGameTimeScale();
  void Pause_ms(int duration);

protected:
  Lockable<bool> quit;
  unsigned long startTime_ms;
  std::chrono::steady_clock::time_point startTime;
  std::mutex gameClockMutex;
  double gameTime_ms = 0;
  unsigned long gameWall_ms = 0;
  float gameScale = 1.0f;
};

}  // namespace blunted

#endif
