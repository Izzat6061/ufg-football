// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_TOUCHGAMEPAD
#define _HPP_TOUCHGAMEPAD
#include <SDL2/SDL.h>
#include <array>
#include <atomic>
#include "ihidevice.hpp"
namespace blunted {
class TouchGamepad : public IHIDevice {
public:
  static constexpr int SnapshotEvent = 0x554647;
  explicit TouchGamepad(bool primary=true);
  ~TouchGamepad() override;
  void LoadConfig() override {}
  void SaveConfig() override {}
  void Process() override;
  bool GetButton(e_ButtonFunction f) override;
  float GetButtonValue(e_ButtonFunction f) override;
  void SetButton(e_ButtonFunction f, bool value) override;
  bool GetPreviousButtonState(e_ButtonFunction f) override;
  Vector3 GetDirection() override;
  Vector3 GetMenuDirection();
  void SetRumble(float, float, unsigned int) override {}
  void SubmitSnapshot(float x, float y, unsigned int buttons, bool gameplay,float charge=0);
  float GetActionCharge();
  unsigned int GetActionFlags();
  bool IsFlick();  // 2027.58 the last feint was asked with a swipe up
  void SetGameplayMode(bool gameplay);
  static bool IsGameplayMode() { return gameplayMode.load(); }
  void Reset();
  bool ConsumeMenuActivate();
  bool ConsumeMenuBack();
  static TouchGamepad* GetInstance() { return instance; }
  static TouchGamepad* GetRemote() { return remote; }
private:
  static TouchGamepad* instance;
  static TouchGamepad* remote;
  static std::atomic<bool> gameplayMode;
  std::array<bool, e_ButtonFunction_Size> current{}, previous{}, pending{}, pulses{};
  Vector3 direction{0, 0, 0};
  Vector3 targetDirection{0, 0, 0};
  bool menuActivate = false, menuBack = false;
  unsigned int lastMask = 0;
  float actionCharge = 0;
  unsigned int actionFlags=0;
  bool flick=false;
  void ResetUnlocked();
};
}
#endif
