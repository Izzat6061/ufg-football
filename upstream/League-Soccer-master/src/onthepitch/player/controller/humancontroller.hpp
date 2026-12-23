// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_FOOTBALL_ONTHEPITCH_HUMANCONTROLLER
#define _HPP_FOOTBALL_ONTHEPITCH_HUMANCONTROLLER

#include "../../../hid/ihidevice.hpp"
#include "playercontroller.hpp"
#include "../../sprinttap.hpp"
#include "../../mobilestates.hpp"

class Player;

class HumanController : public PlayerController {
public:
  HumanController(Match* match, IHIDevice* hid);
  virtual ~HumanController();

  virtual void SetPlayer(PlayerBase* player);

  virtual void RequestCommand(PlayerCommandQueue& commandQueue);
  virtual void Process();
  virtual Vector3 GetDirection();
  virtual float GetFloatVelocity();

  virtual int GetReactionTime_ms();

  IHIDevice* GetHIDevice() { return hid; }

  int GetActionMode() { return actionMode; }
  int GetGauge_ms() const { return gauge_ms; }
  float GetGaugeFactor() const;
  e_ButtonFunction GetActionButton() const { return actionButton; }
  bool IsSuperCancelling() const;
  bool IsMobileSprintCut() const{return mobileSprintCut.Active(matchTimeForCut);}
  int GetMobileDefenceMode() const;
  Vector3 GetMobileSteering() const{return mobileSteering;}

  virtual void Reset();

protected:
  void _GetHidInput(Vector3& rawInputDirection, float& rawInputVelocityFloat);
  bool _AssistMobilePass(PlayerCommand& command);
  void _StampMobileKick(PlayerCommand& command,int modifier);
  Player* _MobileContainmentTarget() const;
  void _MobileContainmentCommand(PlayerCommandQueue& commandQueue,Player* carrier);
  void _UpdateMobileDefence(Player* carrier);
  void _AssistMobileLoft(PlayerCommand& command);

  IHIDevice* hid;

  // set when a contextual button (example: pass/defend button) is pressed
  // once this is set and the button stays pressed, it stays the same
  // 0: undefined, 1: off-the-ball button active, 2: on-the-ball button active/action queued
  int actionMode;

  e_ButtonFunction actionButton;
  int actionBufferTime_ms;
  int gauge_ms;
  float mobileActionCharge = 0.0f;
  unsigned int mobileActionFlags=0;
  Vector3 mobileActionDirection;
  Player* mobilePassTarget = nullptr;
  Vector3 mobileActionStick,mobileActionBody;
  float mobileActionSpeed=0;
  unsigned int mobileActionSeed=0;
  int mobileContainmentCarrier=-1;
  Vector3 mobileContainmentVelocity;
  unsigned long mobileDefenceTime=0,matchTimeForCut=0;
  unsigned long mobilePressHeldSince=0,mobilePressHelperNext=0;
  unsigned long feintUntil=0;Vector3 feintDirection;  // 2026.21.10 sideways cut
  bool setPieceAiming=false;Vector3 setPieceAim;unsigned long setPieceAimTime=0;  // aimed corners/free kicks
  // 2027.47 swipe shot: the taker performs a real kick; the swipe is kept until it is struck.
  bool swipeShotQueued=false;unsigned long swipeShotTime=0;
  float swipeAimX=0.f,swipeAimY=.5f,swipeCurve=0.f,swipePower=.7f;
  void _UpdateSetPieceAim();  // eFootball-style helper press
  ufg::MobileOneTouchBuffer mobileOneTouch;
  ufg::MobileSprintCut mobileSprintCut;
  Vector3 mobileSteering;
  unsigned long mobileSteeringTime=0,mobileActionTouchBaseline=0;
  bool mobileSteeringReady=false;

  SprintTap sprintTap;

  // stuff to keep track of analog stick (or keys even) so that we can use a direction once it's
  // been pointed in for a while, instead of directly
  Vector3 previousDirection;
  Vector3 steadyDirection;
  int lastSteadyDirectionSnapshotTime_ms;
};

#endif
