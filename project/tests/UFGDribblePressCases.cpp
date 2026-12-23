// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
static bool near(Vector3 a, Vector3 b) {
  return (a - b).GetLength() < .00001f;
}
static bool finite(Vector3 a) {
  return std::isfinite(a.coords[0]) && std::isfinite(a.coords[1]) && std::isfinite(a.coords[2]);
}
int main() {
  Match match;
  Team team, opposition;
  team.match = opposition.match = &match;
  opposition.id = 1;
  Player player, carrier, helper;
  player.team = helper.team = &team;
  carrier.team = &opposition;
  match.carrier = &player;
  team.selected = &player;
  HumanController human;
  human.match = &match;
  player.external = &human;
  MentalImage image{&match.ball};
  assert(AI_UseCloseTouchControl(&player) && !AI_UseCloseTouchControl(nullptr));
  match.pause = true;
  assert(!AI_UseCloseTouchControl(&player));
  match.pause = false;
  match.set = true;
  assert(!AI_UseCloseTouchControl(&player));
  match.set = false;
  match.retainer = &carrier;
  assert(!AI_UseCloseTouchControl(&player));
  match.retainer = nullptr;
  human.device.type = e_HIDeviceType_Gamepad;
  assert(!AI_UseCloseTouchControl(&player));
  human.device.type = e_HIDeviceType_Touch;
  human.actionMode = 2;
  assert(!AI_UseCloseTouchControl(&player));
  human.actionMode = 0;
  human.hasDevice = false;
  assert(!AI_UseCloseTouchControl(&player));
  human.hasDevice = true;
  match.ball.position.coords[2] = .6f;
  assert(!AI_UseCloseTouchControl(&player));
  match.ball.position = Vector3(0, -1.36f, .11f);
  assert(!AI_UseCloseTouchControl(&player));
  match.ball.position = Vector3(0, -.5f, .11f);
  Vector3 direction, look;
  float speed;
  int analog = 0;
  for (int degree = 0; degree < 360; degree += 15)
    for (int step = 0; step <= 100; step++) {
      const Vector3 stick = Vector3(0, -1, 0).GetRotated2D(degree * pi / 180.f);
      const float request = step * .078f;
      AI_GetBallControlMovement(&image, &player, stick, request, direction, speed, look);
      assert(finite(direction) && std::fabs(direction.GetLength() - 1) < .0001f &&
             std::fabs(speed - request) < .0001f && image.lastPrediction == 220);
      // Aligned input remains direct; reversals first step onto the own ball.
      if (stick.GetDotProduct(Vector3(0, -1, 0)) > .93937f)
        assert(direction.GetDotProduct(stick) > .88f);
      else
        assert(direction.GetDotProduct(Vector3(0, -1, 0)) > 0.f);
      analog++;
    }
  player.external = nullptr;
  for (float distance : {.1f, .3f, .5f, 1.f, 3.f})
    for (float request : {0.f, 3.1f, 4.8f, 7.8f}) {
      match.ball.position = Vector3(0, -distance, .11f);
      Vector3 od, ol;
      float os;
      AI_GetBallControlMovement(&image, &player, Vector3(1, 0, 0), request, direction, speed, look);
      OldBallControlMovement(&image, &player, Vector3(1, 0, 0), request, od, os, ol);
      assert(near(direction, od) && near(look, ol) && speed == os);
    }
  player.external = &human;
  match.ball.position = Vector3(0, -.5f, .11f);
  Clip clip;
  Anim animation;
  animation.anim = &clip;
  SpatialState spatial;
  float xr = 0, yr = 0, ox = 0, oy = 0;
  human.direction = Vector3(1, 0, 0);
  human.speed = 3.5f;
  auto touch = [&](bool prior) {
    return prior ? OldBallControlVector(&match.ball, &player, Vector3(0), 0, 0,
                                        Vector3(0, -3.5f, 0), &animation, animation.frameNum,
                                        spatial, Vector3(0), ox, oy, 0)
                 : GetBallControlVector(&match.ball, &player, Vector3(0), 0, 0,
                                        Vector3(0, -3.5f, 0), &animation, animation.frameNum,
                                        spatial, Vector3(0), xr, yr, 0);
  };
  Vector3 oldTouch = touch(true), newTouch = touch(false);
  assert(newTouch.coords[0] > .25f && std::fabs(oldTouch.coords[0]) < .0001f);
  int contacts = 0;
  for (int frame : {3, 55})
    for (bool external : {false, true})
      for (bool possession : {false, true})
        for (float distance : {.2f, .5f, 1.f, 1.4f})
          for (float height : {.11f, .7f})
            for (float pace : {0.f, 3.5f, 5.f, 8.f}) {
              animation.frameNum = frame;
              player.external = external ? &human : nullptr;
              player.possession = possession;
              match.ball.position = Vector3(0, -distance, height);
              human.speed = pace;
              clip.outgoing = pace;
              animation.originatingCommand.desiredVelocityFloat = pace;
              human.direction = Vector3(1, 0, 0);
              Vector3 n = touch(false), o = touch(true);
              assert(finite(n) && std::isfinite(xr) && std::isfinite(yr));
              if (!AI_UseCloseTouchControl(&player))
                assert(near(n, o) && std::fabs(xr - ox) < .00001f && std::fabs(yr - oy) < .00001f);
              contacts++;
            }
  player.external = &human;
  player.possession = true;
  clip.outgoing = 3.5f;
  human.speed = 3.5f;
  human.direction = Vector3(0, -1, 0);
  animation.originatingCommand.desiredVelocityFloat = 3.5f;
  match.ball.position = Vector3(0, -.5f, .11f);
  animation.frameNum = 3;
  player.opponentDistance = .6f;
  newTouch = touch(false);
  oldTouch = touch(true);
  assert(newTouch.GetLength() < oldTouch.GetLength());
  std::printf(
      "Measured close contact under pressure: old %.4f m/s, new %.4f m/s (fixture, not phone).\n",
      oldTouch.GetLength(), newTouch.GetLength());
  player.possession = false;
  match.carrier = &carrier;
  human.defence = 1;
  assert(AI_IsActivePressure(&player) && !AI_IsActivePressure(nullptr));
  human.defence = 0;
  assert(!AI_IsActivePressure(&player));
  human.defence = 2;
  assert(!AI_IsActivePressure(&player));
  human.defence = 1;
  team.possession = true;
  assert(!AI_IsActivePressure(&player));
  team.possession = false;
  match.pause = true;
  assert(!AI_IsActivePressure(&player));
  match.pause = false;
  match.set = true;
  assert(!AI_IsActivePressure(&player));
  match.set = false;
  helper.possession = false;
  team.controller.helper = &helper;
  team.controller.end = 1001;
  assert(AI_IsActivePressure(&helper));
  team.controller.end = 1000;
  assert(!AI_IsActivePressure(&helper));
  team.controller.end = 1001;
  team.humans = 0;
  assert(!AI_IsActivePressure(&helper));
  team.humans = 1;
  direction = Vector3(1, 0, 0);
  speed = 1;
  PressMovement(&image, &player, Vector3(0), 1, 0, 1, direction, speed);
  assert(std::fabs(speed - player.maxSpeed) < .00001f && direction.coords[1] < -.99f);
  human.defence = 0;
  speed = 1;
  PressMovement(&image, &player, Vector3(0), 1, 0, 1, direction, speed);
  assert(speed == 1);
  human.defence = 1;
  player.maxSpeed = 4.5f;
  PressMovement(&image, &player, Vector3(0), 1, 8, 8, direction, speed);
  assert(speed <= 4.5f);
  player.maxSpeed = 7.8f;
  match.ball.position = Vector3(0, -.2f, .11f);
  speed = 1;
  PressMovement(&image, &player, Vector3(0), 1, 0, 1, direction, speed);
  assert(speed == 1);
  match.ball.position = Vector3(0, -1, 2);
  speed = 1;
  PressMovement(&image, &player, Vector3(0), 1, 0, 1, direction, speed);
  assert(speed == 1);
  match.ball.position = Vector3(0, -.5f, .11f);
  PlayerController control{&player, &team, &match};
  PlayerCommandQueue queue;
  control._BallControlCommand(queue, false, false, false, false);
  assert(queue.size() == 1 && queue[0].desiredFunctionType == e_FunctionType_BallControl);
  queue.clear();
  human.defence = 0;
  control._BallControlCommand(queue, false, false, false, false);
  assert(queue.empty());
  human.defence = 1;
  control.duel = .059f;
  control._BallControlCommand(queue, false, false, false, false);
  assert(queue.empty());
  control.duel = .06f;
  control._BallControlCommand(queue, false, false, false, false);
  assert(queue.size() == 1);
  queue.clear();
  control._InterfereCommand(queue, true);
  assert(queue.size() == 1 &&
         queue[0].desiredDirection.GetDotProduct(Vector3(.25f, -.75f, 0).GetNormalized()) >
             .9999f &&
         queue[0].desiredVelocityFloat >= walkVelocity);
  queue.clear();
  player.maxSpeed = 4.5f;
  control._InterfereCommand(queue, true);
  assert(queue.size() == 1 && queue[0].desiredVelocityFloat == 4.5f);
  player.maxSpeed = 7.8f;
  queue.clear();
  match.retainer = &carrier;
  control._InterfereCommand(queue, true);
  assert(queue.empty());
  match.retainer = nullptr;
  Humanoid body{&player, &team, &match, &animation};
  body.Tackle();
  assert(team.last == e_TouchType_Intentional_Nonkicked && match.stats.touches == 1 &&
         match.ball.touches == 1 && match.ball.movement.coords[2] >= .04f &&
         match.ball.movement.coords[2] <= .22f);
  match.ball.movement = Vector3(0);
  human.defence = 0;
  body.Tackle();
  Vector3 inactive = match.ball.movement;
  match.ball.movement = Vector3(0);
  body.OldTackle();
  assert(near(inactive, match.ball.movement) && team.last == e_TouchType_Accidental &&
         match.stats.touches == 1);
  human.defence = 1;
  match.ball.position.coords[2] = 1;
  body.Tackle();
  assert(team.last == e_TouchType_Accidental && match.stats.touches == 1);
  match.ball.position.coords[2] = .11f;
  body.bumpyRideBias = 1;
  body.currentBallVec = Vector3(2, 3, 4);
  body.Tackle();
  assert(near(match.ball.movement, body.currentBallVec));
  body.bumpyRideBias = 0;
  match.ball.movement = Vector3(0);
  assert(Shoulder(&match, &player, &carrier) > .38f && Shoulder(&match, &carrier, &player) < -.38f);
  assert(std::fabs(Shoulder(&match, &player, &carrier) + Shoulder(&match, &carrier, &player)) <
         .00001f);
  human.defence = 0;
  assert(Shoulder(&match, &player, &carrier) == -.4f);
  human.defence = 1;
  match.ball.position = Vector3(10, 0, .11f);
  assert(Shoulder(&match, &player, &carrier) == -.4f);
  match.ball.position = Vector3(0, -.5f, .11f);
  player.possession = true;
  animation.functionType = e_FunctionType_Movement;
  animation.frameNum = 3;
  animation.touchFrame = -1;
  animation.originatingCommand.desiredFunctionType = e_FunctionType_Movement;
  PlayerCommand command;
  command.desiredFunctionType = e_FunctionType_BallControl;
  command.desiredDirection = Vector3(0, -1, 0);
  command.desiredVelocityFloat = 3.5f;
  match.time = 200;
  player.lastTouch = 0;
  assert(body.CanRequeue(command, e_InterruptAnim_ReQueue) &&
         !body.OldCanRequeue(command, e_InterruptAnim_ReQueue));
  match.time = 100;
  assert(!body.CanRequeue(command, e_InterruptAnim_ReQueue));
  animation.touchFrame = 6;
  animation.frameNum = 3;
  match.time = 200;
  assert(!body.CanRequeue(command, e_InterruptAnim_ReQueue));
  animation.touchFrame = -1;
  player.external = nullptr;
  assert(body.CanRequeue(command, e_InterruptAnim_ReQueue) ==
         body.OldCanRequeue(command, e_InterruptAnim_ReQueue));
  player.external = &human;
  struct Entry {
    int mobilePlayerID;
    Vector3 position;
    Quaternion rotation;
  };
  std::vector<Entry> entries{{1, Vector3(5, 6, 0), QUATERNION_IDENTITY},
                             {1, Vector3(5, 6, 0), QUATERNION_IDENTITY},
                             {2, Vector3(8, 6, 0), QUATERNION_IDENTITY}};
  ufg::MarkerVertices vertices;
  int markerCases = 0;
  for (int degree = 0; degree < 360; degree += 15) {
    Vector3 stick = Vector3(1, 0, 0).GetRotated2D(degree * pi / 180.f);
    assert(ufg::BuildMobileMarkerVertices(entries, 1, 2, -1, false, 0, 1.f,
                                          ufg::PackMarkerStick(stick.coords[0], stick.coords[1]),
                                          vertices) == 96);
    Vector3 forward((vertices[2 * 8] - vertices[1 * 8]) / 1.9f,
                    (vertices[2 * 8 + 1] - vertices[1 * 8 + 1]) / 1.9f, 0);
    assert(near(forward, stick));
    assert(vertices[5] == .14f && vertices[7] == 1 && vertices[48 + 5] == 1 &&
           vertices[48 + 7] == .18f);
    markerCases++;
  }
  assert(ufg::BuildMobileMarkerVertices(entries, 1, 1, -1, true, 1, 1.f, 0, vertices) == 48 &&
         vertices[5] == .12f && vertices[6] == .92f);
  entries[0].rotation.SetAngleAxis(pi * .5f, Vector3(0, 0, 1));
  entries[1].rotation = entries[0].rotation;
  assert(ufg::BuildMobileMarkerVertices(entries, 1, -1, -1, false, 0, 1.f, ufg::PackMarkerStick(.059f, 0),
                                        vertices) == 48);
  assert(std::fabs((vertices[16] - vertices[8]) / 1.9f - 1) < .0001f);
  assert(ufg::BuildMobileMarkerVertices(
             entries, 1, -1, -1, true, 2, 1.f,
             ufg::PackMarkerStick(std::numeric_limits<float>::quiet_NaN(), 0), vertices) == 48 &&
         vertices[7] == 1);
  assert(ufg::BuildMobileMarkerVertices(entries, 99, -1, -1, false, 0, 1.f, 0, vertices) == 0);
  assert(ufg::BuildMobileMarkerVertices(entries, -1, -1, -1, false, 0, 1.f, 0, vertices) == 0);
  // 2027.60: the next man for the Switch button; a man out of breath has an amber ring.
  assert(ufg::BuildMobileMarkerVertices(entries, 1, -1, 2, true, 0, 1.f, 0, vertices) == 96 &&
         vertices[5] < 1.f && vertices[48 + 5] > 2.f);
  assert(ufg::BuildMobileMarkerVertices(entries, 1, 2, 2, true, 0, 0.f, 0, vertices) == 96 &&
         vertices[5] == 1.f && vertices[6] == .58f && vertices[48 + 5] == 1.f);
  // Execute the actual retarget and collision gates, not copies of their policy.
  player.external = &human;
  player.possession = true;
  human.actionMode = 0;
  human.device.type = e_HIDeviceType_Touch;
  human.direction = Vector3(1, 0, 0);
  match.play = true;
  match.pause = false;
  match.set = false;
  match.retainer = nullptr;
  match.lastTouchPlayer = &player;
  match.time = 1000;
  player.lastTouch = 800;
  animation.functionType = e_FunctionType_Movement;
  animation.frameNum = 3;
  animation.touchFrame = -1;
  animation.originatingCommand.desiredDirection = Vector3(0, -1, 0);
  body.spatialState.position = Vector3(0);
  body.spatialState.movement = Vector3(0);
  match.ball.position = Vector3(0, -.5f, .11f);
  match.ball.movement = Vector3(0, -3, 0);
  assert(!body.MobileMovementRetarget());
  match.ball.position = Vector3(0, -.1f, .11f);
  match.ball.movement = Vector3(0);
  assert(body.MobileMovementRetarget());
  match.ball.position = Vector3(0, -.5f, .11f);
  player.possession = false;
  match.lastTouchPlayer = &carrier;
  assert(body.MobileMovementRetarget());
  player.possession = true;
  match.lastTouchPlayer = &player;
  match.ball.movement = Vector3(0, -3, 0);
  int pickupCases = 0;
  for (int age : {100, 159, 160, 200, 450, 451, 1500})
    for (float distance : {.5f, .919f, .921f})
      for (float height : {.11f, .51f}) {
        player.lastTouch = match.time - age;
        match.ball.position = Vector3(0, -distance, height);
        player.pickupTriggers = 0;
        body.MaybePickup();
        assert((player.pickupTriggers > 0) ==
               (age >= 160 && age <= 450 && distance < .92f && height <= .5f));
        pickupCases++;
      }
  player.lastTouch = 800;
  match.ball.position = Vector3(0, -.5f, .11f);
  for (int mode = 0; mode < 6; mode++) {
    player.pickupTriggers = 0;
    if (mode == 0)
      human.actionMode = 2;
    if (mode == 1)
      human.device.type = e_HIDeviceType_Gamepad;
    if (mode == 2)
      match.lastTouchPlayer = &carrier;
    if (mode == 3)
      match.pause = true;
    if (mode == 4)
      match.set = true;
    if (mode == 5)
      body.pickupOpponentBias = 1;
    body.MaybePickup();
    assert(player.pickupTriggers == 0);
    human.actionMode = 0;
    human.device.type = e_HIDeviceType_Touch;
    match.lastTouchPlayer = &player;
    match.pause = false;
    match.set = false;
    body.pickupOpponentBias = 0;
    pickupCases++;
  }
  std::printf(
      "PASS turn recovery: actual movement-retarget ownership/foot-distance gates; %d actual collision cases across cooldown, radius, ball height, opponent contact, recovery action, device, pause and set piece.\n",
      pickupCases);
  std::printf(
      "PASS exact production dribble/pressure: %d analog direction/pace cases, %d contact/AI/reception comparisons; live guards, pressure command/contact/shoulder symmetry, protected contact frames; %d marker directions, attack/defence/helper colours and duplicate suppression.\n",
      analog, contacts, markerCases);
  VerifyPowerPress();
}
