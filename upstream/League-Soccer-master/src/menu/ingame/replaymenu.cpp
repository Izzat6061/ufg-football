// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "replaymenu.hpp"

#include "../../hid/gamepad.hpp"
#include "../../hid/keyboard.hpp"
#include "framework/scheduler.hpp"
#include "main.hpp"
#include "managers/environmentmanager.hpp"
#include "utils/gui2/widgets/caption.hpp"
#include "utils/gui2/widgets/frame.hpp"
#include "utils/localization.hpp"
#include "mobile_runtime.hpp"
#include "../../onthepitch/mobileoffside.hpp"
#ifdef __ANDROID__
#include "mobile_broadcast.hpp"
#endif

using namespace blunted;

ReplayPage::ReplayPage(Gui2WindowManager* windowManager, const Gui2PageData& pageData)
    : Gui2Page(windowManager, pageData) {
  match = GetGameTask()->GetMatch();
#ifdef __ANDROID__
  mobileBroadcast=pageData.properties->GetBool("mobile_goal_broadcast",false);
  offsideReplay=mobileBroadcast&&pageData.properties->GetBool("mobile_offside_replay",false);
#endif

  this->SetFocus();
  this->Show();

  signed long tmp =
      match->GetActualTime_ms() - match->GetReplaySize_ms();  // must be signed for negative numbers
  minTime_ms = std::max((signed long)10, tmp);
  signed long tmp2 = static_cast<signed long>(match->GetActualTime_ms()) - 10;
  maxTime_ms = static_cast<unsigned long>(std::max(10L, tmp2));
  if(offsideReplay){
#ifdef __ANDROID__
    const unsigned long passTime_ms=ufg::offside::Current().passTime_ms;
    const auto window=ufg::offside::ReplayWindow(ufg::FirstMobileReplayFrame(),ufg::LastMobileReplayFrame(),passTime_ms);
    minTime_ms=window.begin;maxTime_ms=window.end;replayAvailable=window.available;
    if(!replayAvailable){minTime_ms=maxTime_ms=std::max(10UL,ufg::LastMobileReplayFrame());}
    SDL_Log("UFG offside replay: captured=%lu..%lu pass=%lu playback=%lu..%lu available=%d",ufg::FirstMobileReplayFrame(),ufg::LastMobileReplayFrame(),passTime_ms,minTime_ms,maxTime_ms,replayAvailable);
#endif
  }else if(mobileBroadcast){
#ifdef __ANDROID__
    const auto window=ufg::GoalReplayWindow(ufg::FirstMobileReplayFrame(),ufg::LastMobileReplayFrame(),match->GetGoalReplayTime_ms(),600);
    minTime_ms=window.begin;maxTime_ms=window.end;replayAvailable=window.available;
    SDL_Log("UFG goal replay: captured=%lu..%lu goal=%lu playback=%lu..%lu available=%d",ufg::FirstMobileReplayFrame(),ufg::LastMobileReplayFrame(),match->GetGoalReplayTime_ms(),minTime_ms,maxTime_ms,replayAvailable);
#endif
  }
  actualTime_ms = std::max<long>(minTime_ms,static_cast<long>(maxTime_ms)-3000L);
  playbackClock.Start(actualTime_ms,SDL_GetTicks());
  replayCamCount = match->GetReplayCamCount();

  cam = 0;
  modifierValue = 0.0f;
  autoRun = false;
  slowMotion = false;
  stayInReplay = true;
  closeWhenAutorunCompletes = false;

  Gui2Frame* header = new Gui2Frame(windowManager, "frame_replay_header", 36, 2, 28, 7, true);
  this->AddView(header);
  header->Show();
  Gui2Caption* title =
      new Gui2Caption(windowManager, "caption_replay_title", 2, 2, 24, 3,
                      Localization::GetInstance().Translate("ingame_replay_title"));
  title->SetPosition(14.0f - title->GetTextWidthPercent() * 0.5f, 2.0f);
  header->AddView(title);
  title->Show();

  Gui2Frame* footer = new Gui2Frame(windowManager, "frame_replay_footer", 15, 89, 70, 9, true);
  this->AddView(footer);
  footer->Show();
  Gui2Caption* help =
      new Gui2Caption(windowManager, "caption_replay_help", 2, 1.2f, 66, 2.5f,
                      Localization::GetInstance().Translate("ingame_replay_help"));
  help->SetPosition(35.0f - help->GetTextWidthPercent() * 0.5f, 1.2f);
  footer->AddView(help);
  help->Show();

  timeLabel = new Gui2Caption(windowManager, "caption_replay_time", 2, 4.5f, 66, 3, "");
  footer->AddView(timeLabel);
  timeLabel->Show();
  UpdateTimeLabel();
  if(mobileBroadcast){header->Hide();footer->Hide();}

  sig_OnClose.connect([this](...) { OnClose(); });

  match->SetAutoUpdateIngameCamera(false);

  match->replayState.Lock();
  match->replayState->viewTime_ms = actualTime_ms;  // minTime_ms;
  match->replayState->cam = cam;
  match->replayState->modifierValue = 0.0f;
  match->replayState->dirty = true;
  match->replayState.Unlock();
}

ReplayPage::~ReplayPage() {}

void ReplayPage::OnClose() {
  if(mobileBroadcast){ufg::broadcastStarted=SDL_GetTicks();ufg::broadcastPhase=5;}
  if(offsideReplay){ufg::offside::replayStage.store(0);ufg::offside::lineReveal.store(0.f);}
  if (!GetScheduler())
    return;  // 2027.62: the game is closed during a replay; the match has gone before this page
  match->replayState.Lock();
  match->replayState->viewTime_ms = maxTime_ms;
  match->replayState->cam = cam;
  match->replayState->modifierValue = 0.0f;
  match->replayState->dirty = true;
  match->replayState.Unlock();

  GetScheduler()->ResetTaskSequenceTime("game");
  match->SetAutoUpdateIngameCamera(true);

  // UFG_GOAL_RESUME_BEGIN: use native kickoff preparation on the first resumed
  // simulation tick, including an early celebration skip. Never rewrite clocks.
  if(mobileBroadcast&&match->IsGoalScored()&&match->GetReferee())
    match->GetReferee()->AlterSetPiecePrepareTime(match->GetActualTime_ms());
  // UFG_GOAL_RESUME_END

  if (stayInReplay)
    match->Pause(false);  // todo: handle gracefully instead of using stayInReplay :p only unpause
                          // when started from gamepage instead of ingame page
}

void ReplayPage::Autorun(int replayHistoryOffset_ms, bool stayInReplay) {
  autoRun = true;
  closeWhenAutorunCompletes = true;
  cam = 1;
  modifierValue = 0.0;
  signed long tmp = static_cast<long>(maxTime_ms) - replayHistoryOffset_ms;
  actualTime_ms = clamp(tmp, minTime_ms, maxTime_ms);
  this->stayInReplay = stayInReplay;
  playbackClock.Start(actualTime_ms,SDL_GetTicks());
  if(mobileBroadcast){
    actualTime_ms=minTime_ms;mobileTransitionStarted=SDL_GetTicks();ufg::broadcastStarted=mobileTransitionStarted;ufg::broadcastPhase=2;
    if(offsideReplay){cam=4;modifierValue=0.f;}
    match->replayState.Lock();match->replayState->viewTime_ms=actualTime_ms;match->replayState->cam=cam;match->replayState->dirty=true;match->replayState.Unlock();
  }
}
void ReplayPage::SkipBroadcast(){
  if(!mobileBroadcast||mobileClosing)return;
  mobileClosing=true;mobileTransitionStarted=SDL_GetTicks();ufg::broadcastStarted=mobileTransitionStarted;ufg::broadcastPhase=4;
}

void ReplayPage::UpdateTimeLabel() {
  if(mobileBroadcast)return; // Canvas owns this caption; no hidden font uploads.
  unsigned long replaySize_ms = maxTime_ms - minTime_ms;
  unsigned long elapsed_ms = actualTime_ms - minTime_ms;
  float positionPct = (replaySize_ms > 0) ? (elapsed_ms * 100.0f / replaySize_ms) : 0.0f;
  unsigned long secsAgo = (maxTime_ms - actualTime_ms) / 1000;
  std::string label = std::string(slowMotion ? "[0.5x] " : "") + int_to_str(elapsed_ms / 1000) +
                      "s / " + int_to_str(replaySize_ms / 1000) + "s  (" +
                      int_to_str(static_cast<int>(round(positionPct))) + "%)  -" +
                      int_to_str(secsAgo) + "s";
  if(label==previousTimeLabel)return;
  previousTimeLabel=label;timeLabel->SetCaption(label);
  timeLabel->SetPosition(35.0f - timeLabel->GetTextWidthPercent() * 0.5f, 4.5f);
}

void ReplayPage::Process() {
  if(mobileBroadcast){
    const unsigned int elapsed=SDL_GetTicks()-mobileTransitionStarted;
    if(mobileClosing){if(elapsed>=380){closeWhenAutorunCompletes=false;GoBack();}return;}
    if(ufg::broadcastPhase.load()==2){
      if(elapsed<380)return;
      if(!replayAvailable){SkipBroadcast();return;}
      playbackClock.Start(actualTime_ms,SDL_GetTicks());ufg::broadcastStarted=SDL_GetTicks();ufg::broadcastPhase=3;
    }
  }
  if (autoRun) {
    Vector3 direction;
    // 2026.21.10 TV-style goal replay edit: broadcast side angle for the build-up, cut to
    // behind the goal for the finish, then a slow-motion close orbit around the ball.
    double speed = mobileBroadcast ? .8 : slowMotion ? .5 : 1.;
    if (offsideReplay) {
      // 2027.52: the run in slow motion that keeps slowing down, then the freeze on the pass.
      const float progress = maxTime_ms > minTime_ms
                                 ? float(actualTime_ms - minTime_ms) / float(maxTime_ms - minTime_ms)
                                 : 1.f;
      cam = 4;
      if (freezeStarted) {
        const unsigned int held = SDL_GetTicks() - freezeStarted;
        modifierValue = 1.f + std::min(1.f, held / float(ufg::offside::kFreeze_ms));
        const float reveal = std::min(1.f, std::max(0.f, (held - 300.f) / 650.f));
        ufg::offside::lineReveal.store(reveal * reveal * (3.f - 2.f * reveal));
        if (held >= ufg::offside::kFreeze_ms) {
          SkipBroadcast();
          return;
        }
        ProcessInput(Vector3(), false, false, false);
        return;
      }
      modifierValue = progress;
      speed = ufg::offside::ReplaySpeed(progress);
    } else if (mobileBroadcast && maxTime_ms > minTime_ms) {
      const float progress = float(actualTime_ms - minTime_ms) / float(maxTime_ms - minTime_ms);
      if (progress < .40f) {
        cam = 0;
        modifierValue = -.40f;
      } else if (progress < .74f) {
        cam = 1;
        modifierValue = 0.f;
      } else {
        cam = 2;
        modifierValue = .65f + (progress - .74f) / .26f * .70f;  // near-side orbit
        speed = .42;
      }
    }
    actualTime_ms=playbackClock.Advance(SDL_GetTicks(),speed,maxTime_ms);
    ProcessInput(direction, false, false, slowMotion);
  }
}

void ReplayPage::ProcessKeyboardEvent(KeyboardEvent* event) {
  const std::vector<IHIDevice*>& controllers = GetControllers();
  HIDKeyboard* keyboard = nullptr;
  for (IHIDevice* c : controllers) {
    if (c && c->GetDeviceType() == e_HIDeviceType_Keyboard) {
      keyboard = static_cast<HIDKeyboard*>(c);
      break;
    }
  }
  if (!keyboard) {
    return;
  }

  bool button1 = false;
  bool button2 = false;
  bool slowMo = false;
  if (event->GetKeyOnce(keyboard->GetFunctionMapping(e_ButtonFunction_ShortPass)))
    button1 = true;
  if (event->GetKeyOnce(keyboard->GetFunctionMapping(e_ButtonFunction_HighPass)))
    button2 = true;
  if (event->GetKeyContinuous(keyboard->GetFunctionMapping(e_ButtonFunction_Sprint)))
    slowMo = true;

  Vector3 direction;
  if (event->GetKeyContinuous(keyboard->GetFunctionMapping(e_ButtonFunction_Left)))
    direction.coords[0] += -0.5f;
  if (event->GetKeyContinuous(keyboard->GetFunctionMapping(e_ButtonFunction_Right)))
    direction.coords[0] += 0.5f;
  if (event->GetKeyContinuous(keyboard->GetFunctionMapping(e_ButtonFunction_Up)))
    direction.coords[1] += -0.5f;
  if (event->GetKeyContinuous(keyboard->GetFunctionMapping(e_ButtonFunction_Down)))
    direction.coords[1] += 0.5f;

  ProcessInput(direction, button1, button2, slowMo);
}

void ReplayPage::ProcessJoystickEvent(JoystickEvent* event) {
  int controllerID = 0;
  const std::vector<IHIDevice*>& controllers = GetControllers();

  // Find the gamepad driving Player 1. Do not assume the keyboard is at index 0
  // and a gamepad at index 1 - with no pad connected that cast would be OOB.
  HIDGamepad* gamepad = nullptr;
  for (IHIDevice* c : controllers) {
    if (c && c->GetDeviceType() == e_HIDeviceType_Gamepad) {
      gamepad = static_cast<HIDGamepad*>(c);
      break;
    }
  }
  if (!gamepad) {
    return;
  }

  bool button1 =
      event->GetButton(0, gamepad->GetControllerMapping(
                              gamepad->GetFunctionMapping(e_ButtonFunction_LongPass))) ||
      event->GetButton(0,
                       gamepad->GetControllerMapping(gamepad->GetFunctionMapping(
                           e_ButtonFunction_ShortPass)));  // need 2 options because maybe the first
                                                           // is set to gui's 'escape' function
  bool button2 =
      event->GetButton(0, gamepad->GetControllerMapping(
                              gamepad->GetFunctionMapping(e_ButtonFunction_HighPass))) ||
      event->GetButton(0, gamepad->GetControllerMapping(gamepad->GetFunctionMapping(
                              e_ButtonFunction_Shot)));  // need 2 options because maybe the first
                                                         // is set to gui's 'escape' function
  bool slowMo = event->GetButton(
      0, gamepad->GetControllerMapping(gamepad->GetFunctionMapping(e_ButtonFunction_Sprint)));

  Vector3 direction;
  direction.coords[0] = event->GetAxis(0, 0);
  direction.coords[1] = event->GetAxis(0, 1);

  float deadzone = 0.2f;
  if (fabs(direction.coords[0]) < deadzone) {
    direction.coords[0] = 0.0f;
  } else {
    direction.coords[0] =
        pow((fabs(direction.coords[0]) - deadzone) * (1.0f / (1.0f - deadzone)), 2.0f) *
        signSide(direction.coords[0]);
  }
  deadzone = 0.4f;
  if (fabs(direction.coords[1]) < deadzone) {
    direction.coords[1] = 0.0f;
  } else {
    direction.coords[1] =
        pow((fabs(direction.coords[1]) - deadzone) * (1.0f / (1.0f - deadzone)), 4.0f) *
        signSide(direction.coords[1]);
  }

  ProcessInput(direction, button1, button2, slowMo);
}

void ReplayPage::ProcessInput(const Vector3& direction, bool button1, bool button2,
                              bool slowMoInput) {
  // slow-motion: held sprint button halves playback speed
  slowMotion = slowMoInput;

  // autorun
  if (button2 && autoRun == false) {
    actualTime_ms = minTime_ms;
    autoRun = true;
    playbackClock.Start(actualTime_ms,SDL_GetTicks());
    closeWhenAutorunCompletes = false;
  } else if (button2) {
    autoRun = false;
    closeWhenAutorunCompletes = false;
  }
  if (button1 && autoRun == true) {
    autoRun = false;
    closeWhenAutorunCompletes = false;
  } else if (button1) {
    cam++;
    if (cam == replayCamCount)
      cam = 0;
  }

  if (!autoRun) {
    modifierValue += direction.coords[1] * 0.05f;
  }

  if (cam == 4) {
    // offside replay: 0..2, set by Process()
  } else if (cam == 2) {
    if (modifierValue < -1.0f)
      modifierValue += 2.0f;
    if (modifierValue > 1.0f)
      modifierValue -= 2.0f;
  } else {
    modifierValue = clamp(modifierValue, -1.0f, 1.0f);
  }

  float speedMultiplier = slowMotion ? 0.5f : 1.0f;
  float timeMovement = direction.coords[0] * 2.0f * speedMultiplier;
  if(!autoRun)actualTime_ms += int(round(timeMovement * 10.0f));

  if (autoRun && actualTime_ms >= (signed int)maxTime_ms && offsideReplay) {
    // Hold the frame of the pass; Process() draws the lines and ends the replay (2027.52).
    actualTime_ms=maxTime_ms;
    if(!freezeStarted){freezeStarted=SDL_GetTicks();if(!freezeStarted)freezeStarted=1;ufg::offside::replayStage.store(2);}
  } else if (autoRun && actualTime_ms >= (signed int)maxTime_ms) {
    if(mobileBroadcast){actualTime_ms=maxTime_ms;SkipBroadcast();return;}
    autoRun = false;
    if (closeWhenAutorunCompletes) {
      closeWhenAutorunCompletes = false;
      GoBack();
      return;
    }
  }

  actualTime_ms = clamp(actualTime_ms, minTime_ms, maxTime_ms);

  UpdateTimeLabel();

  unsigned long resultTime = actualTime_ms;

  // feed results to match - replays are effectively replayed there

  match->replayState.Lock();
  match->replayState->viewTime_ms = resultTime;
  match->replayState->cam = cam;
  match->replayState->modifierValue = modifierValue;
  match->replayState->dirty = true;
  match->replayState.Unlock();
}
