#ifndef UFG_BASELINE_AUDIO_MIXER_HPP
#define UFG_BASELINE_AUDIO_MIXER_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace baseline {

// Bounded, allocation-free audio callback. The owner serializes control changes
// with the audio device lock; sample conversion and destruction happen outside it.
class MobileAudioMixer {
public:
  static constexpr size_t MaxSources = 32;
  static constexpr size_t VoicesPerSource = 3;

  struct Voice {
    double cursor = 0;
    float pitch = 1, left = 0, right = 0, targetLeft = 0, targetRight = 0;
    bool active = false;
    unsigned long long serial = 0;
  };

  struct Source {
    int id = 0;
    std::vector<float> samples;  // interleaved float stereo, device sample rate
    std::array<Voice, VoicesPerSource> voices{};
    float gain = 1, pitch = 1, left = 1, right = 1;
    bool loop = false, spatial = false;
    float x = 0, y = 0, z = 0;
  };

  Source* Find(int id) {
    for (auto& source : sources)
      if (source.id == id && id > 0)
        return &source;
    return nullptr;
  }

  int Add(std::vector<float>& samples, bool spatial) {
    if (samples.size() < 2 || samples.size() % 2 != 0)
      return -1;
    for (auto& source : sources) {
      if (source.id != 0)
        continue;
      source.samples.swap(samples);
      source.id = nextId++;
      source.spatial = spatial;
      return source.id;
    }
    return -1;
  }

  void Remove(int id, std::vector<float>& retiredSamples) {
    if (Source* source = Find(id)) {
      source->samples.swap(retiredSamples);
      *source = Source{};
    }
  }

  void Play(int id) {
    Source* source = Find(id);
    if (!source)
      return;
    // Loop starts are idempotent. Retriggering an effect never cuts off its
    // previous tail, and a rapid tap burst cannot grow the voice count.
    if (source->loop)
      for (const auto& voice : source->voices)
        if (voice.active)
          return;
    Voice* selected = nullptr;
    for (auto& voice : source->voices) {
      if (!voice.active) {
        selected = &voice;
        break;
      }
      if (!selected || voice.serial < selected->serial)
        selected = &voice;
    }
    *selected = Voice{};
    selected->active = true;
    selected->serial = ++serial;
    selected->pitch = source->pitch;
    selected->targetLeft = source->gain * source->left;
    selected->targetRight = source->gain * source->right;
  }

  void SetGain(int id, float gain) {
    Source* source = Find(id);
    if (!source || !std::isfinite(gain))
      return;
    source->gain = std::max(0.0f, std::min(gain, 1.0f));
    // Muting affects existing effects as well as future plays. The callback
    // smooths these targets, so an open volume dialog cannot cause a click.
    for (auto& voice : source->voices)
      if (voice.active) {
        voice.targetLeft = source->gain * source->left;
        voice.targetRight = source->gain * source->right;
      }
  }

  void Mix(float* output, size_t frames) {
    std::fill(output, output + frames * 2, 0.0f);
    for (auto& source : sources) {
      if (!source.id)
        continue;
      const size_t length = source.samples.size() / 2;
      for (auto& voice : source.voices) {
        if (!voice.active)
          continue;
        if (source.loop) {
          voice.targetLeft = source.gain * source.left;
          voice.targetRight = source.gain * source.right;
          voice.pitch = source.pitch;
        }
        for (size_t frame = 0; frame < frames; ++frame) {
          if (voice.cursor >= length) {
            if (!source.loop) {
              voice.active = false;
              break;
            }
            voice.cursor = std::fmod(voice.cursor, static_cast<double>(length));
          }
          const size_t index = static_cast<size_t>(voice.cursor);
          const size_t next = index + 1 < length ? index + 1 : (source.loop ? 0 : index);
          const float fraction = static_cast<float>(voice.cursor - index);
          // A ~5 ms gain ramp prevents clicks on level changes and voice starts.
          voice.left += (voice.targetLeft - voice.left) * 0.02f;
          voice.right += (voice.targetRight - voice.right) * 0.02f;
          const float release =
              source.loop ? 1.0f
                          : std::min(1.0f, static_cast<float>((length - voice.cursor) / 64.0));
          const float left = source.samples[index * 2] +
                             (source.samples[next * 2] - source.samples[index * 2]) * fraction;
          const float right =
              source.samples[index * 2 + 1] +
              (source.samples[next * 2 + 1] - source.samples[index * 2 + 1]) * fraction;
          output[frame * 2] += left * voice.left * release;
          output[frame * 2 + 1] += right * voice.right * release;
          voice.cursor += voice.pitch;
        }
      }
    }
    // Mobile speaker headroom: reduce summed stadium layers before they distort.
    // Fast, branch-light safety limiter; retains stereo dynamics and quiet sounds.
    for (size_t sample = 0; sample < frames * 2; ++sample) {
      const float v = output[sample] * 0.72f;
      const float a = std::fabs(v);
      output[sample] = a <= 0.88f ? v : std::copysign(0.88f + 0.12f * (a - 0.88f) / (a - 0.76f), v);
    }
  }

  std::array<Source, MaxSources> sources{};

private:
  int nextId = 1;
  unsigned long long serial = 0;
};

}  // namespace baseline
#endif
