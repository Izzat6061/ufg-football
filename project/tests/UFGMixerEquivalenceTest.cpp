#include "systems/audio/rendering/mobile_audio_mixer.hpp"
#include "reference_audio_v6.hpp"
#include <cstdio>
#include <chrono>
static float worst = 0;
static void compare(bool loop, float pitch) {
  blunted::MobileAudioMixer current;
  baseline::MobileAudioMixer original;
  std::vector<float> a(8192), b;
  for (size_t i = 0; i < a.size(); ++i)
    a[i] = .2f * std::sin(i * .17f);
  b = a;
  int x = current.Add(a, false), y = original.Add(b, false);
  current.Find(x)->loop = original.Find(y)->loop = loop;
  current.Find(x)->pitch = original.Find(y)->pitch = pitch;
  current.Play(x);
  original.Play(y);
  float out[1024], ref[1024];
  for (int k = 0; k < 100; ++k) {
    if (k == 20 || k == 45) {
      current.SetGain(x, k == 20 ? 0 : .7f);
      original.SetGain(y, k == 20 ? 0 : .7f);
    }
    if (k == 60 && !loop) {
      current.Play(x);
      original.Play(y);
    }
    current.Mix(out, 512);
    original.Mix(ref, 512);
    for (int i = 0; i < 1024; ++i)
      worst = std::max(worst, std::fabs(out[i] - ref[i]));
  }
}
template <class Mixer>
double bench() {
  Mixer mixer;
  for (int k = 0; k < 8; ++k) {
    std::vector<float> data(8192, .02f);
    int id = mixer.Add(data, false);
    mixer.Find(id)->loop = true;
    mixer.Play(id);
  }
  float out[1024];
  for (int k = 0; k < 30; ++k)
    mixer.Mix(out, 512);
  auto start = std::chrono::steady_clock::now();
  for (int k = 0; k < 5000; ++k)
    mixer.Mix(out, 512);
  volatile float consume = out[511];
  (void)consume;
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
      .count();
}
int main() {
  for (bool loop : {false, true})
    for (float pitch : {.7f, 1.f, 1.3f, 4.f})
      compare(loop, pitch);
  if (worst > 0.000002f) {
    std::printf("FAIL: audio PCM max difference %.9f\n", worst);
    return 1;
  }
  const double oldMs = bench<baseline::MobileAudioMixer>(),
               newMs = bench<blunted::MobileAudioMixer>();
  std::printf(
      "PASS: loop/one-shot, pitch, mute/resume PCM max difference %.9f; 8 loops x5000 callbacks host old %.2f ms new %.2f ms (not phone FPS)\n",
      worst, oldMs, newMs);
}
