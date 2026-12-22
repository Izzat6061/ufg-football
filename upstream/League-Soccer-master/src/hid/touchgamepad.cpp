// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "touchgamepad.hpp"
#include "../onthepitch/mobileactionflags.hpp"
#include "../onthepitch/mobilecareer.hpp"
#include <algorithm>
#include <cmath>
namespace blunted {
TouchGamepad* TouchGamepad::instance = nullptr;
TouchGamepad* TouchGamepad::remote = nullptr;
std::atomic<bool> TouchGamepad::gameplayMode{false};
TouchGamepad::TouchGamepad(bool primary) {
  deviceType = e_HIDeviceType_Touch;
  identifier = "UFG Canvas Touch";
  if(primary){instance=this;gameplayMode=false;}else remote=this;
}
TouchGamepad::~TouchGamepad() { if(instance==this){instance=nullptr;gameplayMode=false;}if(remote==this)remote=nullptr; }
void TouchGamepad::ResetUnlocked() {
  current.fill(false); previous.fill(false); pending.fill(false); pulses.fill(false);
  direction = Vector3(0, 0, 0); targetDirection = Vector3(0, 0, 0); lastMask = 0; menuActivate = menuBack = false;
  actionCharge = 0;
  actionFlags=0;flick=false;
}
void TouchGamepad::Reset() { std::lock_guard<std::mutex> lock(mutex); ResetUnlocked(); }
void TouchGamepad::SetGameplayMode(bool gameplay) {
  std::lock_guard<std::mutex> lock(mutex);
  if (gameplayMode.load() != gameplay) { ResetUnlocked(); gameplayMode = gameplay; }
}
void TouchGamepad::SubmitSnapshot(float x, float y, unsigned int buttons, bool gameplay,float charge) {
  std::lock_guard<std::mutex> lock(mutex);
  if (gameplay != gameplayMode.load() || !std::isfinite(x) || !std::isfinite(y)) return;
  const float len = std::sqrt(x*x + y*y);
  if (len > 1) { x /= len; y /= len; }
  targetDirection = Vector3(x, -y, 0);
  if (!gameplay) {
    menuActivate |= (buttons & 1) && !(lastMask & 1);
    menuBack |= (buttons & 2) && !(lastMask & 2);
  }
  if ((buttons & ~lastMask & 15) != 0 && std::isfinite(charge)) actionCharge=std::max(0.f,std::min(1.f,charge));
  if((buttons&~lastMask&15)!=0)actionFlags=buttons&ufg::MobilePassFlags;
  if((buttons&~lastMask&64)!=0)flick=(buttons&ufg::MobileFlickFlag)!=0;
  lastMask = buttons;
  std::array<bool, e_ButtonFunction_Size> next{};
  if (gameplay) {
    next[e_ButtonFunction_ShortPass] = buttons & 1;
    next[e_ButtonFunction_Pressure] = (buttons & 1) || (buttons & 512);
    next[e_ButtonFunction_Shot] = buttons & 2;
    next[e_ButtonFunction_Sliding] = buttons & 2;
    next[e_ButtonFunction_LongPass] = buttons & 4;
    next[e_ButtonFunction_KeeperRush] = buttons & 4;
    next[e_ButtonFunction_HighPass] = buttons & 8;
    next[e_ButtonFunction_Sprint] = buttons & 16;
    next[e_ButtonFunction_Switch] = buttons & 32;
    next[e_ButtonFunction_Special] = buttons & 64;
    next[e_ButtonFunction_Dribble] = buttons & 128;
    next[e_ButtonFunction_TeamPressure] = buttons & 256;
  }
  next[e_ButtonFunction_Left] = x < -0.35f;
  next[e_ButtonFunction_Right] = x > 0.35f;
  next[e_ButtonFunction_Up] = y < -0.35f;
  next[e_ButtonFunction_Down] = y > 0.35f;
  for (size_t i = 0; i < next.size(); ++i) pulses[i] = pulses[i] || (next[i] && !pending[i]);
  pending = next;
}
void TouchGamepad::Process() {
  std::lock_guard<std::mutex> lock(mutex);
  previous = current;
  // Native fixed-tick response, independent of Android display refresh rate.
  const float dx = targetDirection.coords[0] - direction.coords[0];
  const float dy = targetDirection.coords[1] - direction.coords[1];
  // The Canvas already filters the dead zone and thumb travel, so there is no filter here: with
  // gain 1 the stick's position is used in full on the next tick, on push and on release.
  const float gain = 1.0f;
  direction.coords[0] += dx * gain;
  direction.coords[1] += dy * gain;
  if (std::fabs(direction.coords[0]) + std::fabs(direction.coords[1]) < 0.003f &&
      targetDirection.coords[0] == 0 && targetDirection.coords[1] == 0) direction = Vector3(0, 0, 0);
  for (size_t i = 0; i < current.size(); ++i) current[i] = pending[i] || pulses[i];
  pulses.fill(false);
}
bool TouchGamepad::GetButton(e_ButtonFunction f) {
  std::lock_guard<std::mutex> lock(mutex);
  return f >= 0 && f < e_ButtonFunction_Size && current[f];
}
float TouchGamepad::GetButtonValue(e_ButtonFunction f) { return GetButton(f) ? 1.0f : 0.0f; }
void TouchGamepad::SetButton(e_ButtonFunction f, bool value) {
  std::lock_guard<std::mutex> lock(mutex);
  if (f >= 0 && f < e_ButtonFunction_Size) current[f] = pending[f] = value;
}
bool TouchGamepad::GetPreviousButtonState(e_ButtonFunction f) {
  std::lock_guard<std::mutex> lock(mutex);
  return f >= 0 && f < e_ButtonFunction_Size && previous[f];
}
Vector3 TouchGamepad::GetDirection() {
  std::lock_guard<std::mutex> lock(mutex);
  float x = direction.coords[0], y = direction.coords[1];
  ufg::RotateTouchInput(x, y);  // footballer camera: joystick follows the view
  return Vector3(x, y, 0);
}
float TouchGamepad::GetActionCharge() { std::lock_guard<std::mutex> lock(mutex); return actionCharge; }
bool TouchGamepad::IsFlick(){std::lock_guard<std::mutex> lock(mutex);return flick;}
unsigned int TouchGamepad::GetActionFlags(){std::lock_guard<std::mutex> lock(mutex);return actionFlags;}
Vector3 TouchGamepad::GetMenuDirection() { std::lock_guard<std::mutex> lock(mutex); return Vector3(direction.coords[0], -direction.coords[1], 0); }
bool TouchGamepad::ConsumeMenuActivate() { std::lock_guard<std::mutex> lock(mutex); bool v=menuActivate; menuActivate=false; return v; }
bool TouchGamepad::ConsumeMenuBack() { std::lock_guard<std::mutex> lock(mutex); bool v=menuBack; menuBack=false; return v; }
}
