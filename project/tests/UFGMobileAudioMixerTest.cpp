#include "systems/audio/rendering/mobile_audio_mixer.hpp"
#include <cstdio>
#include <cstdlib>
#include <new>

static size_t allocations = 0;
void* operator new(size_t size) {
  ++allocations;
  if (void* p = std::malloc(size))
    return p;
  throw std::bad_alloc();
}
void operator delete(void* p) noexcept {
  std::free(p);
}
void operator delete(void* p, size_t) noexcept {
  std::free(p);
}
static void check(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}
int main() {
  blunted::MobileAudioMixer mixer;
  std::vector<float> samples(4096, 0.5f);
  int id = mixer.Add(samples, true);
  check(id > 0 && samples.empty(), "PCM samples moved into source");
  mixer.Play(id);
  float output[1024];
  size_t before = allocations;
  mixer.Mix(output, 512);
  check(allocations == before, "callback performs no heap allocation");
  check(output[0] > 0 && output[0] < output[500] && output[500] > 0.32f,
        "audible output with smooth attack");
  check(std::fabs(output[500] - output[501]) < 1e-6f, "stereo signal remains balanced");
  mixer.SetGain(id, 0);
  mixer.Mix(output, 512);
  check(std::fabs(output[1022]) < 0.0001f, "muting also silences an already playing one-shot");
  mixer.SetGain(id, 1);
  auto* source = mixer.Find(id);
  source->loop = true;
  mixer.Play(id);
  mixer.Play(id);
  int active = 0;
  for (auto& v : source->voices)
    active += v.active;
  check(active == 1, "loop replay does not add duplicate ambience voices");
  source->gain = 0;
  mixer.Mix(output, 512);
  check(std::fabs(output[1022]) < 0.0001f, "ambience mute ramps to silence");
  source->gain = 1;
  source->pitch = 4;
  mixer.Mix(output, 512);
  check(source->voices[0].active, "loop wraps safely at accelerated pitch");
  source->loop = false;
  for (int n = 0; n < 12; n++)
    mixer.Play(id);
  active = 0;
  for (auto& v : source->voices)
    active += v.active;
  check(active == static_cast<int>(blunted::MobileAudioMixer::VoicesPerSource),
        "rapid effects have a bounded voice pool");
  mixer.Mix(output, 512);
  for (float sample : output)
    check(std::isfinite(sample) && std::fabs(sample) <= 1,
          "overlapping sounds never overflow or clip hard");
  for (int n = 0; n < 8; n++)
    mixer.Mix(output, 512);
  active = 0;
  for (auto& v : source->voices)
    active += v.active;
  check(active == 0, "one-shot voices end after their PCM data");
  std::vector<float> retired;
  mixer.Remove(id, retired);
  check(!retired.empty() && mixer.Find(id) == nullptr, "removal detaches data before freeing it");
  mixer.Play(id);
  mixer.Mix(output, 512);
  for (float sample : output)
    check(sample == 0, "deleted source cannot play stale audio");
  std::vector<float> odd(3, 0.1f);
  check(mixer.Add(odd, false) < 0, "odd stereo PCM size rejected");
  for (size_t i = 0; i < blunted::MobileAudioMixer::MaxSources; i++) {
    std::vector<float> pcm(8, 0.1f);
    check(mixer.Add(pcm, false) > 0, "available source slot");
  }
  std::vector<float> extra(8, 0.1f);
  check(mixer.Add(extra, false) < 0, "source count remains bounded");
  std::puts(
      "PASS: audible PCM, gain ramp, stereo, looping, pitch, voice bounds, limiter, deletion and zero callback allocations");
}
