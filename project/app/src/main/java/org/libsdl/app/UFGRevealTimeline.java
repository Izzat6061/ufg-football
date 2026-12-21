// UFG_MODIFIED_NOTICE: 20.14 deterministic, pause-safe player reveal choreography.
package org.libsdl.app;
final class UFGRevealTimeline {
  static final int CREST_IN = 720, CREST_OUT = 2300, STAGE = 3000, WALK = 3500, ARRIVE = 6500,
                   CLIP = 7000;
  final int clipDuration, settle, shut, card, end;
  private long started = -1, pausedAt = -1, pausedTotal;
  private volatile int inspected = -1;
  void inspectFrame(int time) {
    inspected = Math.max(0, Math.min(end - 1, time));
  }
  UFGRevealTimeline(int duration) {
    clipDuration = Math.max(1000, Math.min(16000, duration));
    settle = CLIP + clipDuration;
    shut = settle + 1150;
    card = shut + 650;
    end = card + 1650;
  }
  void start(long now) {
    if (started < 0)
      started = now;
  }
  void pause(long now) {
    if (started >= 0 && pausedAt < 0)
      pausedAt = now;
  }
  void resume(long now) {
    if (pausedAt >= 0) {
      pausedTotal += Math.max(0, now - pausedAt);
      pausedAt = -1;
    }
  }
  int elapsed(long now) {
    return inspected >= 0 ? inspected
        : started < 0
        ? 0
        : (int) Math.max(
              0, Math.min(end, (pausedAt >= 0 ? pausedAt : now) - started - pausedTotal));
  }
  boolean done(long now) {
    return started >= 0 && elapsed(now) >= end;
  }
  static float ease(float a, float b, float t) {
    float f = Math.max(0, Math.min(1, (t - a) / (b - a)));
    return f * f * (3 - 2 * f);
  }
  float crestAlpha(int t) {
    return ease(CREST_IN, 1150, t) * (1 - ease(CREST_OUT, 2880, t));
  }
  float shutter(int t) {
    return ease(shut, card, t);
  }
  float cardProgress(int t) {
    return ease(card, card + 850, t);
  }
  float walkProgress(int t) {
    return ease(WALK, ARRIVE, t);
  }
  float stageLight(int t) {
    return .025f + .975f * ease(3950, ARRIVE + 250, t);
  }
  float clipMix(int t) {
    return ease(CLIP - 260, CLIP + 200, t) * (1 - ease(settle, settle + 750, t));
  }
}
