#ifndef UFG_SDL_AUDIO_RENDERER_HPP
#define UFG_SDL_AUDIO_RENDERER_HPP

#include <SDL2/SDL.h>
#include "interface_audiorenderer.hpp"
#include "mobile_audio_mixer.hpp"

namespace blunted {

class SDLAudioRenderer : public AudioRenderer {
public:
  ~SDLAudioRenderer() override;
  bool CreateContext() override;
  void Exit() override;
  int CreateAudioSoundBuffer(const WavData* wavData) override;
  void DeleteAudioSoundBuffer(int id) override;
  void PlayAudioSoundBuffer(int id) override;
  void SetListenerParameters(const Vector3& position, const Vector3& velocity,
                             const Quaternion& orientation) override;
  void SetSourceParameter(int id, e_AudioRenderer_SourceParameter parameter, float value) override;
  void SetSourcePosition(int id, const Vector3& position) override;
  void operator()() override;

private:
  static void Callback(void* userdata, Uint8* stream, int length);
  void UpdatePan(MobileAudioMixer::Source& source);
  SDL_AudioDeviceID device = 0;
  SDL_AudioSpec outputSpec{};
  bool ownsAudioSubsystem = false;
  MobileAudioMixer mixer;
  Vector3 listenerPosition{0};
  Vector3 listenerRight{1, 0, 0};
};

} // namespace blunted
#endif
