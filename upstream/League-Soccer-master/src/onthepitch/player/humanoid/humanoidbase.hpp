// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_HUMANOIDBASE
#define _HPP_HUMANOIDBASE

#include "../../filmmotion.hpp"
#include "../../../gamedefines.hpp"
#include "../../../utils.hpp"
#include "../../AIsupport/mentalimage.hpp"
#include "animcollection.hpp"
#include "base/math/vector3.hpp"
#include "scene/scene3d/node.hpp"
#include "systems/graphics/skinrotation.hpp"
#include "systems/graphics/mobile_skinning.hpp" // UFG_RENDER_SKIN
#include "footik.hpp"
#include "posecarry.hpp"
#include "../../wetpitch.hpp"
#include <array>

using namespace blunted;

class PlayerBase;
class Match;

using NodeMap = std::map<const std::string, boost::intrusive_ptr<Node>>;

struct Joint {
  boost::intrusive_ptr<Node> node;
  Vector3 position;
  Quaternion orientation;
  Vector3 origPos;
};

struct WeightedBone {
  int jointID;
  float weight;
};

struct WeightedVertex {
  int vertexID;
  std::vector<WeightedBone> bones;
};

struct FloatArray {
  float* data;
  int size;
};

enum e_InterruptAnim {
  e_InterruptAnim_None,
  e_InterruptAnim_Switch,
  e_InterruptAnim_Sliding,
  e_InterruptAnim_Bump,
  e_InterruptAnim_Trip,
  e_InterruptAnim_Cheat,
  e_InterruptAnim_Cancel,
  e_InterruptAnim_ReQueue
};

struct RotationSmuggle {
  RotationSmuggle() {
    begin = 0;
    end = 0;
  }
  void operator=(const float& value) {
    begin = value;
    end = value;
  }
  radian begin;
  radian end;
};

struct Anim {
  Anim() {
    id = 0;
    frameNum = 0;

    rotationSmuggle.begin = 0;
    rotationSmuggle.end = 0;
    rotationSmuggleOffset = 0;
    touchFrame = -1;
    radiusOffset = 0.0;
  }

  int entryFrame = 0;  // 2027.54: a kick under the thumb enters its clip this far into the wind-up

  Animation* anim;
  signed int id;
  int frameNum;

  e_FunctionType functionType;

  e_InterruptAnim originatingInterrupt;

  Vector3 fullActionSmuggle;  // without cheatdiscarddistance
  Vector3 actionSmuggle;
  Vector3 actionSmuggleOffset;
  Vector3 actionSmuggleSustain;
  Vector3 actionSmuggleSustainOffset;
  Vector3 movementSmuggle;
  Vector3 movementSmuggleOffset;
  RotationSmuggle rotationSmuggle;
  radian rotationSmuggleOffset;
  signed int touchFrame;
  float radiusOffset;
  Vector3 touchPos;

  Vector3 incomingMovement;
  Vector3 outgoingMovement;

  Vector3 positionOffset;

  PlayerCommand originatingCommand;

  std::vector<Vector3> positions;
};

struct IdealAnimDescription {
  IdealAnimDescription() {
    foot = e_Foot_Left;
    incomingVelocityFloat = 0.0f;
    outgoingMovementRel = Vector3(0, 0, 0);
    ;
    incomingBodyDirectionRel = Vector3(0, -1, 0);
    desiredLookAtAbs = Vector3(0, 0, 0);
    baseAnim = false;
  }

  e_Foot foot;
  float incomingVelocityFloat;
  Vector3 outgoingMovementRel;
  Vector3 incomingBodyDirectionRel;
  Vector3 desiredLookAtAbs;
  bool baseAnim;
};

struct AnimApplyBuffer {
  AnimApplyBuffer() {
    frameNum = 0;
    snapshotTime_ms = 0;
    smooth = true;
    smoothFactor = 0.5f;
    noPos = false;
    orientation = 0;
  }
  AnimApplyBuffer(const AnimApplyBuffer& src) {
    anim = src.anim;
    frameNum = src.frameNum;
    entryFrame = src.entryFrame;
    snapshotTime_ms = src.snapshotTime_ms;
    smooth = src.smooth;
    smoothFactor = src.smoothFactor;
    kickForce = src.kickForce;
    noPos = src.noPos;
    position = src.position;
    orientation = src.orientation;
    offsets = src.offsets;
  }
  AnimApplyBuffer& operator=(const AnimApplyBuffer& src) = default;
  Animation* anim;
  int frameNum;
  int entryFrame = 0;  // the blend from the previous pose starts here (Animation::Apply)
  unsigned long snapshotTime_ms;
  bool smooth;
  float smoothFactor;
  float kickForce = 1.f;  // 2027.56: > 1 a full swing (ApplyKickShape)
  bool noPos;
  Vector3 position;
  radian orientation;
  std::map<std::string, BiasedOffset> offsets;
};

struct TemporalHumanoidNode {
  boost::intrusive_ptr<Node> actualNode;
  Vector3 cachedPosition;
  Quaternion cachedOrientation;
  TemporalSmoother<Vector3> position;
  TemporalSmoother<Quaternion> orientation;
};

struct SpatialState {
  Vector3 position;
  radian angle;
  Vector3 directionVec;  // for efficiency, vector version of angle
  e_Velocity enumVelocity;
  float floatVelocity;  // for efficiency, float version

  Vector3 actualMovement;
  Vector3 physicsMovement;  // ignores effects like positionoffset
  Vector3 animMovement;
  Vector3 movement;  // one of the above (default)
  Vector3 actionSmuggleMovement;
  Vector3 movementSmuggleMovement;
  Vector3 positionOffsetMovement;

  radian bodyAngle;
  Vector3 bodyDirectionVec;  // for efficiency, vector version of bodyAngle
  radian relBodyAngleNonquantized;
  radian relBodyAngle;
  Vector3 relBodyDirectionVec;  // for efficiency, vector version of relBodyAngle
  Vector3 relBodyDirectionVecNonquantized;
  e_Foot foot;
};

static const Vector3 emptyVec(0);

namespace ufg {
struct DonorVisualRig;
}

class HumanoidBase {
public:
  HumanoidBase(PlayerBase* player, Match* match, boost::intrusive_ptr<Node> humanoidSourceNode,
               boost::intrusive_ptr<Node> fullbodySourceNode,
               std::map<Vector3, Vector3>& colorCoords,
               std::shared_ptr<AnimCollection> animCollection,
               boost::intrusive_ptr<Node> fullbodyTargetNode,
               boost::intrusive_ptr<Resource<Surface>> kit, int bodyUpdatePhaseOffset);
  virtual ~HumanoidBase();

  void PrepareFullbodyModel(std::map<Vector3, Vector3>& colorCoords);
  // 2027.20: where the visible body draws a skeleton point (the mesh is the skeleton scaled by
  // the player's height around his position) - for things held in the hand, like the card.
  Vector3 VisiblePoint(const Vector3& skeletonPoint) const {
    return fullbodyOffset + (skeletonPoint - fullbodyOffset) * zMultiplier;
  }
  float GetHeightScale() const { return zMultiplier; }
  // 2027.49: where the drawn head is (the hair sits on this point) - for the name over it. The
  // humanoid node is not where the body is drawn during set-piece poses (penalty run-up stance).
  Vector3 GetVisibleHeadPosition() const {
    if (joints.size() > 2) return joints[2].position * zMultiplier + fullbodyOffset;
    return humanoidNode->GetPosition() + Vector3(0, 0, 1.7f);
  }
  // 2027.28: where the drawn hand is (side 0 left, 1 right): the mean of the model's own hand
  // vertices, skinned with the palette the body is drawn with. Donor models (the referee too)
  // skin their arms about their own pivots, so the skeleton's "elbow + forearm" point - used
  // for the card before - sat near the armpit. False until the first skinned frame.
  bool VisibleHand(int side, Vector3& out) const {
    if (side < 0 || side > 1 || !visibleHandValid[side])
      return false;
    out = visibleHand[side];
    return true;
  }
  void UpdateFullbodyNodes();
  // 2027.31: render-only - the drawn body moved out of sight (result screen); the next Put
  // puts it back.
  void HideMobileBody() { fullbodyNode->SetPosition(Vector3(0, 0, -1000)); }
  // 2027.56: render-only - the drawn body stands at another place and looks along `ahead`.
  void ShowMobileBodyAt(const Vector3& place, const Vector3& ahead) {
    const Vector3 from = spatialState.bodyDirectionVec.Get2D().GetNormalized(Vector3(0, -1, 0));
    Quaternion turn;
    turn.SetAngleAxis(ahead.GetAngle2D() - from.GetAngle2D(), Vector3(0, 0, 1));
    fullbodyNode->SetPosition(place);
    fullbodyNode->SetRotation(turn);
    bodyTurned = true;
  }
  bool NeedsModelUpdate();
  void UpdateFullbodyModel(bool updateSrc = false);
  void PrepareMobileSkin(); // UFG_RENDER_SKIN
  void UpdateMobileSkin(); // UFG_RENDER_SKIN
  // 2027.30: this frame's drawn hands, recomputed right after Put (see mobile_skinning.cpp);
  // false where there is no mobile skin (desktop).
#ifdef __ANDROID__
  bool RefreshVisibleHands();
#else
  bool RefreshVisibleHands() { return false; }
#endif
  bool UsesMobileGpuSkin() const { return bool(mobileGpuPalette); } // UFG_RENDER_SKIN

  virtual void Process();
  void PreparePutBuffers(unsigned long snapshotTime_ms);
  void FetchPutBuffers(unsigned long putTime_ms);
  void Put();
  // Separate, reversible render pose; never Process() while a match is paused.
  // mode 3 (2027.7 trailer walk-out): wallTime_ms is the match time, slot = team*16+order.
  void PutMobileBreakPresentation(int mode,unsigned long wallTime_ms);
  // 2027.57: the drawn body takes a recorded pose; `origin` and `yaw` lay the track on the pitch.
  void PutFilmPose(const ufg::film::Pose& pose, const Vector3& origin, float yaw);

  virtual void CalculateGeomOffsets();
  // 2027.60: an arm against the opponent, the turn to the ball, a shorter stride: they came and went
  // from one picture to the next; now they grow and fade.
  void EaseGeomOffsets();
  void SetOffset(const std::string& nodeName, float bias, const Quaternion& orientation,
                 bool isRelative = false);

  inline int GetFrameNum() { return currentAnim->frameNum; }
  inline int GetFrameCount() { return currentAnim->anim->GetFrameCount(); }

  inline Vector3 GetPosition() const { return spatialState.position; }
  inline Vector3 GetDirectionVec() const { return spatialState.directionVec; }
  inline Vector3 GetBodyDirectionVec() const { return spatialState.bodyDirectionVec; }
  inline radian GetAngle() const { return spatialState.angle; }
  inline radian GetRelBodyAngle() const { return spatialState.relBodyAngle; }
  inline e_Velocity GetEnumVelocity() const { return spatialState.enumVelocity; }
  inline e_FunctionType GetCurrentFunctionType() const { return currentAnim->functionType; }
  inline e_FunctionType GetPreviousFunctionType() const { return previousAnim->functionType; }
  inline Vector3 GetMovement() const { return spatialState.movement; }

  Vector3 GetGeomPosition() { return humanoidNode->GetPosition(); }

  int GetIdleMovementAnimID();
  void ResetPosition(const Vector3& newPos, const Vector3& focusPos);
  // 2027.53: the clip now playing ends on the next tick, so the next command starts at once.
  void EndCurrentAnim();
  void OffsetPosition(const Vector3& offset);
  void TripMe(const Vector3& tripVector, int tripType);

  boost::intrusive_ptr<Node> GetHumanoidNode() { return humanoidNode; }
  boost::intrusive_ptr<Node> GetFullbodyNode() { return fullbodyNode; }

  virtual float GetDecayingPositionOffsetLength() const {
    return decayingPositionOffset.GetLength();
  }
  virtual float GetDecayingDifficultyFactor() const { return decayingDifficultyFactor; }

  const Anim* GetCurrentAnim() { return currentAnim; }
  const Anim* GetPreviousAnim() { return previousAnim; }

  const NodeMap& GetNodeMap() { return nodeMap; }

  void Hide() {
    fullbodyNode->SetPosition(Vector3(1000, 1000, -1000));
    hairStyle->SetPosition(Vector3(1000, 1000, -1000));
  }  // hax ;)

  void SetKit(boost::intrusive_ptr<Resource<Surface>> newKit);

  virtual void ResetSituation(const Vector3& focusPos);

protected:
  // UFG_BREAK_RENDER_FIELDS_BEGIN
  int breakRenderMode=0;
  unsigned long breakRenderStarted_ms=0;
  Vector3 breakRenderOrigin;
  Animation* breakWalk=nullptr;
  Animation* breakIdle=nullptr;
  struct BreakRenderNode {boost::intrusive_ptr<Node> node;Vector3 position;Quaternion rotation;};
  std::vector<BreakRenderNode> breakRenderSaved;
  // UFG_BREAK_RENDER_FIELDS_END
  bool _HighOrBouncyBall() const;
  void _KeepBestDirectionAnims(
      DataSet& dataset, const PlayerCommand& command, bool strict = true, radian allowedAngle = 0,
      int allowedVelocitySteps = 0,
      int forcedQuadrantID = -1);  // ALERT: set sorting predicates before calling this function.
                                   // strict kinda overrules the allowedstuff
  void _KeepBestBodyDirectionAnims(
      DataSet& dataset, const PlayerCommand& command, bool strict = true,
      radian allowedAngle = 0);  // ALERT: set sorting predicates before calling this function.
                                 // strict kinda overrules the allowedstuff
  virtual bool SelectAnim(
      const PlayerCommand& command, e_InterruptAnim localInterruptAnim,
      bool preferPassAndShot = false);  // returns false on no applicable anim found
  void CalculatePredictedSituation(Vector3& predictedPos, radian& predictedAngle);
  Vector3 CalculateOutgoingMovement(const std::vector<Vector3>& positions) const;

  void CalculateSpatialState();         // realtime properties, based on 'physics'
  void CalculateFactualSpatialState();  // realtime properties, based on anim. usable at last frame
                                        // of anim. more riggid than above function

  void AddTripCommandToQueue(PlayerCommandQueue& commandQueue, const Vector3& tripVector,
                             int tripType);
  PlayerCommand GetTripCommand(const Vector3& tripVector, int tripType);
  PlayerCommand GetBasicMovementCommand(const Vector3& desiredDirection, float velocityFloat);

  void SetFootSimilarityPredicate(e_Foot desiredFoot) const;
  bool CompareFootSimilarity(int animIndex1, int animIndex2) const;
  void SetIncomingVelocitySimilarityPredicate(e_Velocity velocity) const;
  bool CompareIncomingVelocitySimilarity(int animIndex1, int animIndex2) const;
  void SetMovementSimilarityPredicate(const Vector3& relDesiredDirection,
                                      e_Velocity desiredVelocity) const;
  float GetMovementSimilarity(int animIndex, const Vector3& relDesiredDirection,
                              e_Velocity desiredVelocity, float corneringBias) const;
  bool CompareMovementSimilarity(int animIndex1, int animIndex2) const;
  bool CompareDirectionSimilarity(int animIndex1, int animIndex2) const;
  bool CompareOutgoingVelocitySimilarity(int animIndex1, int animIndex2) const;
  void SetIncomingBodyDirectionSimilarityPredicate(const Vector3& relIncomingBodyDirection) const;
  bool CompareIncomingBodyDirectionSimilarity(int animIndex1, int animIndex2) const;
  void SetBodyDirectionSimilarityPredicate(const Vector3& lookAt) const;
  bool CompareBodyDirectionSimilarity(int animIndex1, int animIndex2) const;
  void SetTripDirectionSimilarityPredicate(const Vector3& relDesiredTripDirection) const;
  bool CompareTripDirectionSimilarity(int animIndex1, int animIndex2) const;
  void SetBallDirectionSimilarityPredicate(const Vector3& relDesiredBallDirection) const;
  bool CompareBallDirectionSimilarity(int animIndex1, int animIndex2) const;
  bool CompareBaseanimSimilarity(int animIndex1, int animIndex2) const;
  bool CompareCatchOrDeflect(int animIndex1, int animIndex2) const;
  void SetNumericVariableSimilarityPredicate(const std::string& varName, float desiredValue) const;
  bool CompareNumericVariable(int animIndex1, int animIndex2) const;

  Vector3 CalculatePhysicsVector(Animation* anim, bool useDesiredMovement,
                                 const Vector3& desiredMovement, bool useDesiredBodyDirection,
                                 const Vector3& desiredBodyDirectionRel,
                                 std::vector<Vector3>& positions_ret,
                                 radian& rotationOffset_ret) const;
  Vector3 CalculatePhysicsVector_disabled(Animation* anim, const Vector3& desiredMovement,
                                          std::vector<Vector3>& positions_ret) const;

  Vector3 ForceIntoAllowedBodyDirectionVec(const Vector3& src) const;
  radian ForceIntoAllowedBodyDirectionAngle(
      radian angle) const;  // for making small differences irrelevant while sorting
  Vector3 ForceIntoPreferredDirectionVec(const Vector3& src) const;
  radian ForceIntoPreferredDirectionAngle(radian angle) const;

  boost::intrusive_ptr<Node> fullbodyNode;
  bool bodyTurned = false;  // ShowMobileBodyAt turned it
  std::vector<FloatArray> uniqueFullbodyMesh;
  std::vector<std::vector<WeightedVertex>> weightedVerticesVec;  // < subgeoms < vertices > >
  unsigned int fullbodySubgeomCount;
  std::vector<int*> uniqueIndicesVec;
  std::vector<Joint> joints;
  std::vector<SkinRotation> skinRotations;
  std::vector<std::vector<ufg::SkinInfluence>> mobileSkinCache; // UFG_RENDER_SKIN
  // 2027.28: the hand vertices (part, influence index) per side, and the skinned hand centre.
#ifdef __ANDROID__
  const ufg::DonorVisualRig* BuildMobilePalette(std::array<ufg::SkinAffine, 32>& palette);
  void ComputeVisibleHands(const std::array<ufg::SkinAffine, 32>& palette);
#endif
  std::vector<std::pair<int, int>> handVertices[2];
  bool handVerticesReady = false;
  Vector3 visibleHand[2];
  bool visibleHandValid[2] = {false, false};
  float turfLift = 0.f;  // 2027.28: visual lift that keeps a low body out of the turf
  int ankleJoints[2] = {-2, -2};
  std::shared_ptr<ufg::MobileSkinPalette> mobileGpuPalette; // UFG_RENDER_SKIN
  Vector3 fullbodyOffset;
  boost::intrusive_ptr<Node> fullbodyTargetNode;

  boost::intrusive_ptr<Node> humanoidNode;
  std::shared_ptr<Scene3D> scene3D;

  boost::intrusive_ptr<Geometry> hairStyle;

  std::string kitDiffuseTextureIdentString;
  bool donorBody = false;
  float donorBootSoleTiltRad = 0.239f;

  Match* match;
  PlayerBase* player;

  std::shared_ptr<AnimCollection> anims;
  NodeMap nodeMap;

  AnimApplyBuffer animApplyBuffer;

  AnimApplyBuffer buf_animApplyBuffer;

  std::vector<TemporalHumanoidNode> buf_TemporalHumanoidNodes;

  bool buf_LowDetailMode;
  int buf_bodyUpdatePhase;
  int buf_bodyUpdatePhaseOffset;

  AnimApplyBuffer fetchedbuf_animApplyBuffer;

  unsigned long fetchedbuf_previousSnapshotTime_ms;
  bool hasRenderSnapshot=false; // UFG_RENDER_SNAPSHOT

  // UFG pose crossfade (render-only): the way from the last shown pose into a newly selected clip;
  // 2027.60 with the swing the limbs have (posecarry.hpp).
  void ApplyPoseCrossfade();
  void StartClip();
  std::vector<Quaternion> fadeLastRotation;
  std::vector<Vector3> fadeLastPosition, fadeSpin, fadeMove;
  std::vector<Vector3> clipSpin, clipMove;  // how fast the clip chosen last begins
  const Animation* appliedAnim = nullptr;
  int appliedFrame = 0;
  std::vector<ufg::PoseCarry> fadeCarry;
  float fadeRate = 25.f;
  const Animation* fadeAnim = nullptr;
  int fadeFrame = -1;
  unsigned long fadeStart_ms = 0, fadePrevious_ms = 0;
  bool fadeActive = false, fadeHasLast = false;
  std::vector<Vector3> poseTurn;  // UFG_FOOT_METRICS only
  unsigned long poseSince_ms = 1000;
  float posePace = 0.f;

  // UFG body lean (render-only): he leans into acceleration and turns.
  void ApplyBodyLean();
  boost::intrusive_ptr<Node> leanTrunk, leanBody;
  float leanPitch = 0.f, leanRoll = 0.f;
  Vector3 leanForward = Vector3(1, 0, 0);
  Vector3 leanPrevPos, leanVel, leanPrevVel, leanAcc;
  unsigned long leanPrevious_ms = 0;
  bool leanHasPrev = false;

  // UFG kick shaping (render-only): backswing, strike and follow-through for shots and
  // passes, trunk and arm counter-balance (no motion capture available).
  void ApplyKickShape();
  boost::intrusive_ptr<Node> kickNodes[9];  // l/r thigh, l/r knee, l/r shoulder, middle, l/r ankle
  const Animation* kickAnim = nullptr;
  int kickSide = -1;  // 0 left foot, 1 right foot, -1 undecided

  // UFG body life (render-only): runners bend their elbows, idle players breathe and shift
  // their weight. The engine skeleton has 13 joints and the clips keep arms nearly straight,
  // which read as "robotic" on the phone.
  void ApplyBodyLife();
  boost::intrusive_ptr<Node> lifeNodes[6];  // middle, l/r shoulder, l/r elbow, neck
  float lifeElbowFlex[2] = {0.f, 0.f};
  float lifeIdle = 0.f;
  unsigned long lifePrevious_ms = 0;

  // UFG head tracking (render-only): he looks up to a high ball.
  void ApplyHeadLook();
  boost::intrusive_ptr<Node> lookNeck;
  float lookUp = 0.f;
  unsigned long lookPrevious_ms = 0;

  // 2027.30 keeper hand IK (render-only): around the touch of a save clip the saving hand(s)
  // reach the real ball instead of the point the clip expected it at.
  void ApplyKeeperHandIK();
  boost::intrusive_ptr<Node> handIkNodes[2][2];  // [left/right][shoulder, elbow]
  const Animation* handIkAnim = nullptr;
  int handIkTouch = -1;
  bool handIkMeasured = false;
  bool handIkUse[2] = {false, false};
  Vector3 handIkBallAnim;  // ball at the touch, in the clip's own space
  Vector3 handIkOffset;
  unsigned long handIkPrevious_ms = 0;

  // UFG foot IK (render-only): pins planted feet, see footik.hpp.
  void ApplyFootIK();
  ufg::footik::FootLock footLocks[2];
  unsigned long slideSpray_ms = 0;
  void SplashFrom(const Vector3& place, float least);  // 2027.60: a wet pitch (wetpitch.hpp)
  ufg::wet::Footing wetFooting;
  Vector3 wetMovement;
  boost::intrusive_ptr<Node> footIkNodes[2][3];  // [left/right][thigh, knee, ankle]
  Vector3 footIkDisplayedAnkle[2];
  unsigned long footIkPreviousTime_ms = 0;
  bool footIkHasTime = false;
  const Animation* footIkAnim = nullptr;
  bool footIkAnimAllowed = true;
  // UFG strike IK (render-only, 2027.12): the kicking foot meets the ball at the touch frame.
  void ApplyStrikeIK();
  static void CountAnimUsage(const Animation* anim);  // UFG_ANIM_USAGE=1 report
  const Animation* strikeAnim = nullptr;
  int strikeSide = -1, strikeTouch = -1, strikeLastFrame = -1;
  Vector3 strikeBallAnim;  // ball at the touch, in the clip's own space
  Vector3 strikeOffset;    // smoothed correction (the future ball position firms up late)
  unsigned long strikePrevious_ms = 0;
  Vector3 strikeApplied;   // last applied ankle shift (metric)
  bool strikeMeasured = false;
  Animation *goalRenderIdle=nullptr,*goalRenderWalk=nullptr,*goalRenderRun=nullptr;

  bool fetchedbuf_LowDetailMode;
  int fetchedbuf_bodyUpdatePhase;
  int fetchedbuf_bodyUpdatePhaseOffset;

  std::map<std::string, BiasedOffset> offsets, shownOffsets;

  Anim* currentAnim;
  Anim* previousAnim;

  // position/rotation offsets at the start of currentAnim
  Vector3 startPos;
  radian startAngle;

  // position/rotation offsets at the end of currentAnim
  Vector3 nextStartPos;
  radian nextStartAngle;

  // realtime info
  SpatialState spatialState;

  Vector3 previousPosition2D;
  int playedFrames = 1;  // of the clip in this tick (2: a fast turn, humanoid.cpp TurnTempo)

  e_InterruptAnim interruptAnim;
  int reQueueDelayFrames;
  int tripType;
  Vector3 tripDirection;

  Vector3 decayingPositionOffset;
  float decayingDifficultyFactor;

  // for comparing dataset entries (needed by std::list::sort)
  mutable e_Foot predicate_DesiredFoot;
  mutable e_Velocity predicate_IncomingVelocity;
  mutable Vector3 predicate_RelDesiredDirection;
  mutable Vector3 predicate_DesiredDirection;
  mutable float predicate_CorneringBias;
  mutable e_Velocity predicate_DesiredVelocity;
  mutable Vector3 predicate_RelIncomingBodyDirection;
  mutable Vector3 predicate_LookAt;
  mutable Vector3 predicate_RelDesiredTripDirection;
  mutable Vector3 predicate_RelDesiredBallDirection;
  mutable std::string predicate_NumericVariableName;
  mutable float predicate_NumericVariableValue;

  const MentalImage* currentMentalImage;

  float _cache_AgilityFactor;
  float _cache_AccelerationFactor;

  float zMultiplier;

  std::vector<Vector3> allowedBodyDirVecs;
  std::vector<radian> allowedBodyDirAngles;
  std::vector<Vector3> preferredDirectionVecs;
  std::vector<radian> preferredDirectionAngles;

  MovementHistory movementHistory;
};

#endif
