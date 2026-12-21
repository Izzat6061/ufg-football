#include "mobile_metrics.hpp"
#include "sdl_audio_renderer.hpp"

#include <cstring>
#include <limits>
#include "base/log.hpp"

namespace blunted {

namespace {
class DeviceLock {
public:
  explicit DeviceLock(SDL_AudioDeviceID device) : device(device) { SDL_LockAudioDevice(device); }
  ~DeviceLock() { SDL_UnlockAudioDevice(device); }
private:
  SDL_AudioDeviceID device;
};
}

SDLAudioRenderer::~SDLAudioRenderer() { Exit(); }

bool SDLAudioRenderer::CreateContext() {
  if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return false;
  ownsAudioSubsystem = true;
  SDL_AudioSpec desired{};
  desired.freq = 48000;
  desired.format = AUDIO_F32SYS;
  desired.channels = 2;
  desired.samples = 512;
  desired.callback = Callback;
  desired.userdata = this;
  device = SDL_OpenAudioDevice(nullptr, 0, &desired, &outputSpec,
                               SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
  if (!device) {
    Log(e_Warning, "SDLAudioRenderer", "CreateContext", SDL_GetError());
    Exit();
    return false;
  }
  SDL_PauseAudioDevice(device, 0);
  return true;
}

void SDLAudioRenderer::Exit() {
  if (device) {
    // SDL waits for the callback before closing; buffers can then be freed.
    SDL_CloseAudioDevice(device);
    device = 0;
  }
  for (auto& source : mixer.sources) source = MobileAudioMixer::Source{};
  if (ownsAudioSubsystem) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    ownsAudioSubsystem = false;
  }
}

int SDLAudioRenderer::CreateAudioSoundBuffer(const WavData* wavData) {
  if (!device || !wavData || !wavData->data || wavData->size <= 0 ||
      (wavData->bits != 8 && wavData->bits != 16) ||
      (wavData->channels != 1 && wavData->channels != 2) || !wavData->frequency) return -1;
  SDL_AudioCVT conversion{};
  if (SDL_BuildAudioCVT(&conversion, wavData->bits == 8 ? AUDIO_U8 : AUDIO_S16LSB,
                       wavData->channels, wavData->frequency, outputSpec.format,
                       outputSpec.channels, outputSpec.freq) < 0) return -1;
  if (conversion.len_mult <= 0 || wavData->size >
      (std::numeric_limits<int>::max)() / conversion.len_mult) return -1;
  conversion.len = wavData->size;
  const size_t bytes = static_cast<size_t>(conversion.len) * conversion.len_mult;
  std::vector<float> converted((bytes + sizeof(float) - 1) / sizeof(float));
  conversion.buf = reinterpret_cast<Uint8*>(converted.data());
  std::memcpy(conversion.buf, wavData->data, wavData->size);
  if (SDL_ConvertAudio(&conversion) != 0) return -1;
  converted.resize(conversion.len_cvt / sizeof(float));
  // No decoding, conversion or large allocation while the callback is blocked.
  int id;
  {
    DeviceLock lock(device);
    id = mixer.Add(converted, wavData->channels == 1);
  }
  if (id < 0) Log(e_Warning, "SDLAudioRenderer", "CreateAudioSoundBuffer", "Audio source limit reached");
  return id;
}

void SDLAudioRenderer::DeleteAudioSoundBuffer(int id) {
  if (!device) return;
  std::vector<float> retiredSamples;
  {
    DeviceLock lock(device);
    mixer.Remove(id, retiredSamples);
  }
  // Releasing a long crowd recording never holds up the realtime callback.
}

void SDLAudioRenderer::PlayAudioSoundBuffer(int id) {
  if (!device) return;
  DeviceLock lock(device);
  mixer.Play(id);
}

void SDLAudioRenderer::SetSourceParameter(int id, e_AudioRenderer_SourceParameter parameter,
                                         float value) {
  if (!device || !std::isfinite(value)) return;
  DeviceLock lock(device);
  auto* source = mixer.Find(id);
  if (!source) return;
  switch (parameter) {
    case e_AudioRenderer_SourceParameter_Loop: source->loop = value >= 0.5f; break;
    case e_AudioRenderer_SourceParameter_Gain: mixer.SetGain(id,value); break;
    case e_AudioRenderer_SourceParameter_Pitch: source->pitch = std::max(0.25f, std::min(value, 4.0f)); break;
    default: break;
  }
}

void SDLAudioRenderer::UpdatePan(MobileAudioMixer::Source& source) {
  if (!source.spatial) return; // Stereo ambience and UI retain their original image.
  const Vector3 delta = Vector3(source.x, source.y, source.z) - listenerPosition;
  const float horizontal = delta.coords[0] * listenerRight.coords[0] +
      delta.coords[1] * listenerRight.coords[1] + delta.coords[2] * listenerRight.coords[2];
  const float distance = std::sqrt(delta.coords[0] * delta.coords[0] +
      delta.coords[1] * delta.coords[1] + delta.coords[2] * delta.coords[2]);
  const float pan = std::max(-0.75f, std::min(0.75f, horizontal / std::max(25.0f, distance)));
  // Broadcast-camera scale: audible pitch effects even from the far touchline.
  const float attenuation = 1.0f / (1.0f + std::max(0.0f, distance - 30.0f) * 0.006f);
  source.left = attenuation * std::sqrt(1.0f - pan);
  source.right = attenuation * std::sqrt(1.0f + pan);
}

void SDLAudioRenderer::SetListenerParameters(const Vector3& position, const Vector3&,
                                            const Quaternion& orientation) {
  if (!device) return;
  DeviceLock lock(device);
  listenerPosition = position;
  listenerRight = orientation * Vector3(1, 0, 0);
  for (auto& source : mixer.sources) if (source.id) UpdatePan(source);
}

void SDLAudioRenderer::SetSourcePosition(int id, const Vector3& position) {
  if (!device) return;
  DeviceLock lock(device);
  if (auto* source = mixer.Find(id)) {
    source->x = position.coords[0]; source->y = position.coords[1]; source->z = position.coords[2];
    UpdatePan(*source);
  }
}

void SDLAudioRenderer::Callback(void* userdata, Uint8* stream, int length) {
  ufg::metrics::Scope metric(ufg::metrics::Audio);
  auto* renderer = static_cast<SDLAudioRenderer*>(userdata);
  renderer->mixer.Mix(reinterpret_cast<float*>(stream), length / (sizeof(float) * 2));
}

void SDLAudioRenderer::operator()() {
  Log(e_Notice, "SDLAudioRenderer", "operator()", "Starting SDL audio renderer");
  while (true) {
    boost::intrusive_ptr<Command> message = messageQueue.WaitForMessage();
    if (!message->Handle(this)) break;
  }
  Exit();
}

} // namespace blunted
