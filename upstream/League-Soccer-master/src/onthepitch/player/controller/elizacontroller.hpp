// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_FOOTBALL_ONTHEPITCH_ELIZACONTROLLER
#define _HPP_FOOTBALL_ONTHEPITCH_ELIZACONTROLLER

#include "../../../gamedefines.hpp"
#include "playercontroller.hpp"
#include "../../mobileadaptation.hpp"

struct Prerequisites;
class Strategy;
class MentalImage;
class Team;
class Player;

struct PreRating {  // for optimization: first calculate everything but passrating, since that one
                    // is slow to calculate. cull results before rating pass freedom

  int candidateID;

  float offenseRating;    // how close to goal are we?
  float distanceRating;   // how far away from possession player are we?
  float movementRating;   // prefer continuing in our currect direction
  float formationRating;  // prefer movement to our formation position
  float offsideRating;    // 0 == offside, 1 == not offside

  float totalRating;
};

bool PreRatingSortFunc(const PreRating& a, const PreRating& b);
bool SortPlayersDeepestFirst(Player* a, Player* b);

class ElizaController : public PlayerController {
public:
  ElizaController(Match* match);
  virtual ~ElizaController();

  virtual void RequestCommand(PlayerCommandQueue& commandQueue);
  virtual void Process();
  virtual Vector3 GetDirection();
  virtual float GetFloatVelocity();

  void LoadStrategies();

  float GetLazyVelocity(float desiredVelocityFloat);
  Vector3 GetSupportPosition(const MentalImage* mentalImage, const Vector3& basePosition);
  Vector3 GetSupportPosition_ForceField(const MentalImage* mentalImage, const Vector3& basePosition,
                                        bool makeRun = false);

  virtual void Reset();

protected:
  ufg::MobileTacticCache mobileTactics;
  bool mobileTacticsEnabled=false,mobileTacticRefresh=false;
  int mobileTacticPossession=-1,mobileTacticRole=-1;
  void _UpdateMobileTactics();
  void _RequestTacticInput(Strategy* strategy,Vector3& direction,float& velocity);
  Vector3 mobileHelperVelocity;
  int mobileHelperCarrier=-1;
  unsigned long mobileHelperTime=0;
  Player* _MobileHelperCarrier();
  // 2027.60 pressing (pressingsystem.hpp): the run of the man who closes the ball down and of the
  // second man. False when he has no such job, or the ball is loose and he may go for it.
  bool _PressCommand(PlayerCommandQueue& commandQueue);
  void GetOnTheBallCommands(std::vector<PlayerCommand>& commandQueue, Vector3& rawInputDirection,
                            float& rawInputVelocity);

  void _AddPass(std::vector<PlayerCommand>& commandQueue, Player* target, e_FunctionType passType);
  void _AddPanicPass(std::vector<PlayerCommand>& commandQueue);
  float _GetPassingOdds(Player* targetPlayer, e_FunctionType passType,
                        const std::vector<PlayerImage>& opponentPlayerImages,
                        float ballVelocityMultiplier = 1.0f);
  float _GetPassingOdds(const Vector3& target, e_FunctionType passType,
                        const std::vector<PlayerImage>& opponentPlayerImages,
                        float ballVelocityMultiplier = 1.0f);
  void _AddCelebration(std::vector<PlayerCommand>& commandQueue);

  Strategy* defenseStrategy;
  Strategy* midfieldStrategy;
  Strategy* offenseStrategy;
  Strategy* goalieStrategy;

  Vector3 lastDesiredDirection;
  float lastDesiredVelocity;
};

#endif
