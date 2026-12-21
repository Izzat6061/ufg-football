// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_MENU_INGAME_REPLAY
#define _HPP_MENU_INGAME_REPLAY

#include "../../onthepitch/match.hpp"
#include "utils/gui2/page.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/windowmanager.hpp"
#include "mobile_broadcast.hpp"

using namespace blunted;

class ReplayPage : public Gui2Page {
public:
  ReplayPage(Gui2WindowManager* windowManager, const Gui2PageData& pageData);
  virtual ~ReplayPage();

  void OnClose();
  void Autorun(int replayHistoryOffset_ms, bool stayInReplay);
  void SkipBroadcast();

protected:
  Match* match;

  virtual void Process();
  virtual void ProcessKeyboardEvent(KeyboardEvent* event);
  virtual void ProcessJoystickEvent(JoystickEvent* event);
  void ProcessInput(const Vector3& direction, bool button1, bool button2, bool slowMotion);
  void UpdateTimeLabel();

  signed long actualTime_ms;
  unsigned long minTime_ms;
  unsigned long maxTime_ms;

  int cam;
  int replayCamCount;
  float modifierValue;

  bool autoRun;
  bool stayInReplay;
  bool slowMotion;
  bool closeWhenAutorunCompletes;
  bool mobileBroadcast=false,mobileClosing=false;
  bool offsideReplay=false;           // 2027.52: offside call - slow run, freeze, lines
  unsigned int freezeStarted=0;
  unsigned int mobileTransitionStarted=0;
  ufg::ReplayPlaybackClock playbackClock;
  bool replayAvailable=true;
  std::string previousTimeLabel;

  Gui2Caption* timeLabel;
};

#endif
