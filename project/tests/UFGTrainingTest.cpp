// UFG_MODIFIED_NOTICE: UFG Football 2027.47 training drill rules (onthepitch/mobiletraining.hpp).
// The free-kick spot, the wall, the swipe-shot flight and the shot outcome used by the training
// hub's free-kick / penalty loop, plus the shared state the Java overlay reads.
#include "onthepitch/mobiletraining.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace tr = ufg::training;

static void check(bool ok, const char* message) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}

constexpr float kHalfW = 55.f, kHalfH = 36.f, kGoalHalfWidth = 3.7f, kGoalHeight = 2.5f,
                kGravity = 9.81f;

// Flight of a swipe shot without air drag or spin: where it crosses the goal line.
static void Cross(const tr::SwipeShot& s, float x0, float y0, float z0, float goalX, float& y,
                  float& z) {
  const float t = (goalX - x0) / s.vx;
  y = y0 + s.vy * t;
  z = z0 + s.vz * t - 0.5f * kGravity * t * t;
}

static void Modes() {
  tr::SetMode(tr::Mode::None);
  check(!tr::IsTrainingActive() && !tr::IsDrill() && !tr::IsCrowdDisabled(), "no training");
  check(tr::RefereeRulesActive(), "real match keeps the referee");
  for (int m = 1; m <= 6; m++) {
    tr::SetMode(static_cast<tr::Mode>(m));
    check(tr::IsDrill(), "cards 1..6 are drills");
    check(tr::IsCrowdDisabled(), "no crowd in any drill (owner request)");
    check(tr::HidesOfficials(), "no officials in drills");
    check(!tr::RefereeRulesActive(), "no offside / fouls / half time in drills");
  }
  tr::SetMode(tr::Mode::Match);
  check(!tr::IsDrill() && tr::IsCrowdDisabled() && tr::RefereeRulesActive(),
        "training match: referee rules, still no crowd");
  tr::SetMode(tr::Mode::FreeKick);
  check(tr::UsesSwipeShooting(), "free kick uses the swipe");
  tr::SetMode(tr::Mode::Penalty);
  check(tr::UsesSwipeShooting(), "penalty uses the swipe");
}

static void ModeChangeResetsLoop() {
  tr::SetMode(tr::Mode::FreeKick);
  tr::gShots.store(7);
  tr::gGoals.store(3);
  tr::gTakerId.store(42);
  tr::gHideActors.store(true);
  tr::gPhase.store(int(tr::Phase::Flight));
  tr::SetMode(tr::Mode::FreeKick);  // same card: nothing is lost
  check(tr::gShots.load() == 7 && tr::gTakerId.load() == 42, "same mode keeps the loop");
  tr::SetMode(tr::Mode::Penalty);
  check(tr::gShots.load() == 0 && tr::gGoals.load() == 0, "new card resets the counters");
  check(tr::gTakerId.load() == -1, "new card resets the taker");
  check(!tr::gHideActors.load() && tr::gPhase.load() == 0, "new card shows the players again");
  tr::SetMode(tr::Mode::None);
}

static void SwipeQueue() {
  float ax, ay, cv, pw;
  tr::gSwipePending.store(false);
  check(!tr::ConsumeSwipeShot(ax, ay, cv, pw), "nothing pending");
  tr::SubmitSwipeShot(5.f, -1.f, 3.f, 9.f);
  check(tr::ConsumeSwipeShot(ax, ay, cv, pw), "swipe pending");
  check(ax == 1.2f && ay == .05f && cv == 1.f && pw == 1.f, "swipe values are clamped");
  check(!tr::ConsumeSwipeShot(ax, ay, cv, pw), "a swipe is used once");
  tr::SubmitSwipeShot(NAN, .5f, 0.f, .5f);
  check(!tr::ConsumeSwipeShot(ax, ay, cv, pw), "a broken swipe is dropped");
}

static void PlacementDrag() {
  float dx, dy;
  tr::TakePlacementDrag(dx, dy);
  tr::AddPlacementDrag(.1f, -.2f);
  tr::AddPlacementDrag(.05f, .05f);
  tr::AddPlacementDrag(NAN, 1.f);
  tr::TakePlacementDrag(dx, dy);
  check(std::fabs(dx - .15f) < 1e-5f && std::fabs(dy + .15f) < 1e-5f, "drag accumulates");
  tr::TakePlacementDrag(dx, dy);
  check(dx == 0.f && dy == 0.f, "drag is taken once");
}

static void FreeKickSpot() {
  for (float toward : {1.f, -1.f}) {
    float x = toward * 33.f, y = 0.f;  // 22 m out, central: allowed as it is
    tr::ClampFreeKickSpot(x, y, toward, kHalfW, kHalfH);
    check(std::fabs(x - toward * 33.f) < 1e-4f && y == 0.f, "22 m central spot kept");
    x = toward * 50.f;  // inside the box
    y = 5.f;
    tr::ClampFreeKickSpot(x, y, toward, kHalfW, kHalfH);
    const bool inBox = x * toward > kHalfW - tr::kBoxDepth && std::fabs(y) < tr::kBoxHalfWidth;
    check(!inBox, "a spot in the penalty area is moved out of it");
    check(std::fabs(x * toward - (kHalfW - tr::kBoxDepth - .6f)) < 1e-4f,
          "central box spot goes to the 18-yard line");
    x = toward * 52.f;  // in the box, near the side: leaves by the side
    y = -19.f;
    tr::ClampFreeKickSpot(x, y, toward, kHalfW, kHalfH);
    check(std::fabs(y + (tr::kBoxHalfWidth + .6f)) < 1e-4f && x * toward > kHalfW - tr::kBoxDepth,
          "wide box spot leaves by the side");
    x = -toward * 20.f;  // own half
    y = 50.f;           // over the touch line
    tr::ClampFreeKickSpot(x, y, toward, kHalfW, kHalfH);
    check(x * toward >= kHalfW - tr::kMaxFreeKickDistance - 1e-4f, "never farther than 38 m");
    check(y <= kHalfH - 1.f, "inside the touch line");
    x = NAN;
    y = NAN;
    tr::ClampFreeKickSpot(x, y, toward, kHalfW, kHalfH);
    check(std::isfinite(x) && std::isfinite(y), "a broken spot falls back to a real one");
  }
}

static void Wall() {
  check(tr::WallSize(33.f, 0.f, 55.f) == 4 && tr::WallSize(36.f, 0.f, 55.f) == 5,
        "central kicks get a big wall");
  check(tr::WallSize(20.f, 0.f, 55.f) == 2, "a long kick gets two");
  check(tr::WallSize(50.f, 25.f, 55.f) == 2, "a kick from a tight angle gets two");
  for (float goalX : {55.f, -55.f}) {
    const float toward = goalX > 0 ? 1.f : -1.f;
    const float bx = goalX - toward * 22.f, by = 6.f;
    std::array<float, 10> wall{};
    const int n = tr::WallPositions(bx, by, goalX, kGoalHalfWidth, 4, wall);
    check(n == 4, "four in the wall");
    float cx = 0, cy = 0;
    for (int i = 0; i < n; i++) {
      const float d = std::hypot(wall[i * 2] - bx, wall[i * 2 + 1] - by);
      check(std::fabs(d - tr::kWallDistance) < .4f, "wall stands 9.15 m from the ball");
      check((wall[i * 2] - bx) * toward > 0.f, "wall is between the ball and the goal");
      if (i > 0) {
        const float gap = std::hypot(wall[i * 2] - wall[i * 2 - 2], wall[i * 2 + 1] - wall[i * 2 - 1]);
        check(std::fabs(gap - tr::kWallSpacing) < 1e-3f, "shoulder to shoulder");
      }
      cx += wall[i * 2] / n;
      cy += wall[i * 2 + 1] / n;
    }
    // The wall's centre is on the line from the ball to a point on the near-post side.
    const float t = (goalX - bx) / (cx - bx);
    const float yAtGoal = by + (cy - by) * t;
    check(yAtGoal > 0.f && yAtGoal < kGoalHalfWidth, "wall covers the near-post side");
  }
  std::array<float, 10> wall{};
  check(tr::WallPositions(55.f, 0.f, 55.f, kGoalHalfWidth, 9, wall) == 5, "wall size capped");
}

static void SwipeFlight() {
  for (float goalX : {55.f, -55.f}) {
    const float toward = goalX > 0 ? 1.f : -1.f;
    // Straight shot (no curl) lands where the swipe aimed, on the goal plane.
    for (float aimX : {-1.f, 0.f, 1.f})
      for (float aimY : {.1f, .5f, .9f}) {
        const float x0 = goalX - toward * 11.f, y0 = 0.f, z0 = .11f;
        const auto s = tr::SwipeShotVelocity(x0, y0, z0, goalX, true, aimX, aimY, 0.f, .7f,
                                             kGoalHalfWidth, kGoalHeight);
        float y, z;
        Cross(s, x0, y0, z0, goalX, y, z);
        check(std::fabs(y - s.targetY) < .05f && std::fabs(z - s.targetZ) < .05f,
              "penalty reaches the aimed point");
        check(std::fabs(s.targetY) <= kGoalHalfWidth && s.targetZ < kGoalHeight,
              "aim inside the posts and under the bar");
        // Swiping right = the right of the screen looking at the goal (-y * toward).
        if (aimX > 0)
          check(s.targetY * toward < 0.f, "swipe right goes to the screen's right");
        const float speed = std::hypot(s.vx, s.vy);
        check(speed >= 20.f && speed <= 36.f, "realistic shot speed");
        check(s.vx * toward > 0.f, "towards the goal");
      }
    // Curl: the start of the flight leans the other way from the bend (-y * curve).
    const float x0 = goalX - toward * 24.f;
    const auto straight = tr::SwipeShotVelocity(x0, 0.f, .11f, goalX, false, 0.f, .5f, 0.f, .7f,
                                                kGoalHalfWidth, kGoalHeight);
    const auto curled = tr::SwipeShotVelocity(x0, 0.f, .11f, goalX, false, 0.f, .5f, 1.f, .7f,
                                              kGoalHalfWidth, kGoalHeight);
    // Screen-relative: a swipe bulging right (+) starts the ball to the screen's right (-y when
    // attacking +x, +y when attacking -x) and curls back left - for both goals.
    check((curled.vy - straight.vy) * -toward > 0.f, "positive curl starts to the screen's right");
    check(curled.drift * toward > 0.f, "and curls back to the screen's left");
    check(curled.spin == 24.f, "curl spin as the engine expects");
    // The wave guide ends on the aimed point and starts at the ball.
    std::array<float, 3 * tr::kPathPoints> path{};
    for (float cv : {-1.f, 0.f, 1.f}) {
      const auto s = tr::SwipeShotVelocity(x0, 3.f, .11f, goalX, false, .6f, .7f, cv, .8f,
                                           kGoalHalfWidth, kGoalHeight);
      tr::SwipeShotPath(s, x0, 3.f, .11f, path);
      const int last = (tr::kPathPoints - 1) * 3;
      check(path[0] == x0 && path[1] == 3.f, "wave starts at the ball");
      check(std::fabs(path[last] - goalX) < .05f, "wave ends on the goal line");
      check(std::fabs(path[last + 1] - s.targetY) < .2f && std::fabs(path[last + 2] - s.targetZ) < .05f,
            "wave ends on the aimed point");
      float top = 0.f;
      for (int i = 0; i < tr::kPathPoints; i++)
        top = std::max(top, path[i * 3 + 2]);
      check(top < 6.f, "a sensible arc");
    }
    // A free kick gets a little extra lift over the wall.
    const auto pen = tr::SwipeShotVelocity(x0, 0.f, .11f, goalX, true, 0.f, .5f, 0.f, .7f,
                                           kGoalHalfWidth, kGoalHeight);
    check(straight.vz > pen.vz, "free kick rises over the wall");
  }
  const auto bad = tr::SwipeShotVelocity(33.f, 0.f, .11f, 55.f, false, NAN, NAN, NAN, NAN,
                                         kGoalHalfWidth, kGoalHeight);
  check(std::isfinite(bad.vx) && std::isfinite(bad.vy) && std::isfinite(bad.vz),
        "broken swipe values still give a finite flight");
}

static void Outcome() {
  using R = tr::ShotResult;
  auto classify = [](float x, float y, float z, bool keeper, bool wall, bool settled) {
    return tr::ClassifyBall(x, y, z, 55.f, kHalfW, kHalfH, kGoalHalfWidth, kGoalHeight, keeper,
                            wall, settled);
  };
  check(classify(40.f, 0.f, .5f, false, false, false) == R::None, "still flying");
  check(classify(55.3f, 1.f, 1.f, false, false, false) == R::Goal, "in the goal");
  check(classify(55.3f, 1.f, 1.f, true, false, false) == R::Goal, "parried in is still a goal");
  check(classify(55.3f, 5.f, 1.f, false, false, false) == R::Missed, "wide");
  check(classify(55.3f, 1.f, 3.f, false, false, false) == R::Missed, "over the bar");
  check(classify(55.3f, 6.f, 1.f, true, false, false) == R::Saved, "tipped wide");
  check(classify(50.f, 1.f, 0.f, true, false, true) == R::Saved, "keeper holds it");
  check(classify(36.f, 2.f, 0.f, false, true, true) == R::Wall, "blocked by the wall");
  check(classify(45.f, 37.f, 0.f, false, false, false) == R::Missed, "out for a throw-in");
  check(classify(-55.3f, 0.f, 1.f, false, false, false) == R::Missed,
        "own goal line is not a goal");
}

int main() {
  Modes();
  ModeChangeResetsLoop();
  SwipeQueue();
  PlacementDrag();
  FreeKickSpot();
  Wall();
  SwipeFlight();
  Outcome();
  std::puts("UFGTrainingTest: OK");
  return 0;
}
