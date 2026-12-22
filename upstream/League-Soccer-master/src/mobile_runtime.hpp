// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <array>
#include <atomic>
#include <mutex>
#include <cstdint>
#include <string>
namespace blunted {
class Gui2WindowManager;
}
class TeamData;
namespace ufg {
inline std::atomic<uint64_t> worldFrames{0};
inline std::atomic<bool> mobilePlaying{false};
// 2027: true while the pre-match presentation (close-up camera) runs: players keep full detail.
inline std::atomic<bool> mobileCloseUps{false};
// Android menu Canvas completely covers the legacy 3D menu view.
inline std::atomic<bool> mobileOpaqueMenu{false};
// 2027.39: the match is paused under a menu (pause, squad, tactics): nothing moves, so after a
// few frames the stadium frame is kept on screen and the GPU is left to the menu (it re-rendered
// the frozen scene at 30 fps under the menu - the menu stuttered on mid-range phones).
inline std::atomic<bool> mobileFreezeFrame{false};
inline std::atomic<int> mobileFrozenFrames{0};
inline std::atomic<bool> resourceMaintenanceAllowed{true};
inline std::atomic<bool> mobileDefending{false};
inline std::atomic<bool> mobileClearance{false};
inline std::atomic<bool> mobileFullQuality{true};
inline std::atomic<unsigned int> renderError{0};
// UI preferences are published atomically; graphics resources are owned by the render thread.
inline std::atomic<int> targetFps{60};
// Frames presented by the 3D renderer (adaptive resolution in UFGSurface reads it).
inline std::atomic<unsigned int> presentedFrames{0};
inline std::atomic<int> graphicsQuality{1};  // 2: FullHD+MSAA, 1: 900p (default), 0: 720p
inline std::atomic<float> shotPower{0};      // read-only view of the original controller gauge
inline std::atomic<float> crowdTimeSeconds{0};
inline std::atomic<bool> crowdCelebration{false};
// 0 = calm (seated), ~.5-.8 = attack near a goal (some stand), 1 = goal/intro.
inline std::atomic<float> crowdExcitement{0};
// Goal net impact: where the ball is in the net, how hard it arrived (0..1)
// and when (crowdTimeSeconds clock). Read by the net vertex shader.
inline std::atomic<float> netImpactX{0}, netImpactY{0}, netImpactZ{0};
inline std::atomic<float> netImpactStrength{0}, netImpactStart{-100.f};
// Evening match under floodlights (chosen per match; config "match_lighting").
inline std::atomic<bool> eveningMatch{false};
// 2027.54 stadium atmosphere (mobile_atmosphere.cpp). matchImportance: MatchImportance of
// onthepitch/mobiletifo.hpp; tifoStart: when the banner starts to rise (crowdTimeSeconds clock);
// stadiumCloth: flags are drawn (a match with a crowd); flagBearersShown: before kick-off.
inline std::atomic<int> matchImportance{0};
inline std::atomic<float> tifoStart{1e9f};
inline std::atomic<bool> stadiumCloth{false}, flagBearersShown{false};
// The window surface is linear: shaders encode to sRGB themselves (no sRGB EGL surface).
inline std::atomic<bool> surfaceNeedsEncoding{false};
// Displayed ball position (render thread) for its ground shadow.
inline std::atomic<float> ballShownX{0}, ballShownY{0}, ballShownZ{-1.f};
inline std::atomic<int> crowdDetailColumns{0};
// 2026.21.13 rain intensity 0..1 for this match (0 = dry).
inline std::atomic<float> rainIntensity{0.f};  // actual cohort, not a changed UI preference
inline std::atomic<int> markerPlayer{-1};
inline std::atomic<std::uint64_t> markerStick{
    0};  // coherent XY snapshot; render thread never reads a controller
inline std::atomic<int> pressurePlayer{-1}, pressureHelper{-1}, pressureMode{0};
// 2026.21.8 pass guide: the last pass by the human side, drawn on the turf for 0.7 s
// (start on the crowdTimeSeconds clock; start < 0 = none).
inline std::atomic<float> passLineFromX{0}, passLineFromY{0}, passLineToX{0}, passLineToY{0},
    passLineStart{-10.f};
// 2027.33 aimed set piece taken by the human side (refreshed every tick while the taker aims,
// on the crowdTimeSeconds clock): kind 1 corner, 2 wide free kick. The pass-line atomics hold
// ball -> aim; the guide is drawn as a lofted cyan arc and, for a corner, the camera stands
// behind the flag unless the player switched back to the broadcast view ("Смена вида").
inline std::atomic<int> setPieceAimKind{0};
// 2027.37 turf: true = the ORIGINAL League Soccer pitch (procedural textures as on the desktop,
// plain sun/ambient lighting in mobile.frag, no UFG grade); false = the UFG turf (2026.21 -
// 2027.36). Read from config "ufg_turf" ("original" default, "ufg") when a match is built.
inline std::atomic<bool> turfOriginal{true};
// The original renderer's inputs for that turf, per frame (r3d_messages): the match's sun from
// Match::SetRandomSunParams (position, colour, radius) and postprocess.frag's fogScale.
inline std::atomic<float> origSunX{-12000.f}, origSunY{4000.f}, origSunZ{10000.f};
inline std::atomic<float> origSunR{1.26f}, origSunG{1.12f}, origSunB{1.4f}, origSunRadius{1e6f};
inline std::atomic<float> origFogScale{.5f}, origViewW{1280.f}, origViewH{720.f};
inline std::atomic<float> setPieceAimStamp{-10.f};
inline std::atomic<bool> cornerViewWide{false};
inline bool SetPieceAimLive() {
  return setPieceAimKind.load() > 0 && crowdTimeSeconds.load() - setPieceAimStamp.load() < .3f;
}
inline std::atomic<float> markerX{-1}, markerY{-1}, markerHeadY{-1}, markerRadius{0};
// 2027.11 radar (eFootball-like minimap): [count, ballX, ballY, then x, y, kind per player]
// in pitch metres; kind 0 home, 1 away, 2 the controlled player. Written in the render Put.
inline std::mutex radarMutex;
inline std::array<float, 3 + 3 * 26> radar{};
// Presentation only. The existing referee owns goals, clock and kickoff.
inline std::atomic<int> broadcastPhase{0};  // 1 celebration,2 reveal,3 replay,4 cover,5 return
inline std::atomic<unsigned int> broadcastStarted{0};
namespace ui {
void Process(blunted::Gui2WindowManager* manager);
void Publish(blunted::Gui2WindowManager* manager);
std::string Read();
void Command(int epoch, const std::string& id, const std::string& value);
void ApplyMobileLineup(TeamData* team);
}
}
