// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace ufg {
struct CameraPoint {
  float x = 0, y = 0, z = 0;
};
// Calibrated against the user's connected-phone Wide Dynamic reference:
// low sideline perspective, about 22 degrees at midfield, readable actors.
// UFG 2026.21: lower, tighter "TV gantry" framing (players read ~25% larger).
constexpr float kLensHeightMin = 11.5f, kLensHeightDefault = 14.5f, kLensHeightMax = 18.5f;
constexpr float kLensDistanceMin = 32.f, kLensDistanceDefault = 37.f, kLensDistanceMax = 44.f;
constexpr float kLensFovMin = 21.f, kLensFovDefault = 24.f, kLensFovMax = 30.f;
struct BroadcastLens {
  float distance = kLensDistanceDefault, height = kLensHeightDefault, fov = kLensFovDefault, yaw = 8;
};
struct BroadcastFrame {
  CameraPoint position, focus;
  float fov = 31.f, pitch = 26, zoom = 0, standLimit = -54, aerial = 0, yaw = 0;
};
inline float CameraSmoothStep(float a, float b, float v) {
  float t = std::clamp((v - a) / (b - a), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}
inline float CameraSlider(float value, float anchor, float low, float middle, float high) {
  value = std::clamp(value, 0.f, 1.f);
  return value <= anchor ? low + (middle - low) * value / anchor
                         : middle + (high - middle) * (value - anchor) / (1.f - anchor);
}
inline float CameraStandY(float desired, float stand, float outside) {
  // Difference of smooth positive parts: bounded at BOTH ends. Sequential
  // smooth-max/min steps can push the longer lens back through the stand limit.
  const float edge = desired - stand, range = outside - stand;
  return std::clamp(stand + .5f * (range + std::sqrt(edge * edge + 4.f) -
                                   std::sqrt((edge - range) * (edge - range) + 4.f)),
                    stand, outside);
}
inline BroadcastLens DynamicWideLens(float zoom, float height, float fov,
                                     float angleFactor = .25f) {
  return {CameraSlider(zoom, .36f, kLensDistanceMin, kLensDistanceDefault, kLensDistanceMax),
          CameraSlider(height, .30f, kLensHeightMin, kLensHeightDefault, kLensHeightMax),
          CameraSlider(fov, .46f, kLensFovMin, kLensFovDefault, kLensFovMax),
          CameraSlider(angleFactor, .25f, 0.f, 8.f, 12.f)};
}
class DynamicWideCamera {
  struct Spring {
    float value = 0, velocity = 0;
    void Reset(float target) {
      value = target;
      velocity = 0;
    }
    float Step(float target, float dt, float smoothTime) {
      const float omega = 2.f / smoothTime, offset = value - target, c = velocity + omega * offset,
                  e = std::exp(-omega * dt);
      value = target + (offset + c * dt) * e;
      velocity = (velocity - omega * c * dt) * e;
      return value;
    }
  } x, y, focusZ, distance, height, fov, yaw, attack, aerialSpring;
  bool initialized = false;
  std::uint64_t previousTime = 0;

public:
  void Reset() { initialized = false; }
  BroadcastFrame Update(CameraPoint ball, CameraPoint velocity, float attackDirection, bool inPlay,
                        std::uint64_t now, float aspect, const BroadcastLens& lens,
                        float halfLength = 52.5f, float halfWidth = 34.f) {
    constexpr float radians = 3.14159265358979323846f / 180.f;
    aspect = std::clamp(aspect, 1.25f, 3.2f);
    const bool inside =
        std::fabs(ball.x) <= halfLength + .12f && std::fabs(ball.y) <= halfWidth + .12f;
    ball.x = std::clamp(ball.x, -halfLength, halfLength);
    ball.y = std::clamp(ball.y, -halfWidth, halfWidth);
    ball.z = std::clamp(ball.z, 0.f, 8.f);
    const float dt = initialized && now >= previousTime
                         ? std::min(float(now - previousTime) * .001f, .10f)
                         : 0.f;
    const bool cut = !initialized || now < previousTime || now - previousTime > 250;
    previousTime = now;
    const float desiredAttack = inside && inPlay ? std::clamp(attackDirection, -1.f, 1.f) : 0.f;
    if (cut)
      attack.Reset(desiredAttack);
    else
      attack.Step(desiredAttack, dt, .42f);
    const float wantedAerial = inside && inPlay ? CameraSmoothStep(2.f, 8.f, ball.z) : 0.f;
    const float box = CameraSmoothStep(halfLength - 25.f, halfLength - 8.f, std::fabs(ball.x));
    const float wantedYaw = -std::copysign(box * std::clamp(lens.yaw, 0.f, 12.f), ball.x);
    const float wantedHeight =
        std::min(kLensHeightMax + 1.5f,
                 std::clamp(lens.height, kLensHeightMin, kLensHeightMax) + 1.5f * wantedAerial);
    const float wantedDistance = std::clamp(lens.distance, kLensDistanceMin, kLensDistanceMax);
    const float fast = CameraSmoothStep(8.f, 30.f, std::hypot(velocity.x, velocity.y));
    // Keep the near wing towards the lower image margin rather than parking
    // the lens on top of the carrier. This leaves central midfield in view.
    CameraPoint wanted{ball.x, ball.y * .85f, .6f + ball.z * .45f * wantedAerial};
    // Bound look-ahead by the available image width, especially on 4:3 screens
    // at the near touchline. This changes the spring target, never its output.
    // Keep the eye on the near side, including play on the far wing. Without
    // this limit, following a winger can place the midfield behind the lens.
    const float stand = -halfWidth - 20.f, outside = -halfWidth - 6.f;
    const float eyeY = CameraStandY(wanted.y - wantedDistance, stand, outside);
    const float horizontal = wanted.y - eyeY;
    const float vertical = wantedHeight - wanted.z, slant = std::hypot(horizontal, vertical);
    const float playerDepth =
        (ball.y - eyeY) * horizontal / slant + (wantedHeight - 2.2f) * vertical / slant;
    const float coverageFov =
        2.f * std::atan(16.5f / (std::max(12.f, playerDepth) * std::max(aspect, 16.f / 9.f))) /
        radians;
    // A far-side carrier is much deeper than the supporting central line.
    // Size that line separately so a wide view at the ball cannot still crop
    // the nearer striker or midfielders out of the bottom/side margins.
    const float supportDepth =
        (-6.f - eyeY) * horizontal / slant + (wantedHeight - 2.2f) * vertical / slant;
    const float supportFov =
        2.f * std::atan(14.5f / (std::max(12.f, supportDepth) * std::max(aspect, 16.f / 9.f))) /
        radians;
    const float pitch = std::atan2(vertical, horizontal);
    const float ballPitch = std::atan2(wantedHeight - .6f, ball.y - eyeY);
    const float midfieldPitch = std::atan2(wantedHeight - 1.f, -6.f - eyeY);
    const float verticalContext =
        2.f * std::max(std::fabs(ballPitch - pitch), std::fabs(midfieldPitch - pitch)) / radians +
        4.f;
    const float sliderFov = 2.f *
                            std::atan(std::tan(std::clamp(lens.fov, kLensFovMin, kLensFovMax) * radians * .5f) *
                                      std::hypot(wantedDistance, vertical) / slant) /
                            radians;
    // UFG 2026.21.4: far-side play. The lens stays on the near gantry, so a ball on the far
    // touchline is ~70 m away; widening the shot to keep central midfield in view shrank the
    // players to ~55% of their midfield size and filled the frame with stands. Like a TV
    // operator, zoom in instead: keep the players near their midfield screen size (~9.4% of
    // the image height) and stop insisting on the near support line.
    const float far = CameraSmoothStep(2.f, 22.f, ball.y);
    const float sizeFov = 2.f * std::atan(9.4f / std::max(12.f, slant)) / radians;
    const float contextFov = std::max(supportFov, verticalContext);
    const float wantedFov = std::clamp(
        std::max({sliderFov, coverageFov, contextFov + (sizeFov - contextFov) * far}),
        20.f - 6.5f * far, 56.f);
    const float halfImageWidth = slant * std::tan(wantedFov * radians * .5f) * aspect;
    // Reserve space for the nearby passing options before adding possession
    // bias. A lower lens must not leave the carrier alone at the near sideline.
    const float nearOptionDepth = std::max(1.f, playerDepth - 5.f * horizontal / slant);
    const float optionHalfWidth = nearOptionDepth * std::tan(wantedFov * radians * .5f) * aspect;
    const float possessionLead = std::clamp(optionHalfWidth * .90f - 6.5f, 0.f, 2.f);
    // Keep the carrier close to image centre. The previous 7m possession bias
    // framed too much behind a run; velocity prediction still opens a pass.
    if (inside && inPlay) {
      wanted.x -= attack.value * (1.8f + possessionLead);
      wanted.x += std::clamp(velocity.x * .20f, -4.8f, 4.8f);
      wanted.y += std::clamp(velocity.y * .20f, -4.8f, 4.8f);
    }
    const float leadLimit = halfImageWidth * .70f;
    wanted.x = std::clamp(wanted.x, ball.x - leadLimit, ball.x + leadLimit);
    wanted.x = std::clamp(wanted.x, -halfLength + 2.f, halfLength - 2.f);
    wanted.y = std::clamp(wanted.y, -halfWidth, halfWidth);
    if (cut) {
      x.Reset(wanted.x);
      y.Reset(wanted.y);
      focusZ.Reset(wanted.z);
      height.Reset(wantedHeight);
      distance.Reset(wantedDistance);
      fov.Reset(wantedFov);
      yaw.Reset(wantedYaw);
      aerialSpring.Reset(wantedAerial);
      initialized = true;
    } else {
      x.Step(wanted.x, dt, .38f - .16f * fast);
      y.Step(wanted.y, dt, .40f - .18f * fast);
      focusZ.Step(wanted.z, dt, .40f);
      height.Step(wantedHeight, dt, .60f);
      distance.Step(wantedDistance, dt, .60f);
      fov.Step(wantedFov, dt, 1.40f);
      yaw.Step(wantedYaw, dt, .60f);
      aerialSpring.Step(wantedAerial, dt, .40f);
    }
    // Stay in front of the upper tier, whose concourse starts at |Y|=58.8m.
    // Near-side play changes the look-down angle instead of entering concrete.
    const float standLimit = -halfWidth - 20.f, heading = yaw.value * radians;
    auto compose = [&]() {
      CameraPoint focus{x.value, y.value, focusZ.value};
      const float outside = -halfWidth - 6.f;
      const float cameraY =
          CameraStandY(focus.y - distance.value * std::cos(heading), standLimit, outside);
      const float cameraX = focus.x + (focus.y - cameraY) * std::tan(heading);
      const float horizontal = std::hypot(cameraX - focus.x, cameraY - focus.y);
      BroadcastFrame frame;
      frame.position = {cameraX, cameraY, height.value};
      frame.focus = focus;
      frame.fov = fov.value;
      frame.pitch = std::atan2(height.value - focus.z, horizontal) / radians;
      frame.zoom = box;
      frame.standLimit = standLimit;
      frame.aerial = aerialSpring.value;
      frame.yaw = yaw.value;
      return frame;
    };
    auto frame = compose();
    // This is the same basis as the engine's yaw * tilt camera matrix. Only
    // intervene when a live ball crosses the safe image margin; keep the eye
    // height, stand clearance and lens untouched during aerial tracking.
    auto project = [&](const BroadcastFrame& f) {
      const float pitch = f.pitch * radians, dx = ball.x - f.position.x, dy = ball.y - f.position.y,
                  dz = ball.z - f.position.z;
      const float forward = dy * std::cos(heading) - dx * std::sin(heading);
      const float depth = forward * std::cos(pitch) - dz * std::sin(pitch),
                  vertical = forward * std::sin(pitch) + dz * std::cos(pitch);
      const float scale = std::max(.01f, depth) * std::tan(f.fov * radians * .5f);
      return CameraPoint{(dx * std::cos(heading) + dy * std::sin(heading)) / (scale * aspect),
                         vertical / scale, depth};
    };
    const auto point = project(frame);
    const bool visible = point.z > 0 && std::fabs(point.x) < .95f && std::fabs(point.y) < .95f;
    if (inside && inPlay && !visible) {
      if (std::fabs(point.x) >= .95f) {
        const float scale = point.z * std::tan(frame.fov * radians * .5f) * aspect;
        x.value += (point.x - std::clamp(point.x, -.949f, .949f)) * scale / std::cos(heading);
        frame = compose();
      }
      const auto corrected = project(frame);
      if (std::fabs(corrected.y) >= .95f) {
        const float dx = ball.x - frame.position.x, dy = ball.y - frame.position.y;
        const float forward = dy * std::cos(heading) - dx * std::sin(heading);
        const float ballPitch = std::atan2(frame.position.z - ball.z, forward);
        const float allowed = std::atan(std::tan(frame.fov * radians * .5f) * .949f);
        const float pitch = ballPitch + std::copysign(allowed, corrected.y);
        const float horizontal =
            std::hypot(frame.position.x - frame.focus.x, frame.position.y - frame.focus.y);
        focusZ.value = height.value - horizontal * std::tan(pitch);
        frame = compose();
      }
    }
    return frame;
  }
};
}
