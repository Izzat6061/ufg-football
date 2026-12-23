#ifndef _HPP_REFEREE
#define _HPP_REFEREE

#include <atomic>
#include <deque>

#include "../gamedefines.hpp"
#include "cardsequence.hpp"
#include "defines.hpp"
#include "pendingcautions.hpp"
#include "scene/objects/sound.hpp"
#include "scene/scene3d/scene3d.hpp"
#include "laws.hpp"

using namespace blunted;

class Match;

struct RefereeBuffer {
  bool active;
  e_SetPiece desiredSetPiece;
  signed int teamID;
  unsigned long stopTime;
  unsigned long prepareTime;
  unsigned long startTime;
  Vector3 restartPos;
  Player* taker;
  bool endPhase;
  bool indirect = false;   // 2027.60: a free kick nobody may score from straight
  bool whistled = false;   // a restart that is whistled for although it is no free kick
};

struct Foul {
  Player* foulPlayer;
  Player* foulVictim;
  int foulType;  // 0: nothing, 1: foul, 2: yellow, 3: red
  bool advantage;
  unsigned long foulTime;
  Vector3 foulPosition;
  bool hasBeenProcessed;
  bool promising = false;  // 2027.60: it stopped a promising attack
};

class Referee {
public:
  Referee(Match* match);
  virtual ~Referee();

  void Process();

  void PrepareSetPiece(e_SetPiece setPiece);

  const RefereeBuffer& GetBuffer() { return buffer; };

  // `whistle_ms`: from the teams taking their places to the whistle.
  void AlterSetPiecePrepareTime(unsigned long newTime_ms, unsigned long whistle_ms = 2000);

  void BallTouched();
  void TripNotice(Player* tripee, Player* tripper,
                  int tackleType);  // 1 == standing tackle resulting in little trip, 2 == standing
                                    // tackle resulting in fall, 3 == sliding tackle
  bool CheckFoul();

  Player* GetCurrentFoulPlayer() { return foul.foulPlayer; }
  int GetCurrentFoulType() { return foul.foulType; }
  // 2027.53: the card being shown (cardsequence.hpp). The simulation reads the sequence itself;
  // the renderer only the colour in the referee's hand (0 none, 1 yellow, 2 red).
  const ufg::CardSequence& GetCardSequence() const { return cards; }
  Player* GetCardOffender() { return cards.Active() ? cardOffender : nullptr; }
  bool CardShowPending() const { return cards.Active() || !cardJobs.empty(); }
  int GetCardInHand() const { return cardInHand.load(); }
  // 2027.60: may the ball that has just gone into the goal of team `conceding` count (laws.hpp)?
  ufg::laws::GoalCall JudgeGoal(int conceding) const;
  // The final whistle has gone and the score stands, although the result page is not up yet.
  bool IsResultFinal() const;
  // 2027.44: the assistant on this touchline (sign of his y) has his flag up for an offside.
  bool OffsideFlagRaised(float touchlineY) const;

protected:
  Match* match;

  std::shared_ptr<Scene3D> scene3D;

  RefereeBuffer buffer;

  int afterSetPieceRelaxTime_ms;  // throw-ins cause immediate new throw-ins, because ball is still
                                  // outside the lines at the moment of throwing ;)

  // 2027.60: one for each team; a ball that bounces off a defender leaves the attackers' alone.
  struct OffsideWatch {
    std::map<Player*, Vector3> players;  // player, position at time of touch
    float lineX = 0.f;                   // 2027.52: defenders' line at the last pass
    unsigned long pass_ms = 0;
  };
  OffsideWatch offside[2];
  ufg::laws::LiveRestart restart;
  std::map<Player*, int> foulCount;  // for repeated fouls
  Player* keeperHolding = nullptr;
  unsigned long keeperSince_ms = 0;
  int keeperCount = 0;
  void WatchKeeper();
  // Stops the play for a restart of `teamID` at `at`.
  void Stop(e_SetPiece restart, int teamID, const Vector3& at, unsigned long prepare_ms = 2000);
  bool IsPromisingAttack(Player* victim, Player* tripper) const;
  void CountFoul();

  Foul foul;
  PendingCautions<Player> pendingCautions;
  bool periodWhistle = false;  // 2027.31: the current stoppage is a half/full-time whistle
  int offsideFlagSide = 0;              // 2027.44: -1 / +1 touchline of the assistant flagging
  unsigned long offsideFlagUntil_ms = 0;

  static constexpr unsigned long kNever = ~0UL;
  unsigned long preparedStop_ms = kNever;  // stopTime of the stoppage already prepared / started
  unsigned long startedStop_ms = kNever;

  struct CardJob {
    Player* offender;
    bool red;
    bool secondYellow;
  };
  ufg::CardSequence cards;
  Player* cardOffender = nullptr;
  std::deque<CardJob> cardJobs;
  std::atomic<int> cardInHand{0};
  void QueueCard(Player* offender, bool red);
  void BookCard(const CardJob& job, unsigned long effectiveTime_ms, bool banner);
  void ProcessCards();

  void PreservePendingCaution();
  void IssuePendingCautions();

  // 2027.47 training drills (mobiletraining.hpp): no referee decisions; the drill director
  // restarts the exercise itself. Returns true when it handled this tick.
  bool ProcessTrainingDrill();
  void TrainingBuildShot(unsigned long now);
  void TrainingEnterPlacement();
  void TrainingResetExercise();
  void TrainingPublishRoster();
  int trainingPhase = 0;                  // ufg::training::Phase
  int trainingAfterFade = 0;              // phase to build when the screen is black
  unsigned long trainingPhaseStart = 0;
  unsigned long trainingShotTime = 0;
  unsigned long trainingResetAt = 0;
  bool trainingStarted = false;
  bool trainingPlayStarted = false;
  bool trainingKeeperTouched = false;
  bool trainingWallTouched = false;
  int trainingBuiltTaker = -1;            // taker id the current situation was built with
  Vector3 trainingSpot;

  boost::intrusive_ptr<Sound> whistle[4];  // 0: start pip, 1: stop, 2: half time, 3: full time
  void Blow(int which, const Vector3& at);  // 2027.52
};

#endif
