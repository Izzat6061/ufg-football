// UFG_MODIFIED_NOTICE: Checks of the 2027.55 gameplay for UFG Football Android, 2026-12-22.
#include <gtest/gtest.h>
#include <iterator>
#include <sstream>
#include <fstream>

#include "onthepitch/cpuprofile.hpp"
#include "onthepitch/keeperthrow.hpp"
#include "onthepitch/mobileactionflags.hpp"
#include "onthepitch/mobilecrowd.hpp"
#include "onthepitch/mobiledribble.hpp"
#include "onthepitch/player/humanoid/playeridle.hpp"
#include "onthepitch/strike.hpp"

using namespace ufg;

TEST(CpuLevels, EveryLevelIsStrongerThanTheOneBelow) {
  for (int i = 1; i < 5; ++i) {
    const CpuProfile low = CpuProfileFor((i - 1) * .25f), high = CpuProfileFor(i * .25f);
    EXPECT_GT(high.ability, low.ability + .05f) << i;
    EXPECT_LT(high.reaction_ms, low.reaction_ms) << i;
    EXPECT_GT(high.hunt, low.hunt) << i;
    EXPECT_GT(high.drive, low.drive) << i;
    EXPECT_LT(high.patience_s, low.patience_s) << i;
    EXPECT_GT(high.composure, low.composure) << i;
    EXPECT_GT(high.tackle, low.tackle) << i;
    EXPECT_GE(high.boxRunners, low.boxRunners) << i;
  }
  EXPECT_GE(CpuProfileFor(0.f).boxRunners, 1);  // even the beginner attacks
}

TEST(CpuLevels, OutOfRangeLevelsAreSafe) {
  EXPECT_FLOAT_EQ(CpuProfileFor(-3.f).ability, CpuProfileFor(0.f).ability);
  EXPECT_FLOAT_EQ(CpuProfileFor(7.f).ability, CpuProfileFor(1.f).ability);
  EXPECT_FLOAT_EQ(CpuProfileFor(NAN).ability, CpuProfileFor(.5f).ability);
}

TEST(CpuLevels, KeepingTheBallTooLongForcesTheAttack) {
  EXPECT_FLOAT_EQ(AttackUrgency(0.f, 6.f, 80.f), 0.f);
  EXPECT_FLOAT_EQ(AttackUrgency(6.f, 6.f, 80.f), 1.f);
  EXPECT_GT(AttackUrgency(0.f, 6.f, 15.f), .6f);
  EXPECT_GT(ForwardPassBonus(20.f, 1.f, 0.f), ForwardPassBonus(5.f, 1.f, 0.f));
  EXPECT_LT(ForwardPassBonus(-15.f, 1.f, 1.f), ForwardPassBonus(-15.f, 1.f, 0.f));
  EXPECT_LT(ForwardPassBonus(-15.f, 1.f, 0.f), 0.f);
}

TEST(CpuLevels, BetterFinishersMissLess) {
  EXPECT_LT(ShotSpread(.9f, 1.f, 18.f, 5.f), ShotSpread(.5f, 1.f, 18.f, 5.f));
  EXPECT_LT(ShotSpread(.8f, 1.f, 18.f, 5.f), ShotSpread(.8f, .2f, 18.f, 5.f));
  EXPECT_LT(ShotSpread(.8f, 1.f, 10.f, 5.f), ShotSpread(.8f, 1.f, 28.f, 5.f));
  EXPECT_LT(ShotSpread(.8f, 1.f, 18.f, 5.f), ShotSpread(.8f, 1.f, 18.f, .5f));
}

TEST(Shot, TheHoldOfTheButtonDecidesPaceAndHeight) {
  StrikeInput in;
  Strike last;
  for (int i = 0; i <= 10; ++i) {
    in.hold = i * .1f;
    const Strike s = PlanStrike(in);
    if (i) {
      EXPECT_GT(s.speed, last.speed);
      EXPECT_GT(s.z, last.z);
    }
    last = s;
  }
  in.hold = 0.f;
  EXPECT_LT(PlanStrike(in).z, .5f);        // a tap goes along the ground
  EXPECT_LT(PlanStrike(in).speed, 26.f);
  in.hold = 1.f;
  EXPECT_GT(PlanStrike(in).speed, 32.f);   // about 120 km/h and more
  EXPECT_LT(PlanStrike(in).speed, 37.f);
}

TEST(Shot, GoesWhereTheThumbAimsPlusTheErrorOfThePlayer) {
  StrikeInput in;
  in.aimY = 2.9f;
  EXPECT_FLOAT_EQ(PlanStrike(in).y, 2.9f);
  in.errorY = 1.f;
  in.finishing = .95f;
  const float star = PlanStrike(in).y;
  in.finishing = .4f;
  EXPECT_GT(PlanStrike(in).y, star);
  in.finesse = true;
  EXPECT_LT(StrikeSpread(in), [&] { auto hard = in; hard.finesse = false; return StrikeSpread(hard); }());
  in.pressure = 1.f;
  const float pressed = StrikeSpread(in);
  in.pressure = 0.f;
  EXPECT_LT(StrikeSpread(in), pressed);
}

// 2027.62 "all shots fly the same, like cannons, in one direction".
TEST(Shot, NoTwoShotsAreAlike) {
  CornerInput c;
  c.keeper = true;
  int left = 0, right = 0;
  float low = 9.f, high = 0.f;
  for (unsigned seed = 1; seed <= 400; ++seed) {
    c.seed = seed;
    const float y = AimOnGoalLine(c);
    (y < 0 ? left : right)++;
    low = std::min(low, std::fabs(y));
    high = std::max(high, std::fabs(y));
    EXPECT_FLOAT_EQ(AimOnGoalLine(c), y);  // one kick, one corner
    EXPECT_LT(std::fabs(y), c.half);
  }
  EXPECT_GT(left, 120);
  EXPECT_GT(right, 120);
  EXPECT_GT(high - low, .5f);
  c.stick = .9f;  // the thumb decides
  EXPECT_GT(AimOnGoalLine(c), 2.6f);
  c.stick = -.9f;
  EXPECT_LT(AimOnGoalLine(c), -2.6f);
  c.stick = 0.f;
  c.settled = 1;
  EXPECT_GT(AimOnGoalLine(c), 0.f);
  // a keeper who has left one side open is punished more often than not
  c.settled = 0;
  c.keeperY = 1.6f;
  int open = 0;
  for (unsigned seed = 1; seed <= 400; ++seed) {
    c.seed = seed;
    open += AimOnGoalLine(c) < 0;
  }
  EXPECT_GT(open, 280);
}

TEST(Shot, ATapIsPlacedAndAFullGaugeIsDriven) {
  StrikeInput in;
  in.distance = 12.f;
  in.hold = 0.f;
  const Strike tap = PlanStrike(in);
  in.hold = 1.f;
  const Strike full = PlanStrike(in);
  EXPECT_LT(tap.speed * 3.6f, 80.f);
  EXPECT_GT(full.speed * 3.6f, 110.f);
  EXPECT_GT(std::fabs(tap.curl), std::fabs(full.curl));
  in.pace = 1.f;
  const float quick = PlanStrike(in).speed;
  in.pace = -1.f;
  EXPECT_GT(quick, PlanStrike(in).speed);
}

TEST(Shot, NeverAimsBelowTheGrass) {
  StrikeInput in;
  in.hold = 0.f;
  in.errorZ = -5.f;
  in.distance = 40.f;
  EXPECT_GE(PlanStrike(in).z, .13f);
}

TEST(Shot, HoldAndPowerAreInverse) {
  for (float hold : {0.f, .2f, .5f, .8f, 1.f})
    EXPECT_NEAR(HoldFromPower(.62f + .36f * std::pow(hold, .52f)), hold, .01f);
}

TEST(Goalkeeper, SavesOnlyWhatTheGloveCanTouch) {
  EXPECT_TRUE(GloveReaches(.2f, .1f));
  EXPECT_FALSE(GloveReaches(.8f, 0.f));
  EXPECT_FALSE(GloveReaches(0.f, .6f));
  EXPECT_LT(DiveMiss(.1f, .1f), 1.f);
  EXPECT_GT(DiveMiss(.6f, .1f), 1.f);
}

TEST(Goalkeeper, IsHumanInReactionAndPush) {
  for (unsigned long shot = 0; shot < 60000; shot += 370) {
    const auto quick = KeeperReaction_ms(1.f, shot), slow = KeeperReaction_ms(0.f, shot);
    EXPECT_GE(quick, 165u);
    EXPECT_LE(slow, 465u);
    EXPECT_LE(quick, slow);
    EXPECT_EQ(quick, KeeperReaction_ms(1.f, shot));  // one shot, one reaction
  }
  EXPECT_LE(DivePush(5.f, 1.f), .5f);
  EXPECT_GT(DivePush(.3f, 1.f), DivePush(.3f, 0.f));
}

TEST(Dribbling, TheThumbTurnsFasterThanTheComputer) {
  EXPECT_FLOAT_EQ(TurnTempo(.2f, true, 1.f), 0.f);  // running straight is as recorded
  EXPECT_NEAR(TurnTempo(2.f, true, 0.f), .6f, 1e-4f);
  EXPECT_LT(TurnTempo(2.f, false, 1.f), TurnTempo(2.f, true, 0.f));
  EXPECT_LT(TurnTempo(2.f, false, 0.f), TurnTempo(2.f, false, 1.f));
  EXPECT_FLOAT_EQ(TurnTempo(-2.f, true, 0.f), TurnTempo(2.f, true, 0.f));
}

TEST(Dribbling, SkillBodyAndLevelDecideTheDuel) {
  BallDuel d;
  const float base = KeepsBall(d);
  EXPECT_GT(base, .5f);  // an equal opponent takes it less often than not
  auto with = [&](auto change) { BallDuel x = d; change(x); return KeepsBall(x); };
  EXPECT_GT(with([](BallDuel& x) { x.dribble = .95f; }), base);
  EXPECT_LT(with([](BallDuel& x) { x.tackle = .95f; }), base);
  EXPECT_GT(with([](BallDuel& x) { x.bodyBetween = true; }), base);
  EXPECT_GT(with([](BallDuel& x) { x.freshWin = true; }), base);
  EXPECT_LT(with([](BallDuel& x) { x.sprinting = true; }), base);
  EXPECT_LT(with([](BallDuel& x) { x.level = CpuProfileFor(1.f).tackle; }),
            with([](BallDuel& x) { x.level = CpuProfileFor(0.f).tackle; }));
  EXPECT_GT(BeatenMs(CpuProfileFor(0.f).tackle), BeatenMs(CpuProfileFor(1.f).tackle));
}

TEST(IdleLife, BreathesAndNeverJumps) {
  for (unsigned seed : {1u, 7u, 304u, 9001u})
    for (float warm : {0.f, 1.f}) {
      IdlePose last = SampleIdle(seed, 100.0, .4f, warm);
      float low = 9.f, high = -9.f;
      for (int i = 1; i <= 100 * 30; ++i) {
        const IdlePose p = SampleIdle(seed, 100.0 + i * .01, .4f, warm);
        EXPECT_LT(std::fabs(p.headYaw - last.headYaw), .06f);
        EXPECT_LT(std::fabs(p.hip - last.hip), .003f);
        EXPECT_LT(std::fabs(p.trunkPitch - last.trunkPitch), .01f);
        EXPECT_LT(std::fabs(p.headYaw), .8f);
        EXPECT_LT(std::fabs(p.hip), .07f);
        low = std::min(low, p.shrug);
        high = std::max(high, p.shrug);
        last = p;
      }
      EXPECT_GT(high - low, .015f);  // the shoulders rise and fall
    }
}

TEST(IdleLife, PlayersDoNotMoveInStep) {
  float apart = 0.f;
  for (int i = 0; i < 200; ++i)
    apart = std::max(apart, std::fabs(SampleIdle(5, i * .1, 0, 1).hip - SampleIdle(6, i * .1, 0, 1).hip));
  EXPECT_GT(apart, .03f);
}

TEST(Supporters, FanClubsStandBehindTheGoalsAndOppositeTheCamera) {
  EXPECT_EQ(FanSector(-70.f, 0.f, 3.f), -1);
  EXPECT_EQ(FanSector(70.f, 0.f, 3.f), 1);
  EXPECT_EQ(FanSector(-20.f, 50.f, 3.f), -1);
  EXPECT_EQ(FanSector(20.f, 50.f, 3.f), 1);
  EXPECT_EQ(FanSector(0.f, 50.f, 3.f), 0);
  EXPECT_EQ(FanSector(70.f, 0.f, 12.f), 0);
}

TEST(Supporters, NationsShowTheirOwnFlagAndClubsTheirCrest) {
  const auto nation = BadgeForLogo("databases/default/images_teams/nations/uzb.png");
  EXPECT_TRUE(nation.nation);
  EXPECT_EQ(nation.path, "databases/default/images_teams/nations/flags/uzb.png");
  const auto club = BadgeForLogo("databases/default/images_teams/ufg15/RMA.png");
  EXPECT_FALSE(club.nation);
  EXPECT_EQ(club.path, "databases/default/images_teams/ufg15/RMA.png");
}

// The table of the clips in simple.vert (written by tools/crowd/make_supporters.py) fits the pictures
// with the poses: 16 poses of 60 texels a row, below 32 rows of weights.
TEST(Supporters, TheShaderKnowsEveryRecordedMove) {
  const std::string media = std::string(UFG_FILM_DIR) + "/../";
  std::ifstream file(media + "shaders/simple.vert");
  if (!file)
    GTEST_SKIP() << "no assets";
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  const auto table = [&](const std::string& name) {
    std::vector<int> out;
    const size_t at = text.find("const int " + name + "[");
    if (at == std::string::npos)
      return out;
    const size_t open = text.find('(', at);
    std::stringstream list(text.substr(open + 1, text.find(')', open) - open - 1));
    for (std::string item; std::getline(list, item, ',');)
      out.push_back(std::stoi(item));
    return out;
  };
  const auto start = table("fanClipStart"), length = table("fanClipLength"),
             first = table("fanKindFirst"), count = table("fanKindCount");
  ASSERT_EQ(start.size(), length.size());
  ASSERT_EQ(first.size(), 5u);  // watch, applaud, arms up, joy, the pole of a flag
  ASSERT_EQ(count.size(), 5u);
  int poses = 0, clips = 0;
  for (size_t i = 0; i < start.size(); ++i) {
    EXPECT_EQ(start[i], poses);
    EXPECT_GE(length[i], 100);  // nothing repeats within a second
    poses += length[i];
  }
  for (size_t k = 0; k < 5; ++k) {
    EXPECT_EQ(first[k], clips);
    EXPECT_GE(count[k], k == 4 ? 1 : 2);  // two neighbours need not do the same
    clips += count[k];
  }
  EXPECT_EQ(clips, int(start.size()));
  for (const char* who : {"amir", "luka", "marcus"}) {
    std::ifstream png(media + "objects/crowd/crowd_vat_" + who + ".png", std::ios::binary);
    unsigned char head[24] = {};
    ASSERT_TRUE(png.read(reinterpret_cast<char*>(head), 24)) << who;
    const int width = head[18] * 256 + head[19], height = head[22] * 256 + head[23];
    EXPECT_EQ(width, 1024);
    EXPECT_EQ(height, 32 + (poses + 15) / 16);
  }
}

TEST(Supporters, StandOnTheStepAndLookAtThePitch) {
  for (int side : {-1, 1})
    for (int row = 0; row < 3; ++row)
      for (int c = 0; c < 8; ++c) {
        const FanPlace p = FanGroupPlace(side, row, c, 8);
        const float edge = kFirstRowSide + row * kRowDepth;
        EXPECT_GT(p.y, edge);
        EXPECT_LT(p.y, edge + kRowDepth);
        EXPECT_NEAR(p.z, kFirstFloor + row * kRowRise, 1e-4f);
        EXPECT_LT(std::fabs(p.yaw), .6f);  // the mesh looks at the pitch
      }
}

// ---- 2027.56 the cannon ("Пушка"): the shot button pulled to the side ----------------------------
TEST(Cannon, ChargeSurvivesTheWayThroughTheCommand) {
  for (int i = 0; i <= 10; ++i) {
    const float charge = i * .1f;
    EXPECT_NEAR(ChargeFromCannon(CannonPower(charge)), charge, 1e-4f);
    EXPECT_LE(CannonPower(charge), 1.f);
  }
  EXPECT_FLOAT_EQ(ChargeFromCannon(.3f), 0.f);  // an ordinary power is no charge
}

TEST(Cannon, HasItsOwnFlag) {
  for (unsigned other : {MobileThroughFlag, MobileClearFlag, MobileDrivenFlag, MobileLoftFlag, MobileSwipeShotFlag})
    EXPECT_EQ(MobilePowerShotFlag & other, 0u);
  EXPECT_NE(MobilePassFlags & MobilePowerShotFlag, 0u);  // released with the other modifiers
}

TEST(Cannon, IsHarderThanAnyOrdinaryShotOfTheSamePlayer) {
  for (float power : {.4f, .7f, .95f}) {
    StrikeInput in;
    in.shotPower = power;
    in.distance = 26.f;
    in.hold = 1.f;
    const float ordinary = PlanStrike(in).speed;
    in.cannon = true;
    const Strike full = PlanStrike(in);
    EXPECT_GT(full.speed, ordinary) << power;
    EXPECT_LT(full.speed * 3.6f, 145.f) << power;  // a man, not a machine
    in.hold = 0.f;                                 // a short flick is a cannon too
    EXPECT_GT(PlanStrike(in).speed * 3.6f, 105.f) << power;
    EXPECT_LT(PlanStrike(in).z, full.z) << power;
  }
}

TEST(Cannon, AFullGaugeStaysUnderTheBarWhenItIsStruckClean) {
  StrikeInput in;
  in.cannon = true;
  in.hold = 1.f;
  for (float distance : {8.f, 16.f, 25.f, 35.f}) {
    in.distance = distance;
    EXPECT_LT(PlanStrike(in).z, 2.44f - .11f) << distance;
    EXPECT_GT(PlanStrike(in).z, .2f) << distance;
  }
}

TEST(Cannon, IsNoSaferThanAPlacedBall) {
  StrikeInput in;
  in.errorY = in.errorZ = 1.f;
  in.distance = 32.f;
  in.finishing = in.shotPower = .8f;
  in.hold = .5f;
  const float placed = PlanStrike(in).y;
  in.cannon = true;
  EXPECT_GT(PlanStrike(in).y, placed);
  const float strong = PlanStrike(in).y;
  in.shotPower = .4f;  // who cannot strike a ball misses with it
  EXPECT_GT(PlanStrike(in).y, strong);
}

// 2027.60: the curled shot.
TEST(CurledShotTest, BendsTheWayTheFootTurnsItAndTheThumbAsks) {
  ufg::StrikeInput in;
  in.finesse = true;
  in.hold = .5f;
  in.distance = 20.f;
  in.finishing = .8f;
  const float inside = ufg::PlanStrike(in).curl;
  EXPECT_GT(inside, 45.f);  // right foot: to his left, seven turns a second and more
  EXPECT_LT(inside, 65.f);
  in.rightFoot = false;
  EXPECT_FLOAT_EQ(ufg::PlanStrike(in).curl, -inside);
  in.rightFoot = true;
  in.bend = -1.f;
  EXPECT_FLOAT_EQ(ufg::PlanStrike(in).curl, inside);
  EXPECT_FALSE(ufg::OutsideOfTheFoot(in));
  const float spread = ufg::StrikeSpread(in);
  in.bend = 1.f;  // to his right with the right foot: the outside of it
  EXPECT_TRUE(ufg::OutsideOfTheFoot(in));
  EXPECT_LT(ufg::PlanStrike(in).curl, -25.f);
  EXPECT_GT(ufg::PlanStrike(in).curl, -inside);
  EXPECT_GT(ufg::StrikeSpread(in), spread);
  in.bend = 0.f;
  in.curl = 1.f;
  EXPECT_GT(ufg::PlanStrike(in).curl, inside);
  in.curl = .6f;
  in.aimY = 2.8f;
  EXPECT_GT(ufg::PlanStrike(in).y, 2.9f);  // for the inside of the post
  EXPECT_LE(ufg::PlanStrike(in).y, 3.45f);
}

TEST(CurledShotTest, WeakFootIsSlowerAndLessSure) {
  ufg::StrikeInput in;
  in.hold = .6f;
  const float speed = ufg::PlanStrike(in).speed, spread = ufg::StrikeSpread(in);
  in.ownFoot = false;
  EXPECT_LT(ufg::PlanStrike(in).speed, speed);
  EXPECT_GT(ufg::PlanStrike(in).speed, speed * .9f);
  EXPECT_GT(ufg::StrikeSpread(in), spread * 1.2f);
}

TEST(CurledShotTest, KeeperReadsTheLineAtOnceAndTheBendLate) {
  using blunted::Vector3;
  const Vector3 now(0, 0, 0), soon(.27f, 0, 0), later(13.f, 1.5f, 1.f);
  const Vector3 good = ufg::KeeperReadsBend(now, soon, later, 1.f);
  const Vector3 slow = ufg::KeeperReadsBend(now, soon, later, 0.f);
  EXPECT_NEAR(good.coords[0], 13.f, 1e-4f);
  EXPECT_FLOAT_EQ(good.coords[2], 1.f);
  EXPECT_GT(good.coords[1], slow.coords[1]);
  EXPECT_LT(good.coords[1], 1.5f);
  EXPECT_GT(slow.coords[1], 0.f);
  // A straight ball and a slow one are where they are.
  EXPECT_FLOAT_EQ(ufg::KeeperReadsBend(now, soon, Vector3(13, 0, 1), 0.f).coords[1], 0.f);
  EXPECT_FLOAT_EQ(ufg::KeeperReadsBend(now, Vector3(.1f, 0, 0), later, 0.f).coords[1], 1.5f);
}
