// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_PLAYERBASE
#define _HPP_PLAYERBASE

#include "../../data/playerdata.hpp"
#include "../pressingsystem.hpp"
#include "../sprintmodel.hpp"
#include "controller/icontroller.hpp"
#include "humanoid/humanoidbase.hpp"
#include "scene/scene3d/node.hpp"

class Match;

class PlayerBase {
public:
  PlayerBase(Match* match, PlayerData* playerData);
  virtual ~PlayerBase();

  int GetID() const { return id; }
  PlayerData* GetPlayerData() { return playerData; }

  bool IsActive() { return isActive; }

  // get ready for some action
  virtual void Activate(boost::intrusive_ptr<Node> humanoidSourceNode,
                        boost::intrusive_ptr<Node> fullbodySourceNode,
                        std::map<Vector3, Vector3>& colorCoords,
                        boost::intrusive_ptr<Resource<Surface>> kit,
                        std::shared_ptr<AnimCollection> animCollection) = 0;
  // go back to bench/take a shower
  virtual void Deactivate();

  void SetKit(boost::intrusive_ptr<Resource<Surface>> newKit) { humanoid->SetKit(newKit); }

  void ResetPosition(const Vector3& newPos, const Vector3& focusPos) {
    humanoid->ResetPosition(newPos, focusPos);
  }
  void OffsetPosition(const Vector3& offset) { humanoid->OffsetPosition(offset); }

  inline int GetFrameNum() { return humanoid->GetFrameNum(); }
  inline int GetFrameCount() { return humanoid->GetFrameCount(); }

  inline Vector3 GetPosition() const { return humanoid->GetPosition(); }
  inline Vector3 GetGeomPosition() const { return humanoid->GetGeomPosition(); }
  inline Vector3 GetVisibleHeadPosition() const { return humanoid->GetVisibleHeadPosition(); }
  inline Vector3 GetDirectionVec() const { return humanoid->GetDirectionVec(); }
  inline Vector3 GetBodyDirectionVec() const { return humanoid->GetBodyDirectionVec(); }
  inline Vector3 GetMovement() const { return humanoid->GetMovement(); }
  inline radian GetAngle() const { return humanoid->GetAngle(); }
  inline radian GetRelBodyAngle() const { return humanoid->GetRelBodyAngle(); }
  inline e_Velocity GetEnumVelocity() const { return humanoid->GetEnumVelocity(); }
  inline float GetFloatVelocity() const { return EnumToFloatVelocity(humanoid->GetEnumVelocity()); }
  inline e_FunctionType GetCurrentFunctionType() const {
    return humanoid->GetCurrentFunctionType();
  }
  inline e_FunctionType GetPreviousFunctionType() const {
    return humanoid->GetPreviousFunctionType();
  }

  void TripMe(const Vector3& tripVector, int tripType) { humanoid->TripMe(tripVector, tripType); }

  void RequestCommand(PlayerCommandQueue& commandQueue);
  IController* GetController();
  void SetExternalController(IController* externalController);
  IController* GetExternalController() { return externalController; }

  void SetDebug(bool state);
  bool GetDebug() const;

  boost::intrusive_ptr<Node> GetHumanoidNode() { return humanoid->GetHumanoidNode(); }
  boost::intrusive_ptr<Node> GetFullbodyNode() { return humanoid->GetFullbodyNode(); }

  float GetDecayingPositionOffsetLength() { return humanoid->GetDecayingPositionOffsetLength(); }

  virtual void Process();
  virtual void PreparePutBuffers(unsigned long snapshotTime_ms);
  virtual void FetchPutBuffers(unsigned long putTime_ms);
  void Put();
  void PutMobileBreakPresentation(int mode,unsigned long wallTime_ms){humanoid->PutMobileBreakPresentation(mode,wallTime_ms);}
  void PutFilmPose(const ufg::film::Pose& pose,const Vector3& origin,float yaw){humanoid->PutFilmPose(pose,origin,yaw);}
  void HideMobileBody(){humanoid->HideMobileBody();}

  void UpdateFullbodyNodes() { humanoid->UpdateFullbodyNodes(); }
  void HideMobileReplica() { humanoid->Hide(); } // UFG_ROOM
  bool NeedsModelUpdate() { return humanoid->NeedsModelUpdate(); }
  void UpdateFullbodyModel() { humanoid->UpdateFullbodyModel(); }
  bool UsesMobileGpuSkin() const { return humanoid->UsesMobileGpuSkin(); }

  virtual float GetStat(const char* name) const;
  float GetVelocityMultiplier() const;
  float GetMaxVelocity() const;

  const Anim* GetCurrentAnim() { return humanoid->GetCurrentAnim(); }
  const Anim* GetPreviousAnim() { return humanoid->GetPreviousAnim(); }

  void SetLastTouchTime_ms(unsigned long touchTime_ms) { this->lastTouchTime_ms = touchTime_ms; }
  unsigned long GetLastTouchTime_ms() { return lastTouchTime_ms; }
  // 2027.26: when a human won the ball with a controlled (pressing) tackle - the CPU gets a
  // short window in which it cannot simply poke the ball straight back (see humanoid.cpp).
  // 2027.55: until then the opponents he has beaten cannot play at the ball (humanoid.cpp)
  void SetShieldUntil_ms(unsigned long time) { shieldUntil_ms = time; }
  // 2027.60: a slide took the ball off him; he has to go round or over the man first.
  void SetBeatenUntil_ms(unsigned long time) { beatenUntil_ms = time; }
  unsigned long GetBeatenUntil_ms() const { return beatenUntil_ms; }
  unsigned long GetShieldUntil_ms() const { return shieldUntil_ms; }
  void SetTackleWinTime_ms(unsigned long time_ms) { tackleWinTime_ms = time_ms; }
  unsigned long GetTackleWinTime_ms() const { return tackleWinTime_ms; }
  void SetLastTouchType(e_TouchType touchType) { this->lastTouchType = touchType; }
  e_TouchType GetLastTouchType() { return lastTouchType; }
  float GetLastTouchBias(int decay_ms, unsigned long time_ms = 0);

  const NodeMap& GetNodeMap() { return humanoid->GetNodeMap(); }

  float GetFatigueFactorInv() const { return fatigueFactorInv; }
  void RelaxFatigue(float howMuch) {
    fatigueFactorInv += howMuch;
    fatigueFactorInv = clamp(fatigueFactorInv, 0.01f, 1.0f);
  }
  float GetConfidenceFactor() const { return confidenceFactor; }
  // 2027.60 pressing (pressingsystem.hpp): his breath for sprints, what it leaves him of his pace
  // and sharpness, and the clock of his pressing.
  float GetBreath() const { return breath.left; }
  const ufg::PressCondition& GetCondition() const { return condition; }
  ufg::PressClock& GetPressClock() { return pressClock; }

  float GetInjuryLevel() const { return injuryLevel; }
  void Injure(float severity) {
    injuryLevel = clamp(injuryLevel + severity, 0.0f, 1.0f);
  }

  float GetAverageStat() { return averageStat; }

  virtual void ResetSituation(const Vector3& focusPos);

protected:
  Match* match;

  PlayerData* playerData;
  const int id;

  bool debug;

  HumanoidBase* humanoid;
  IController* controller;
  IController* externalController;

  bool isActive;

  unsigned long lastTouchTime_ms;
  unsigned long shieldUntil_ms = 0;
  unsigned long beatenUntil_ms = 0;
  unsigned long tackleWinTime_ms = 0;
  e_TouchType lastTouchType;

  static int playerCount;

  float fatigueFactorInv;
  ufg::SprintBreath breath;
  ufg::PressCondition condition;
  ufg::PressClock pressClock;
  float confidenceFactor;
  float injuryLevel;

  float averageStat;

  std::vector<Vector3> positionHistoryPerSecond;  // resets too (on ResetSituation() calls)
};

#endif
