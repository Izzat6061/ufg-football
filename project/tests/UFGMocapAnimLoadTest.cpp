// UFG_MODIFIED_NOTICE: UFG Football 2027 stage 1, 2026-12-05.
// Loads clips written by tools/mocap/ufg_mocap.py with the engine's own Animation::Load and
// FootballAnimationExtension, and checks every key against the values the importer meant to
// write (".expect" files from tools/mocap/test_ufg_mocap.py). Argument: the test temp dir.
#include "utils/animation.hpp"
#include "utils/animationextensions/footballanimationextension.hpp"
#include "onthepitch/feint.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>

using namespace blunted;

int main(int argc, char** argv) {
  const std::filesystem::path dir = std::filesystem::path(argc > 1 ? argv[1] : ".") / "mocap";
  int clips = 0, keys = 0, failures = 0;
  double worstRot = 0, worstPos = 0;
  std::string worstWhere;
  for (const auto& entry : std::filesystem::directory_iterator(dir)) {
    if (entry.path().extension() != ".anim")
      continue;
    Animation anim;
    std::shared_ptr<FootballAnimationExtension> football(new FootballAnimationExtension(&anim));
    anim.AddExtension("football", football);
    anim.Load(entry.path().string());
    std::ifstream expect(std::filesystem::path(entry.path()).replace_extension(".expect"));
    std::string line;
    while (std::getline(expect, line)) {
      std::istringstream in(line);
      std::string kind;
      in >> kind;
      if (kind == "frames") {
        int frames;
        in >> frames;
        if (anim.GetFrameCount() != frames) {
          std::printf("FAIL %s: %d frames, expected %d\n", entry.path().filename().c_str(),
                      anim.GetFrameCount(), frames);
          failures++;
        }
      } else if (kind == "type") {
        std::string type;
        in >> type;
        if (anim.GetAnimType() != type) {
          std::printf("FAIL %s: type %s\n", entry.path().filename().c_str(), anim.GetAnimType().c_str());
          failures++;
        }
      } else if (kind == "touch") {
        int frame;
        float x, y, z;
        in >> frame >> x >> y >> z;
        Vector3 ball;
        int touchFrame = -1;
        if (!football->GetFirstTouch(ball, touchFrame) || touchFrame != frame ||
            (ball - Vector3(x, y, z)).GetLength() > 1e-4f) {
          std::printf("FAIL %s: touch frame %d\n", entry.path().filename().c_str(), touchFrame);
          failures++;
        }
      } else if (kind == "pos") {
        int frame;
        float x, y, z;
        in >> frame >> x >> y >> z;
        Quaternion q;
        Vector3 p;
        if (!anim.GetKeyFrame("player", frame, q, p)) {
          std::printf("FAIL %s: no player key %d\n", entry.path().filename().c_str(), frame);
          failures++;
          continue;
        }
        worstPos = std::max(worstPos, double((p - Vector3(x, y, z)).GetLength()));
        keys++;
      } else if (kind == "rot") {
        std::string node;
        int frame;
        float x, y, z, w;
        in >> node >> frame >> x >> y >> z >> w;
        Quaternion q;
        Vector3 p;
        if (!anim.GetKeyFrame(node, frame, q, p)) {
          std::printf("FAIL %s: no %s key %d\n", entry.path().filename().c_str(), node.c_str(), frame);
          failures++;
          continue;
        }
        // The engine's slerp returns keys with a length a little below 1: compare directions.
        // Its early-out for "identical" keys (cos >= 1 in float) also returns the previous key
        // when two keys differ by < ~0.1 deg, hence the 0.25 deg tolerance (engine-wide, as
        // for every shipped clip).
        q.Normalize();
        const double dot = std::fabs(q.elements[0] * x + q.elements[1] * y + q.elements[2] * z +
                                     q.elements[3] * w);
        const double error = 2 * std::acos(std::min(1.0, dot)) * 57.2958;
        if (error > worstRot) {
          worstRot = error;
          worstWhere = entry.path().filename().string() + " " + node + " key " + std::to_string(frame);
        }
        keys++;
      }
    }
    clips++;
  }
  // The motion-captured clips shipped in the game (tools/mocap/cmu_kicks.py): the engine reads
  // them as shots with the ball touched at frame 30 and the procedural kick shape switched off.
  int shipped = 0;
  std::map<int, int> feints;
  const char* animDir = argc > 2 ? argv[2] : std::getenv("UFG_ANIM_DIR");
  if (animDir) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator(animDir)) {
      const std::string name = entry.path().filename().string();
      if (name.rfind("ufg_", 0) != 0 || entry.path().extension() != ".anim")
        continue;
      Animation anim;
      std::shared_ptr<FootballAnimationExtension> football(new FootballAnimationExtension(&anim));
      anim.AddExtension("football", football);
      anim.Load(entry.path().string());
      Vector3 ball;
      int touch = -1;
      const bool touched = football->GetFirstTouch(ball, touch);
      const std::string type = anim.GetAnimType();
      bool good = anim.GetVariable("ufg_mocap") == "1" && anim.GetFrameCount() > 20;
      if (name.rfind("ufg_throwin_", 0) == 0) {
        // 2027.55 the throw-in (tools/mocap/throw_in.py): both hands, over the head, his own style.
        good = anim.GetVariable("specialvar1") == "5" && anim.GetIncomingVelocity() == 0.f &&
               anim.GetOutgoingVelocity() == 0.f;
        if (type == "movement")
          good = good && !touched;
        else
          good = good && (type == "shortpass" || type == "highpass") && touched && touch > 20 &&
                 ball.coords[2] >= 1.8f && ball.coords[2] <= 2.4f;
      } else if (type == "shot") {  // kicks: ball touched on the turf at frame 30 of 70
        good = good && touched && touch == 30 && anim.GetFrameCount() == 70 &&
               ball.coords[2] >= 0.1f && ball.coords[2] <= 0.12f;
      } else if (type == "movement") {  // runs and get-ups: no ball, sane velocities
        const std::string special = anim.GetVariable("incoming_special_state");
        good = good && !touched && anim.GetOutgoingVelocity() < 4.2f;
        if (name.find("standup") != std::string::npos)
          good = good && (special == "lay_front" || special == "lay_back") &&
                 anim.GetIncomingVelocity() == 0.f && anim.GetFrameCount() <= 191;
        else
          good = good && special.empty() && anim.GetIncomingVelocity() == 3.5f;
      } else if (type == "shortpass" || type == "highpass") {
        // 2027.26 keeper throws (tools/mocap/cmu_keeper_throws.py): from the hands, standing,
        // the ball leaves the hand above the head; only selectable as the long-throw style.
        good = good && name.rfind("ufg_cmu_gk_throw_", 0) == 0 && touched && touch > 20 &&
               anim.GetVariable("incoming_retain_state") == "right_elbow" &&
               anim.GetVariable("specialvar1") == "1" && anim.GetIncomingVelocity() == 0.f &&
               ball.coords[2] >= 1.5f && ball.coords[2] <= 2.1f;
      } else if (type == "special") {
        // 2027.58 the feints (tools/mocap/feints.py, feint.hpp): the ball is led along the places
        // the clip knows, so the clip itself has no touch; which feint it is, is in its name too.
        const int kind = std::atoi(anim.GetVariable("specialvar1").c_str());
        const std::string is = kind == int(ufg::Feint::Step)         ? "ufg_feint_step1_"
                               : kind == int(ufg::Feint::DoubleStep) ? "ufg_feint_step2_"
                               : kind == int(ufg::Feint::Drop)       ? "ufg_feint_drop_"
                               : kind == int(ufg::Feint::Rainbow)    ? "ufg_feint_rainbow_"
                                                                     : "?";
        const ufg::FeintTrack track =
            ufg::ReadFeintTrack(anim.GetVariable("ufg_ball"), anim.GetVariable("ufg_release"),
                                anim.GetVariable("ufg_speed"), false);
        good = good && !touched && name.rfind(is, 0) == 0 && track.Good() &&
               track.release == std::atoi(anim.GetVariable("ufg_release").c_str()) &&
               track.release + 10 < anim.GetFrameCount() && anim.GetFrameCount() <= 160 &&
               track.speed > 1.5f && track.speed < 7.5f && anim.GetIncomingVelocity() > 0.f &&
               anim.GetOutgoingVelocity() > 0.f &&
               anim.GetVariable("incoming_special_state").empty() &&
               anim.GetVariable("outgoing_special_state").empty();
        for (const Vector3& place : track.places)
          good = good && place.coords[2] >= .1f && place.coords[2] < 1.2f;
        feints[kind]++;
      } else {
        good = false;
      }
      if (!good) {
        std::printf("FAIL shipped clip %s: type %s, touch %d, frames %d, in %.1f out %.1f\n",
                    name.c_str(), type.c_str(), touch, anim.GetFrameCount(),
                    anim.GetIncomingVelocity(), anim.GetOutgoingVelocity());
        failures++;
      }
      shipped++;
    }
    std::printf("%d shipped motion-capture clips checked\n", shipped);
    // every feint at more than one pace
    for (int kind = int(ufg::Feint::Step); kind <= int(ufg::Feint::Rainbow); kind++)
      if (feints[kind] < 2) {
        std::printf("FAIL feint %d has %d clips\n", kind, feints[kind]);
        failures++;
      }
    // 2027.27: the walk cycle of tools/mocap/cmu_walkout.py lives outside media/animations. 2027.57:
    // the trailer walks to its own recordings (media/film), this one is the source of the reveal
    // walk (tools/models/reveal_full_walk_mocap.py): the calm pace of a man who walks out.
    const std::string walkPath = std::string(animDir) + "/../trailer/ufg_cmu_walk_cycle.anim";
    if (std::filesystem::exists(walkPath)) {
      Animation walk;
      walk.Load(walkPath);
      const float speed = std::atof(walk.GetVariable("walk_speed").c_str());
      const bool walkOk = walk.GetAnimType() == "movement" && walk.GetVariable("ufg_mocap") == "1" &&
                          walk.GetFrameCount() >= 80 && walk.GetFrameCount() <= 130 &&
                          speed > .9f && speed < 1.4f;
      std::printf("%s walk-out cycle: %d frames, %.3f m/s\n", walkOk ? "PASS" : "FAIL",
                  walk.GetFrameCount(), speed);
      if (!walkOk)
        failures++;
    }
  }
  const bool ok = clips >= 5 && keys > 1000 && failures == 0 && worstRot < 0.25 && worstPos < 1e-4 &&
                  (!animDir || shipped >= 11);
  std::printf("%s %d imported clips, %d keys read by Animation::Load: worst rotation %.4f deg, "
              "worst root %.6f m (%s)\n",
              ok ? "PASS" : "FAIL", clips, keys, worstRot, worstPos, worstWhere.c_str());
  return ok ? 0 : 1;
}
