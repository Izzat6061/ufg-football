// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "mobile_text.hpp"
#include "mobile_metrics.hpp"
#include <jni.h>
#include <android/log.h>
#include <cstdlib>
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "mobile_input_queue.hpp"
#include "mobile_room.hpp"
#include <mutex>
#include "hid/touchgamepad.hpp"
#include "mobile_runtime.hpp"
#include "mobile_canvas.hpp"
#include "onthepitch/mobiletraining.hpp"
#include <cstdio>
#include <string>
namespace {
std::mutex inputMutex;
ufg::MobileInputQueue inputQueue;
}
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeControlCanvas(
    JNIEnv* env, jclass, jfloatArray vertices, jint count, jobjectArray labels, jfloatArray texts,
    jint textCount, jfloat width, jfloat height) {
  // 2027.30: the limits are UFGGameCanvas's own (see mobile_canvas.hpp).
  if (!vertices || !texts || !labels || count < 0 || count > ufg::MaxControlFloats ||
      count % 18 || textCount < 0 || textCount > ufg::MaxControlTexts || textCount % 7 ||
      env->GetArrayLength(vertices) < count ||
      env->GetArrayLength(texts) < textCount || env->GetArrayLength(labels) != textCount / 7 ||
      !std::isfinite(width) || !std::isfinite(height) || width <= 0 || height <= 0)
    return;
  std::lock_guard<std::mutex> lock(ufg::canvasMutex);
  auto& frame = ufg::controlCanvas;
  frame.vertices.resize(count);
  frame.texts.resize(textCount);
  frame.labels.clear();
  frame.width = width;
  frame.height = height;
  env->GetFloatArrayRegion(vertices, 0, count, frame.vertices.data());
  env->GetFloatArrayRegion(texts, 0, textCount, frame.texts.data());
  for (int i = 0; i < textCount / 7; i++) {
    auto label = static_cast<jstring>(env->GetObjectArrayElement(labels, i));
    const char* value = label ? env->GetStringUTFChars(label, nullptr) : nullptr;
    frame.labels.emplace_back(value ? std::string(value).substr(0, 96) : "");
    if (value)
      env->ReleaseStringUTFChars(label, value);
    if (label)
      env->DeleteLocalRef(label);
  }
  ++frame.generation;
}
extern "C" void UFG_ApplyMobileInput() {
  ufg::room::ApplyRemoteInput();
  if (ufg::metrics::Enabled())
    ufg::metrics::Add(ufg::metrics::Tick, 0);
  std::array<ufg::MobileInput, ufg::MobileInputQueue::Capacity> batch;
  size_t count = 0;
  {
    std::lock_guard<std::mutex> lock(inputMutex);
    count = inputQueue.Drain(batch);
  }
  if (auto* touch = blunted::TouchGamepad::GetInstance())
    for (size_t i = 0; i < count; ++i) {
      const auto& sample = batch[i];
      if (std::getenv("UFG_METRICS") && (sample.mask || sample.x || sample.y))
        __android_log_print(
            ANDROID_LOG_INFO, "UFGInput",
            "x=%.3f y=%.3f mask=%u charge=%.3f playing=%d nativeMode=%d queue_ms=%u", sample.x,
            sample.y, sample.mask, sample.actionCharge, sample.playing, touch->IsGameplayMode(),
            Uint32(SDL_GetTicks() - sample.queuedAt));
      touch->SubmitSnapshot(sample.x, sample.y, sample.mask, sample.playing, sample.actionCharge);
    }
}
extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_UFGActivity_nativeUiState(JNIEnv* env,
                                                                                   jclass) {
  const std::string text = ufg::ui::Read();
  return env->NewStringUTF(ufg::ModifiedUtf8(text).c_str());
}
extern "C" JNIEXPORT jint JNICALL Java_org_libsdl_app_UFGActivity_nativeSetPieceAimKind(
    JNIEnv*, jclass) {
  return ufg::SetPieceAimLive() ? ufg::setPieceAimKind.load() : 0;
}
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeUiCommand(
    JNIEnv* env, jclass, jint epoch, jstring id, jstring value) {
  if (!id || !value)
    return;
  const char* action = env->GetStringUTFChars(id, nullptr);
  const char* argument = env->GetStringUTFChars(value, nullptr);
  if (action && argument)
    ufg::ui::Command(epoch, action, argument);
  if (action)
    env->ReleaseStringUTFChars(id, action);
  if (argument)
    env->ReleaseStringUTFChars(value, argument);
}
// 2027.47 training overlay: "mode|phase|fade|shots|goals|result|distance|rosterSerial|takerId|
// hideActors|takerName" (the name last: it may contain anything but a newline).
extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_UFGActivity_nativeTrainingState(
    JNIEnv* env, jclass) {
  namespace tr = ufg::training;
  std::string taker;
  {
    std::lock_guard<std::mutex> lock(tr::gTextMutex);
    taker = tr::gTakerName;
  }
  char head[192];
  std::snprintf(head, sizeof(head), "%d|%d|%.3f|%d|%d|%d|%.1f|%u|%d|%d|",
                int(tr::GetMode()), tr::gPhase.load(), double(tr::gFade.load()), tr::gShots.load(),
                tr::gGoals.load(), tr::gLastResult.load(), double(tr::gSpotDistance.load()),
                tr::gRosterSerial.load(), tr::gTakerId.load(), tr::gHideActors.load() ? 1 : 0);
  return env->NewStringUTF(ufg::ModifiedUtf8((std::string(head) + taker)).c_str());
}
// "id|name|role|shot|power;..." of the training team (taker picker).
extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_UFGActivity_nativeTrainingRoster(
    JNIEnv* env, jclass) {
  std::string roster;
  {
    std::lock_guard<std::mutex> lock(ufg::training::gTextMutex);
    roster = ufg::training::gRoster;
  }
  return env->NewStringUTF(ufg::ModifiedUtf8(roster).c_str());
}
// Monotonic count of presented 3D frames; UFGSurface derives the real FPS.
extern "C" JNIEXPORT jint JNICALL Java_org_libsdl_app_UFGActivity_nativeFrameCount(JNIEnv*,
                                                                                    jclass) {
  return static_cast<jint>(ufg::presentedFrames.load(std::memory_order_relaxed));
}
// Diagnostic builds only (-DUFG_PERF_OVERLAY=1); empty string otherwise.
extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_UFGActivity_nativePerfOverlay(JNIEnv* env,
                                                                                       jclass) {
  return env->NewStringUTF(ufg::ModifiedUtf8(ufg::metrics::OverlayText()).c_str());
}
extern "C" JNIEXPORT jboolean JNICALL Java_org_libsdl_app_UFGActivity_nativeGameplay(JNIEnv*,
                                                                                     jclass) {
  return blunted::TouchGamepad::IsGameplayMode();
}
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeGraphics(JNIEnv*, jclass,
                                                                                 jint fps,
                                                                                 jint quality) {
  ufg::targetFps.store(fps == 30 ? 30 : 60);
  ufg::graphicsQuality.store(std::clamp(static_cast<int>(quality), 0, 2));
}
extern "C" JNIEXPORT jfloat JNICALL Java_org_libsdl_app_UFGActivity_nativeShotPower(JNIEnv*,
                                                                                    jclass) {
  return ufg::room::Guest() && ufg::room::Active() ? ufg::room::guestPower.load()
                                                   : ufg::shotPower.load();
}
extern "C" JNIEXPORT jint JNICALL Java_org_libsdl_app_UFGActivity_nativeControlState(JNIEnv*,
                                                                                     jclass) {
  if (ufg::room::Guest() && ufg::room::Active())
    return ufg::room::connected && !ufg::room::lost ? ufg::room::guestContext.load() : 0;
  return (ufg::mobilePlaying.load() ? 1 : 0) | (ufg::mobileDefending.load() ? 2 : 0) |
         (ufg::mobileClearance.load() ? 4 : 0) |
         // 2027.33: 8 = aimed corner (shows "Смена вида"), 16 = broadcast view chosen
         (ufg::SetPieceAimLive() && ufg::setPieceAimKind.load() == 1 ? 8 : 0) |
         (ufg::cornerViewWide.load() ? 16 : 0) |
         // 2027.60: a tap of Press reaches the ball now
         (ufg::tackleReady.load() ? 32 : 0) |
         // ... and a slide reaches it cleanly
         (ufg::slideReady.load() ? 64 : 0);
}
extern "C" JNIEXPORT void JNICALL
Java_org_libsdl_app_UFGActivity_nativePlayerMarker(JNIEnv* env, jclass, jfloatArray output) {
  if (!output || env->GetArrayLength(output) < 4)
    return;
  const jfloat values[4] = {ufg::markerX.load(), ufg::markerY.load(), ufg::markerHeadY.load(),
                            ufg::markerRadius.load()};
  env->SetFloatArrayRegion(output, 0, 4, values);
}
// 2027.11 minimap: copies the radar written by the render Put (see mobile_runtime.hpp).
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeRadar(JNIEnv* env, jclass,
                                                                            jfloatArray output) {
  if (!output)
    return;
  std::array<float, 3 + 3 * 26> copy;
  {
    std::lock_guard<std::mutex> lock(ufg::radarMutex);
    copy = ufg::radar;
  }
  const jsize n = std::min<jsize>(env->GetArrayLength(output), jsize(copy.size()));
  env->SetFloatArrayRegion(output, 0, n, copy.data());
}
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeSnapshot(
    JNIEnv*, jclass, jfloat x, jfloat y, jint mask, jboolean gameplay, jfloat charge) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return;
  if (ufg::room::Guest() && ufg::room::Active()) {
    if (auto* touch = blunted::TouchGamepad::GetInstance())
      touch->SubmitSnapshot(x, y, static_cast<unsigned>(mask) & 0xffff, gameplay != 0, charge);
    ufg::room::QueueLocalInput({std::clamp(x, -1.f, 1.f), std::clamp(y, -1.f, 1.f),
                                std::isfinite(charge) ? std::clamp(charge, 0.f, 1.f) : 0.f,
                                static_cast<unsigned>(mask) & 0xffff, gameplay != 0});
    return;
  }
  std::lock_guard<std::mutex> lock(inputMutex);
  inputQueue.Push({std::clamp(x, -1.f, 1.f), std::clamp(y, -1.f, 1.f),
                   static_cast<unsigned int>(mask) & 0xffff, gameplay != 0,
                   std::isfinite(charge) ? std::clamp(charge, 0.f, 1.f) : 0.f, SDL_GetTicks()});
}
extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeBack(JNIEnv*, jclass,
                                                                             jboolean down) {
  SDL_Event event{};
  event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
  event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
  event.key.keysym.sym = SDLK_ESCAPE;
  event.key.keysym.scancode = SDL_SCANCODE_ESCAPE;
  SDL_PushEvent(&event);
}
