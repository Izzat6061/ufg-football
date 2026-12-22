// UFG_MODIFIED_NOTICE: UFG Football 2027 mobile preview harness, 2026-12-04.
// Linux host harness for the Android native build: GLES via Mesa, menus driven like the Java UI.
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include <string>
#include <unistd.h>
#include "hid/touchgamepad.hpp"
#undef main  // SDL_main.h renames it on Android
namespace ufg {
extern std::atomic<int> graphicsQuality;
namespace ui {
std::string Read();
void Command(int epoch, const std::string& id, const std::string& value);
}
}
extern "C" {
void* SDL_AndroidGetJNIEnv() { return nullptr; }
void* SDL_AndroidGetActivity() { return nullptr; }
const char* SDL_AndroidGetInternalStoragePath() {
  static char path[4096];
  if (!path[0] && !getcwd(path, sizeof(path))) strcpy(path, ".");
  return path;
}
void SDL_UFG_LockActivity() {}
void SDL_UFG_UnlockActivity() {}
int __android_log_print(int, const char* tag, const char* fmt, ...) {
  va_list a;
  va_start(a, fmt);
  printf("[%s] ", tag ? tag : "");
  vprintf(fmt, a);
  printf("\n");
  va_end(a);
  return 0;
}
int __android_log_write(int, const char* tag, const char* text) {
  printf("[%s] %s\n", tag ? tag : "", text ? text : "");
  return 0;
}
int SDL_main(int argc, char* argv[]);
}
static std::string Field(const std::string& json, const char* key) {
  const std::string k = std::string("\"") + key + "\":";
  size_t p = json.find(k);
  if (p == std::string::npos) return "";
  p += k.size();
  if (json[p] == '"') {
    size_t e = json.find('"', p + 1);
    return json.substr(p + 1, e - p - 1);
  }
  size_t e = json.find_first_of(",}", p);
  return json.substr(p, e - p);
}
int main(int argc, char** argv) {
  const char* action = getenv("UFG_HOST_ACTION");  // e.g. "trailer" or "quick"
  std::thread([action] {
    bool sent = false;
    std::string last;
    for (int i = 0; i < 100000; i++) {
      std::this_thread::sleep_for(std::chrono::milliseconds(getenv("UFG_HOST_TIMED") ? 50 : 250));
      const std::string s = ufg::ui::Read();
      const std::string kind = Field(s, "kind");
      if (getenv("UFG_HOST_SIZES") && i % 20 == 0) {
        printf("[host] snapshot %s %zu bytes\n", kind.c_str(), s.size());
        fflush(stdout);
      }
      if (const char* dump = getenv("UFG_HOST_DUMP")) {  // 2027.39: snapshot JSON per screen
        static std::string dumped;
        const std::string tag = kind + "_" + Field(s, "epoch");
        if (tag != dumped && !kind.empty()) {
          dumped = tag;
          if (FILE* f = fopen((std::string(dump) + "/" + tag + ".json").c_str(), "w")) {
            fwrite(s.data(), 1, s.size(), f);
            fclose(f);
          }
        }
      }
      if (kind != last) {
        printf("[host] kind=%s\n", kind.c_str());
        fflush(stdout);
        last = kind;
      }
      static std::string lastTraining;  // 2027.54: the training card can change on one screen
      if (const std::string training = Field(s, "training"); training != lastTraining) {
        printf("[host] training=%s kind=%s\n", training.c_str(), kind.c_str());
        fflush(stdout);
        lastTraining = training;
      }
      // 2027.48: UFG_HOST_TIMED="3:training_place_done;6.5:swipe_shot=0:.5:0:.8" sends live
      // commands (no page epoch) that many seconds after the screen kind UFG_HOST_TIMED_KIND
      // (default "playing") first shows - drives drills for screenshots.
      if (const char* timed = getenv("UFG_HOST_TIMED")) {
        static double startedAt = -1.0;
        static size_t nextTimed = 0;
        static std::vector<std::pair<double, std::string>> plan;
        if (plan.empty()) {
          std::string all = timed;
          for (size_t at = 0; at < all.size();) {
            size_t semi = all.find(';', at);
            if (semi == std::string::npos) semi = all.size();
            const std::string item = all.substr(at, semi - at);
            const size_t colon = item.find(':');
            if (colon != std::string::npos)
              plan.emplace_back(atof(item.substr(0, colon).c_str()), item.substr(colon + 1));
            at = semi + 1;
          }
        }
        const char* wantKind = getenv("UFG_HOST_TIMED_KIND");
        const double now = std::chrono::duration<double>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        if (startedAt < 0 && kind == (wantKind ? wantKind : "playing")) {
          startedAt = now;
          printf("[host] timed plan starts\n");
          fflush(stdout);
        }
        while (startedAt >= 0 && nextTimed < plan.size() && now - startedAt >= plan[nextTimed].first) {
          const std::string& item = plan[nextTimed].second;
          const auto eq = item.find('=');
          ufg::ui::Command(item[0] == '@' ? atoi(Field(s, "epoch").c_str()) : 0,
                           item.substr(item[0] == '@', eq == std::string::npos ? eq : eq - (item[0] == '@')), eq == std::string::npos ? "" : item.substr(eq + 1));
          printf("[host] t=%.2f sent %s\n", now - startedAt, item.c_str());
          fflush(stdout);
          nextTimed++;
        }
      }
      // 2027.19: "a,b,c" sends a on the home screen, then b and c on the following screens
      // (e.g. quick_match,start=8 3 10 1).
      static std::vector<std::string> steps;
      static size_t step = 0;
      static std::string sentOn;
      if (steps.empty() && action) {
        std::string all = action;
        for (size_t at = 0; at <= all.size();) {
          size_t comma = all.find(',', at);
          if (comma == std::string::npos) comma = all.size();
          steps.push_back(all.substr(at, comma - at));
          at = comma + 1;
        }
      }
      // 2027.53: "kind>command" waits for that screen (also when it is the one already shown),
      // so a whole tournament round can be scripted:
      // nations_cup,competitions>competition_club=304,competitions>competition_start=1 5 1 1,...
      const auto gt = step < steps.size() ? steps[step].find('>') : std::string::npos;
      const std::string want = gt == std::string::npos ? "" : steps[step].substr(0, gt);
      if (!sent && step < steps.size() &&
          (!want.empty() ? kind == want : step == 0 ? kind == "home" : kind != sentOn) &&
          !kind.empty() && kind != "boot" && kind != "loading") {
        if (!want.empty())
          steps[step] = steps[step].substr(gt + 1);
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
        const int epoch = atoi(Field(ufg::ui::Read(), "epoch").c_str());
        const auto eq = steps[step].find('=');  // "start=8 3 10 1": command and value
        ufg::ui::Command(epoch, steps[step].substr(0, eq),
                         eq == std::string::npos ? "" : steps[step].substr(eq + 1));
        printf("[host] sent %s (epoch %d)\n", steps[step].c_str(), epoch);
        fflush(stdout);
        sentOn = kind;
        if (++step == steps.size())
          sent = true;
      }
    }
  }).detach();
  // 2027.54: UFG_HOST_DRIVE=<seed> plays with the touch controls: the stick takes a new direction
  // about every second and Pass is tapped every few seconds (with UFG_CONTROL_PROBE=1: latency).
  if (const char* drive = getenv("UFG_HOST_DRIVE")) {
    std::thread([seed = unsigned(atoi(drive)), passes = !std::getenv("UFG_HOST_DRIVE_STICK")] {
      std::mt19937 rng(seed);
      std::uniform_real_distribution<float> u(0.f, 1.f);
      float x = 1, y = 0;
      double turnAt = 0, passAt = 2, passEnd = 0;
      const auto t0 = std::chrono::steady_clock::now();
      const char* fast = std::getenv("UFG_HOST_SPEED");  // match time, as the game runs
      const double tempo = fast ? std::max(1.0, atof(fast)) : 1.0;
      for (;;) {
        std::this_thread::sleep_for(std::chrono::milliseconds(tempo > 1 ? 2 : 8));
        const double t =
            tempo * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        auto* touch = blunted::TouchGamepad::GetInstance();
        if (!touch || !blunted::TouchGamepad::IsGameplayMode())
          continue;
        if (t >= turnAt) {
          const float a = (u(rng) * 2 - 1) * 2.4f;  // up to 137 degrees either side of the attack
          x = std::cos(a);
          y = std::sin(a);
          turnAt = t + .8 + u(rng) * .7;
        }
        if (passes && t >= passAt) {
          passEnd = t + .09;
          passAt = t + 1.7 + u(rng) * 1.2;
        }
        // UFG_HOST_PRESS=1: only defends, holding Press with a free stick.
        static const bool press = std::getenv("UFG_HOST_PRESS") != nullptr;
        if (press)
          touch->SubmitSnapshot(0, 0, std::fmod(t, 3.0) < 2.9 ? 512u : 0u, true, .25f);
        else
        {
          // UFG_HOST_FEINT=1: "Рывок" is held and swiped every four seconds, up every third time;
          // he passes only in the last second of the four
          static const bool feints = std::getenv("UFG_HOST_FEINT") != nullptr;
          unsigned mask = t < passEnd ? 1u : 0u;
          if (feints) {
            const double part = std::fmod(t, 4.0);
            mask = part > 3.0 ? mask | 16u : 16u;
            if (part < .5)
              mask |= 64u | (int(t / 4.0) % 3 == 2 ? 32768u : 0u);
          }
          touch->SubmitSnapshot(x, y, mask, true, .25f);
        }
      }
    }).detach();
  }
  return SDL_main(argc, argv);
}
