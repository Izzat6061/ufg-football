# V20.8 lower broadcast camera evidence

Requested calibration is now the default: 13.8m height, 28.5m arm, 20.5-degree vertical FOV and 3-degree maximum default yaw. Slider ranges are height 12.2–16.0m, arm 25.5–32.5m, FOV 19–22.5 degrees; a live high ball can add up to 1.5m of height. Existing critically damped springs and the smooth stand boundary remain in place.

Near the camera-side touchline, the stadium boundary necessarily shortens the camera arm. A bounded FOV adjustment within the requested 19–22.5-degree range preserves a passing lane; possession look-ahead reserves room for the closest passing options. Velocity lead remains capped at 4.8m with the original 0.24s coefficient. Only a live in-field ball outside the safe projected image margin invokes the minimal visibility guard. Its camera basis is validated through the engine's actual Matrix4 and Quaternion implementations. The vertical guard changes the focus, preserving the eye height and stadium clearance.

The prior 20m width assertion was incompatible with the requested lower/narrower lens at the near stand. It was replaced by a 16m minimum passing lane while retaining the independent, unchanged six-player fixture requirement on landscape phones and four-player requirement on 4:3. No visibility, acceleration or translation limits were weakened. This is a deliberate calibration change, not a claim that the same lens can retain its old width.

`verification_camera_v20_8.log` records:

- 3,672 static and 15,660 moving engine-matrix ball/head projections, all within the original `abs(ndc) < 0.95` margin. The moving set includes 2,160 new traversals of the actual 55m × 36m half-pitch to exercise the near-side FOV adjustment.
- Maximum 10ms translation 0.3532m against the original 0.50m limit; maximum acceleration 536.98m/s² against the original 600m/s² limit; alternating-possession maximum step 0.12064m against the original 0.30m limit.
- Additional angular continuity checks: maximum pitch/yaw step 0.2605 degrees per 10ms against 0.75; maximum FOV step 0.0185 degrees per 10ms against 0.10. The FOV test also requires a nonzero change, so a fixture that never enters the adjustment region cannot pass vacuously.
- 27 player-layout fixtures: at least six nearby players on landscape phones, four on 4:3, width at least 16.03m, default downward pitch at most 33.58 degrees, projected 1.8m player height 14.5–17.7%.
- 900 ball/player rays against the shipped stadium triangles with zero roof/stand intersections. The old behind-stand camera still reproduces a `tribune02` obstruction.
- A six-frame actual player mesh preview comparing V20.7's 17m camera to V20.8's 13.8m camera at identical fixture positions. The generated image was visually inspected and retains the passing options while showing larger bodies from a lower angle.

Artifacts: `project/verification/host/camera_v20_8_verified.exe`, `project/verification/host/camera_geometry_frames_v20_8.json`, `project/verification/camera_preview_v20_8/camera_comparison.png` and its `RESULT.txt`. Preview pitch is schematic; player mesh/material shaders and native camera outputs are real. This is fixture evidence, not phone gameplay footage or an FPS measurement. Exact 1.9× scaling, a fixed live player count, and far stands always occupying the upper 15% are not claimed.

Production change is limited to `broadcastcamera.hpp`. No match simulation, ball solver, pass/shot rules, models, stadium assets, goal timing or celebration code was edited by this camera change. `UFGBroadcastCameraTest.cpp` now exits directly on a failed assertion to avoid Windows' native crash dialog holding an executable open; all assertion conditions remain active. Immutable V20.7 history and scope manifests were not overwritten.
