// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_HUMANOID
#define _HPP_HUMANOID

#include "../../../gamedefines.hpp"
#include "humanoidbase.hpp"

using namespace blunted;

class Player;
class Team;

class Humanoid : public HumanoidBase {
public:
  Humanoid(Player* player, boost::intrusive_ptr<Node> humanoidSourceNode,
           boost::intrusive_ptr<Node> fullbodySourceNode, std::map<Vector3, Vector3>& colorCoords,
           std::shared_ptr<AnimCollection> animCollection,
           boost::intrusive_ptr<Node> fullbodyTargetNode,
           boost::intrusive_ptr<Resource<Surface>> kit, int bodyUpdatePhaseOffset);
  virtual ~Humanoid();

  Player* CastPlayer() const;

  virtual void Process();
  void SlipOnWetGrass();
  void PlaySlideContact();

  virtual void CalculateGeomOffsets();

  bool TouchPending() { return (currentAnim->frameNum < currentAnim->touchFrame) ? true : false; }
  bool TouchAnim() { return (currentAnim->touchFrame != -1) ? true : false; }
  Vector3 GetTouchPos() { return currentAnim->touchPos; }
  int GetTouchFrame() { return currentAnim->touchFrame; }
  int GetCurrentFrame() { return currentAnim->frameNum; }

  void SelectRetainAnim();

  virtual void ResetSituation(const Vector3& focusPos);

protected:
  bool SlideMayStart() const;
  bool slidePlayed = false;  // 2027.60: the leg of this slide has met the ball
  float slideSteer = 0.f;    // m he may still move over to meet it
  void SteerSlide(std::vector<Vector3>& path, const Vector3& from, const Vector3& way, int frame);
  bool MobileMovementRetarget() const; // UFG_MOBILE_RETARGET_DECL
  bool MobileRecoveryKickReady() const;
  bool MobileTouchRetarget() const;
  bool MobileDirectTouch() const;
  int MobileKickEntry(Animation* anim, e_FunctionType type, int touchFrame) const;
  bool fullSwing = false;  // 2027.56: the kick being chosen is a cannon
  void ShowCannonAim() const;
  float GetHasteFactor(bool considerOpponentProximity = true) const;
  virtual bool SelectAnim(
      const PlayerCommand& command, e_InterruptAnim localInterruptAnim,
      bool preferPassAndShot = false);  // returns false on no applicable anim found
  bool NeedTouch(int animID, const PlayerCommand& command);
  float GetBodyBallDistanceAdvantage_deprecated(
      const Animation* anim, const Vector3& animTouchMovement, const Vector3& touchMovement,
      const Vector3& incomingMovement, const Vector3& outgoingMovement, radian outgoingAngle,
      /*const Vector3 &animBallToBall2D, */ const Vector3& bodyPos, const Vector3& FFO,
      const Vector3& animBallPos2D, const Vector3& actualBallPos2D, const Vector3& ballMovement2D,
      float radiusFactor, float radiusCheatDistance, float decayPow, bool debug = false) const;
  float GetBodyBallDistanceAdvantage(const Animation* anim, e_FunctionType functionType,
                                     const Vector3& animTouchMovement, const Vector3& touchMovement,
                                     const Vector3& incomingMovement,
                                     const Vector3& outgoingMovement, radian outgoingAngle,
                                     /*const Vector3 &animBallToBall2D, */ const Vector3& bodyPos,
                                     const Vector3& FFO, const Vector3& animBallPos2D,
                                     const Vector3& actualBallPos2D, const Vector3& ballMovement2D,
                                     float radiusFactor, float radiusCheatDistance, float decayPow,
                                     bool debug = false) const;
  signed int GetBestCheatableAnimID(
      const DataSet& sortedDataSet, bool useDesiredMovement, const Vector3& desiredDirection,
      float desiredVelocityFloat, bool useDesiredBodyDirection,
      const Vector3& desiredBodyDirectionRel, std::vector<Vector3>& positions_ret,
      int& animTouchFrame_ret, float& radiusOffset_ret, Vector3& touchPos_ret,
      Vector3& fullActionSmuggle_ret, Vector3& actionSmuggle_ret, radian& rotationSmuggle_ret,
      float hasteFactor, e_InterruptAnim localInterruptAnim, bool preferPassAndShot = false, bool quicker = false) const;
  Vector3 CalculateMovementSmuggle(const Vector3& desiredDirection, float desiredVelocityFloat);
  Vector3 GetBestPossibleTouch(const Vector3& desiredTouch, e_FunctionType functionType);

  Team* team;

  float TurnTempo() const;    // 2027.55: extra frames of a turning clip per 10 ms
  // 2027.55: strikes the ball at a point of the goal (strike.hpp); false: not such a shot.
  // The ball as he expects it; only a goalkeeper's save differs from the prediction.
  Vector3 ExpectedBall(unsigned int time_ms, e_FunctionType what) const;
  bool PlaceShot(Vector3& velocity, float offset, bool computer);
  Vector3 RollPass(const Vector3& target, float seconds, float speed, float curl);
  bool CarrierShieldsBall();  // 2027.55: the human dribbler keeps the ball from this opponent
  float turnCarry = 0.0f;
  mutable bool missDiveReach = false;  // 2027.26: keeper dives at an unreachable shot (no save)
  mutable int stat_GetBodyBallDistanceAdvantage_RadiusDeny;
  mutable int stat_GetBodyBallDistanceAdvantage_DistanceDeny;
};

#endif
