// UFG_MODIFIED_NOTICE: 20.14 isolated one-player practice. Never writes match/career state.
package org.libsdl.app;
final class UFGTrainingState {
  static final float STEP = .01f, RADIUS = .11f, GRAVITY = 9.81f;
  volatile float inputX, inputY;
  volatile boolean sprint;
  private volatile float pendingShot = -1;
  private volatile boolean pendingReset;
  float x, z = 25, heading, velocityX, velocityZ, speed, travel, walkPhase, ballX, ballZ = 25.65f,
           ballY = RADIUS, ballVX, ballVZ, ballVY, shotTime = -1, time, cameraX, cameraZ = 25;
  private float accumulator;
  private boolean attached = true;
  int goals;
  boolean goalLatched;
  float goalAt = -10;
  void input(float x, float y) {
    inputX = Float.isFinite(x) ? x : 0;
    inputY = Float.isFinite(y) ? y : 0;
  }
  void shoot(float charge) {
    pendingShot = Math.max(.15f, Math.min(1, charge));
  }
  void reset() {
    pendingReset = true;
  }
  void stop() {
    input(0, 0);
    sprint = false;
    pendingShot = -1;
    accumulator = 0;
  }
  void advance(float elapsed) {
    if (!Float.isFinite(elapsed) || elapsed < 0)
      return;
    accumulator += Math.min(.1f, elapsed);
    while (accumulator >= STEP) {
      step();
      accumulator -= STEP;
    }
  }
  private static float clamp(float v, float a, float b) {
    return Math.max(a, Math.min(b, v));
  }
  private void step() {
    if (pendingReset) {
      pendingReset = false;
      x = 0;
      z = 25;
      velocityX = velocityZ = speed = travel = walkPhase = 0;
      heading = 0;
      ballX = 0;
      ballZ = 25.65f;
      ballY = RADIUS;
      ballVX = ballVZ = ballVY = 0;
      attached = true;
      goalLatched = false;
      shotTime = -1;
    }
    time += STEP;
    float ix = inputX, iy = inputY, n = (float) Math.hypot(ix, iy);
    if (n > 1) {
      ix /= n;
      iy /= n;
    }
    // Fixed camera axes: stick-up follows the view toward the far goal.
    float dx = -.8944272f * ix + .4472136f * iy, dz = .4472136f * ix + .8944272f * iy,
          target = sprint ? 6.8f : 3.3f;
    float response = 1 - (float) Math.exp(-11 * STEP);
    velocityX += (dx * target - velocityX) * response;
    velocityZ += (dz * target - velocityZ) * response;
    speed = (float) Math.hypot(velocityX, velocityZ);
    if (speed > .12f) {
      float desired = (float) Math.atan2(velocityX, velocityZ), d = desired - heading;
      while (d > Math.PI) d -= Math.PI * 2;
      while (d < -Math.PI) d += Math.PI * 2;
      heading += d * (1 - (float) Math.exp(-15 * STEP));
    }
    x = clamp(x + velocityX * STEP, -33, 33);
    z = clamp(z + velocityZ * STEP, -51.5f, 51.5f);
    travel += speed * STEP;
    walkPhase += speed * STEP / (1.5f + 1.3f * clamp((speed - 3.3f) / 3.5f, 0, 1));
    cameraX += (x - cameraX) * (1 - (float) Math.exp(-5 * STEP));
    cameraZ += (z - cameraZ) * (1 - (float) Math.exp(-5 * STEP));
    float sx = (float) Math.sin(heading), sz = (float) Math.cos(heading), charge = pendingShot;
    pendingShot = -1;
    if (charge >= 0 && Math.hypot(ballX - x, ballZ - z) < 1.65f && ballY < .65f) {
      attached = false;
      ballVX = sx * (13 + charge * 16);
      ballVZ = sz * (13 + charge * 16);
      ballVY = 1.3f + charge * 4.8f;
      shotTime = 0;
      goalLatched = false;
    }
    if (shotTime >= 0) {
      shotTime += STEP;
      if (shotTime > 1)
        shotTime = -1;
    }
    if (!attached && shotTime < 0 && !goalLatched && ballY < .32f
        && Math.hypot(ballX - x, ballZ - z) < .86f && Math.hypot(ballVX, ballVZ) < 8)
      attached = true;
    if (attached) {
      float lead = .56f + .12f * Math.min(1, speed / 6.8f);
      ballX = x + sx * lead;
      ballZ = z + sz * lead;
      ballY = RADIUS;
      ballVX = velocityX;
      ballVZ = velocityZ;
      ballVY = 0;
    } else {
      float oldZ = ballZ;
      ballX += ballVX * STEP;
      ballZ += ballVZ * STEP;
      ballY += ballVY * STEP;
      ballVY -= GRAVITY * STEP;
      if (ballY < RADIUS) {
        ballY = RADIUS;
        ballVY = Math.abs(ballVY) > .65f ? -ballVY * .46f : 0;
        float drag = (float) Math.exp(-1.1f * STEP);
        ballVX *= drag;
        ballVZ *= drag;
      } else {
        ballVX *= .9988f;
        ballVZ *= .9988f;
      }
      boolean crossing = (oldZ < 52.5f && ballZ >= 52.5f) || (oldZ > -52.5f && ballZ <= -52.5f);
      if (crossing && !goalLatched && Math.abs(ballX) < 3.55f && ballY < 2.33f) {
        goals++;
        goalAt = time;
        goalLatched = true;
      }
      if (Math.abs(ballZ) > 54.3f && Math.abs(ballX) < 3.7f) {
        ballZ = Math.copySign(54.3f, ballZ);
        ballVZ *= -.25f;
      }
      if (Math.abs(ballX) > 35) {
        ballX = Math.copySign(35, ballX);
        ballVX *= -.45f;
      }
      if (Math.abs(ballZ) > 56) {
        ballZ = Math.copySign(56, ballZ);
        ballVZ *= -.4f;
      }
    }
  }
}
