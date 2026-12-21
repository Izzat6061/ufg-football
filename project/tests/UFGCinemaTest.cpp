// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "onthepitch/mobilegoalcelebration.hpp"
#include "onthepitch/donorkit.hpp"
#include "systems/graphics/mobile_context_policy.hpp"
#include "base/math/matrix4.hpp"
#include "base/log.hpp"
using namespace ufg;
using namespace blunted;
#undef assert
#define assert(value)                                                    \
  do {                                                                   \
    if (!(value)) {                                                      \
      std::fprintf(stderr, "FAIL solo: %s line %d\n", #value, __LINE__); \
      std::exit(1);                                                      \
    }                                                                    \
  } while (0)
namespace blunted {
void Log(e_LogType, const std::string&, const std::string&, const std::string& m) {
  std::fprintf(stderr, "%s\n", m.c_str());
  std::abort();
}
}
static void project(const GoalCamera& camera, Vector3 point, float aspect) {
  auto d = camera.focus - camera.position;
  float pitch = std::atan2(-d.coords[2], d.Get2D().GetLength()),
        heading = std::atan2(-d.coords[0], d.coords[1]);
  Quaternion tilt, yaw;
  tilt.SetAngleAxis(.5f * GoalPi - pitch, Vector3(1, 0, 0));
  yaw.SetAngleAxis(heading, Vector3(0, 0, 1));
  Matrix4 view, projection;
  view.ConstructInverse(camera.position, Vector3(1), yaw * tilt);
  projection.ConstructProjection(camera.fov, aspect, camera.nearCap, 220);
  float x, y, z, w;
  (projection * view)
      .MultiplyVec4(point.coords[0], point.coords[1], point.coords[2], 1, x, y, z, w);
  if (!(w > 0 && std::fabs(x / w) < .97f && std::fabs(y / w) < .97f)) {
    std::fprintf(stderr, "Goal framing shot%d point %.2f %.2f %.2f ndc %.3f %.3f\n", camera.shot,
                 point.coords[0], point.coords[1], point.coords[2], x / w, y / w);
    std::abort();
  }
}
int main() {
  int samples = 0, projections = 0;
  std::vector<GoalActor> players;
  for (int side : {-1, 1})
    for (float by : {-29.f, 0.f, 29.f})
      for (float halfWidth : {34.f, 36.f}) {
        players.clear();
        for (int i = 0; i < 11; i++)
          players.push_back(
              {i, 0, i == 10, Vector3(-side * (37.f - i * .5f), by - i * .35f, 0), 1.85f});
        for (int i = 0; i < 11; i++)
          players.push_back(
              {11 + i, 1, i == 10, Vector3(-side * (50.f - i * .6f), by - i * .2f, 0), 1.85f});
        const float halfLength = halfWidth == 36 ? 55 : 52.5f;
        auto scene = BuildGoalScene(42, 0, 0, side, players, halfLength, halfWidth);
        assert(scene.ready && GoalActorCount == 1 && scene.actors[0].id == 0 &&
               !SampleGoalPose(scene, 1, 5000).active);
        assert(std::fabs(std::fabs(scene.landing.coords[0]) - (halfLength - 5.5f)) < .001f &&
               std::fabs(std::fabs(scene.landing.coords[1]) - (halfWidth - 5.5f)) < .001f);
        auto reversed = players;
        std::reverse(reversed.begin(), reversed.end());
        auto repeat = BuildGoalScene(42, 0, 0, side, reversed, halfLength, halfWidth);
        assert(repeat.actors[0].id == 0);
        assert(GoalShot(599) == 0 && GoalShot(600) == 1 && GoalShot(4399) == 1 &&
               GoalShot(4400) == 1 && GoalShot(7599) == 1 && GoalShot(7600) == 0);
        float jump = 0, maxSpeed = 0;
        for (int t = 600; t < 7600; t += 10) {
          auto p = SampleGoalPose(scene, 0, t);
          assert(p.active && std::isfinite(p.angle) && p.blend >= 0 && p.blend <= 1);
          jump = std::max(jump, p.position.coords[2]);
          maxSpeed = std::max(maxSpeed, p.baseSpeed);
          for (int i = 0; i < GoalBoneCount; i++) {
            Quaternion q;
            q.SetAngles(p.rotations[i].coords[0], p.rotations[i].coords[1],
                        p.rotations[i].coords[2]);
            assert(std::isfinite(q.elements[0]) && p.weights[i] >= 0 && p.weights[i] <= 1);
          }
          if (t > 600) {
            auto previous = SampleGoalPose(scene, 0, t - 10);
            assert((p.position - previous.position).GetLength() < .13f);
            auto ca = SampleGoalCamera(scene, t - 10), cb = SampleGoalCamera(scene, t);
            assert((ca.position - cb.position).GetLength() < .12f);
          }
          if (t >= 2800)
            assert(p.baseSpeed == 0);
          samples++;
        }
        assert(std::fabs(jump - .68f) < .001f && maxSpeed < 2.46f && maxSpeed > 2.4f);
        for (int t = 900; t <= 2700; t += 50) {
          const auto camera = SampleGoalCamera(scene, t);
          const auto hero = SampleGoalPose(scene, 0, t);
          auto face = Vector3(0, -1, 0).GetRotated2D(hero.angle),
               toCamera = (camera.position - hero.position).Get2D().GetNormalized();
          assert(GoalDot(face, toCamera) > .55f);
        }
        auto apex = SampleGoalPose(scene, 0, 3370);
        auto jumpCamera = SampleGoalCamera(scene, 3370);
        assert(std::fabs(jumpCamera.focus.coords[2] - 1.12f - .18f * apex.position.coords[2]) <
               .0001f);
        assert(std::fabs(SampleGoalPose(scene, 0, 3800).angle -
                         SampleGoalPose(scene, 0, 2700).angle - GoalPi) < .0001f);
        auto stance = SampleGoalPose(scene, 0, 4500);
        assert(stance.rotations[GoalLeftShoulder].coords[0] > .5f &&
               stance.rotations[GoalRightShoulder].coords[0] > .5f && stance.pelvis < -.1f &&
               stance.rotations[GoalLeftThigh].coords[1] < -.3f);
        for (float aspect : {4.f / 3.f, 16.f / 9.f, 20.f / 9.f})
          for (int t = 600; t < 7600; t += 50) {
            auto c = SampleGoalCamera(scene, t, aspect);
            auto p = SampleGoalPose(scene, 0, t);
            for (float z : {.05f, .85f, 1.85f}) {
              project(c, p.position + Vector3(0, 0, z), aspect);
              projections++;
            }
          }
      }
  auto ownGoal = BuildGoalScene(1, 0, 15, 1, players);
  assert(ownGoal.ready && ownGoal.actors[0].team == 0);
  auto empty = BuildGoalScene(1, 0, 9, 1, {});
  assert(!empty.ready && !SampleGoalPose(empty, 0, 1000).active);
  float previous = 0;
  for (int l = 0; l <= 255; l++) {
    float value = DonorFabricResponse(l, l, l);
    assert(value >= .65f && value <= 1.04001f && value >= previous);
    previous = value;
  }
  assert(DonorFabricResponse(255, 255, 255) > 1.03f && DonorFabricResponse(0, 0, 0) == .70f);
  for (int quality : {0, 1, 2})
    for (int successes = 0; successes < 16; successes++) {
      int calls = 0;
      std::vector<std::pair<int, bool>> attempted;
      bool ok = CreateMobileContext(quality, [&](int msaa, bool srgb) {
        attempted.emplace_back(msaa, srgb);
        return (successes & (1 << calls++)) != 0;
      });
      int limit = quality == 2 ? 4 : 2;
      assert(calls <= limit && ok == (successes % (1 << limit) != 0));
      if (quality < 2)
        for (auto c : attempted)
          assert(c.first == 0);
    }
  std::printf(
      "PASS solo goal director: %d timed actor/bone samples, %d actual-matrix full-body projections, scorer-only corner stage; 3.6m jog <=2.46m/s, 68cm half-turn jump, power landing, own-goal/null guards; fabric/EGL fallbacks.\n",
      samples, projections);
  std::puts(
      "PASS continuous hero camera: front-facing run, smooth orbit/dolly, grounded 18% jump tracking, no teammate/opponent shots, 7600ms replay timeline.");
}
