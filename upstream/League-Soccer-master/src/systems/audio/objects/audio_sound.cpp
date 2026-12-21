// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "audio_sound.hpp"

#include "../audio_scene.hpp"
#include "../audio_system.hpp"
#include "../rendering/audio_messages.hpp"
#include "managers/resourcemanagerpool.hpp"

namespace blunted {

AudioSound::AudioSound(AudioScene* audioScene) : AudioObject(audioScene) {
  radius = 512;
  gain = 1.0;
  pitch = 1.0;
  loop = false;
}

AudioSound::~AudioSound() {}

boost::intrusive_ptr<Interpreter> AudioSound::GetInterpreter(e_ObjectType objectType) {
  if (objectType == e_ObjectType_Sound) {
    boost::intrusive_ptr<AudioSound_SoundInterpreter> soundInterpreter(
        new AudioSound_SoundInterpreter(this));
    return soundInterpreter;
  }
  Log(e_FatalError, "AudioSound", "GetInterpreter",
      "No appropriate interpreter found for this ObjectType");
  return boost::intrusive_ptr<AudioSound_SoundInterpreter>();
}

void AudioSound::SetPosition(const Vector3& newPosition) {
  position = newPosition;
}

Vector3 AudioSound::GetPosition() const {
  return position;
}

void AudioSound::SetRadius(float radius) {
  this->radius = radius;
}

float AudioSound::GetRadius() const {
  return radius;
}

AudioSound_SoundInterpreter::AudioSound_SoundInterpreter(AudioSound* caller) : caller(caller) {}

void AudioSound_SoundInterpreter::OnLoad(boost::intrusive_ptr<Resource<SoundBuffer>> resource) {
  // Modified for UFG Android, 2026-10-16: prewarm real kick variations once.
  bool alreadyThere = false;
  // todo: use the resource mutex ??
  caller->audioSoundBuffer = ResourceManagerPool::GetInstance()
                                 .GetManager<AudioSoundBuffer>(e_ResourceType_AudioSoundBuffer)
                                 ->Fetch(resource->GetIdentString(), false, alreadyThere,
                                         true);  // false == don't try to use loader
  AudioRenderer* renderer = caller->GetAudioScene()->GetAudioSystem()->GetAudioRenderer();

  if (!alreadyThere) {
    caller->audioSoundBuffer->GetResource()->SetAudioRenderer(renderer);
    caller->audioSoundBuffer->GetResource()->CreateAudioSoundBuffer(
        resource->GetResource()->GetData());
  }

#ifdef __ANDROID__
  caller->kickBuffers.clear();caller->kickCursor=0;
  if(resource->GetIdentString().find("ballsound.wav")!=std::string::npos){
    caller->kickBuffers.push_back(caller->audioSoundBuffer);
    for(int i=2;i<=5;i++){
      const std::string name="media/sounds/kick_0"+std::to_string(i)+".wav";
      auto sample=ResourceManagerPool::GetInstance().GetManager<SoundBuffer>(e_ResourceType_SoundBuffer)->Fetch(name,true,true);
      bool exists=false;auto buffer=ResourceManagerPool::GetInstance().GetManager<AudioSoundBuffer>(e_ResourceType_AudioSoundBuffer)->Fetch(sample->GetIdentString(),false,exists,true);
      if(!exists){buffer->GetResource()->SetAudioRenderer(renderer);buffer->GetResource()->CreateAudioSoundBuffer(sample->GetResource()->GetData());}
      caller->kickBuffers.push_back(buffer);
    }
  }
#endif

  caller->audioSoundBuffer->resourceMutex.lock();
  boost::intrusive_ptr<AudioRendererMessage_SetSourcePosition> posMsg(
      new AudioRendererMessage_SetSourcePosition(
          caller->audioSoundBuffer->GetResource()->GetID(), caller->GetPosition()));
  caller->audioSoundBuffer->resourceMutex.unlock();
  renderer->messageQueue.PushMessage(posMsg);
}

void AudioSound_SoundInterpreter::OnUnload() {
  caller->audioSoundBuffer.reset();
  delete caller;
  caller = 0;
}

void AudioSound_SoundInterpreter::OnMove(const Vector3& position) {
  caller->SetPosition(position);
  if (caller->audioSoundBuffer) {
    AudioRenderer* renderer = caller->GetAudioScene()->GetAudioSystem()->GetAudioRenderer();
    caller->audioSoundBuffer->resourceMutex.lock();
    boost::intrusive_ptr<AudioRendererMessage_SetSourcePosition> posMsg(
        new AudioRendererMessage_SetSourcePosition(
            caller->audioSoundBuffer->GetResource()->GetID(), position));
    caller->audioSoundBuffer->resourceMutex.unlock();
    renderer->messageQueue.PushMessage(posMsg);
  }
}

void AudioSound_SoundInterpreter::OnPoke() {
  if(caller->kickBuffers.size()==5){
    static const unsigned order[]={0,2,4,1,3};
    caller->audioSoundBuffer=caller->kickBuffers[order[(caller->kickCursor++)%5]];
    UpdateParams();OnMove(caller->GetPosition());
  }
  AudioRenderer* renderer = caller->GetAudioScene()->GetAudioSystem()->GetAudioRenderer();
  caller->audioSoundBuffer->resourceMutex.lock();
  boost::intrusive_ptr<AudioRendererMessage_PlayAudioSoundBuffer> playMsg(
      new AudioRendererMessage_PlayAudioSoundBuffer(
          caller->audioSoundBuffer->GetResource()->GetID()));
  caller->audioSoundBuffer->resourceMutex.unlock();
  renderer->messageQueue.PushMessage(playMsg);
}

void AudioSound_SoundInterpreter::UpdateParams() {
  AudioRenderer* renderer = caller->GetAudioScene()->GetAudioSystem()->GetAudioRenderer();
  caller->audioSoundBuffer->resourceMutex.lock();
  boost::intrusive_ptr<AudioRendererMessage_ConfigAudioSoundBuffer> updateMsg(
      new AudioRendererMessage_ConfigAudioSoundBuffer(
          caller->audioSoundBuffer->GetResource()->GetID(), caller->GetGain(), caller->GetPitch(),
          caller->GetLoop()));
  caller->audioSoundBuffer->resourceMutex.unlock();
  renderer->messageQueue.PushMessage(updateMsg);
}

void AudioSound_SoundInterpreter::SetRadius(float radius) {
  caller->SetRadius(radius);
  UpdateParams();
}

void AudioSound_SoundInterpreter::SetLoop(bool loop) {
  caller->SetLoop(loop);
  UpdateParams();
}

void AudioSound_SoundInterpreter::SetGain(float gain) {
  caller->SetGain(gain);
  UpdateParams();
}

void AudioSound_SoundInterpreter::SetPitch(float pitch) {
  caller->SetPitch(pitch);
  UpdateParams();
}

}  // namespace blunted
