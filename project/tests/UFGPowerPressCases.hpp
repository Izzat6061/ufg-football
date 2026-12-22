// Run current production input and the actual final movement-command composition.
void VerifyPowerPress() {
  Match match;
  Team team, op;
  team.match = op.match = &match;
  op.id = 1;
  Player p, carrier;
  p.team = &team;
  carrier.team = &op;
  p.possession = false;
  p.speed = 0;
  match.carrier = &carrier;
  HumanController human;
  human.player = &p;
  human.match = &match;
  p.external = &human;
  human.defence = 1;
  team.selected = &p;
  MentalImage image{&match.ball};
  PlayerController control{&p, &team, &match};
  Vector3 direction;
  float speed;
  int count = 0;
  for (float pace : {4.5f, 7.f, 7.8f, 9.f})
    for (int degree = 0; degree < 360; degree += 10)
      for (float length : {0.f, .02f, .3f, 1.f}) {
        p.maxSpeed = pace;
        human.direction = Vector3(1, 0, 0).GetRotated2D(degree * pi / 180.f) * length;
        human.device.direction = human.direction;
        human._GetHidInput(direction, speed);
        // 2027.53: the stick sets the pace too; released, it is the full automatic press.
        const float asked =
            length > .05f ? ufg::PressStickVelocity(length, false, walkVelocity, pace) : pace;
        assert(std::fabs(speed - asked) < 1e-5f && std::fabs(direction.GetLength() - 1) < 1e-5f);
        if (length > .05f)
          assert(direction.GetDotProduct(human.direction.GetNormalized()) > .9999f);
        else
          assert(direction.coords[1] < -.9999f);
        control.inputDirection = direction;
        control.inputVelocityFloat = speed;
        PlayerCommandQueue queue;
        control.DirectPressCommand(&image, queue);
        assert(queue.size() == 1 && std::fabs(queue[0].desiredVelocityFloat - asked) < 1e-5f);
        auto direct = Vector3(0, -1, 0);
        auto stick = human.direction.GetNormalized(direct);
        // 2027.53: at the ball only while the stick points at it (20 degrees fully, nothing from
        // 38 degrees on); it was a fixed 38/55 % blend that pulled him off the stick.
        const float angle = std::acos(std::clamp(stick.GetDotProduct(direct), -1.f, 1.f));
        if (length <= .05f || angle < .34f)
          assert(queue[0].desiredDirection.GetDotProduct(direct) > .9999f);
        else if (angle > .67f)
          assert(queue[0].desiredDirection.GetDotProduct(stick) > .99999f);
        count++;
      }
  human.defence = 0;
  int preserved = 0;
  for (auto device : {e_HIDeviceType_Touch, e_HIDeviceType_Gamepad})
    for (float length : {0.f, .02f, .1f, .3f, 1.f})
      for (int degree = 0; degree < 360; degree += 10)
        for (int button : {-1, 0, 1, 2}) {
          human.device.type = device;
          human.direction = Vector3(1, 0, 0).GetRotated2D(degree * pi / 180.f) * length;
          human.device.direction = human.direction;
          for (auto& v : human.device.buttons)
            v = false;
          if (button >= 0)
            human.device.buttons[button] = true;
          Vector3 old;
          float before;
          human.Prior20_14HidInput(old, before);
          human._GetHidInput(direction, speed);
          assert((old - direction).GetLength() < 1e-6f && speed == before);
          preserved++;
        }
  for (auto& v : human.device.buttons)
    v = false;
  human.direction = Vector3(1, 0, 0);
  human.device.direction = human.direction;
  human._GetHidInput(direction, speed);
  assert(std::fabs(speed - 4.8f) < 1e-5f);
  human.device.type = e_HIDeviceType_Gamepad;
  human.defence = 1;
  human._GetHidInput(direction, speed);
  assert(std::fabs(speed - 4.8f) < 1e-5f);
  human.device.type = e_HIDeviceType_Touch;
  human.direction = Vector3(0, -1, 0);
  human.device.direction = human.direction;
  p.maxSpeed = 7.8f;
  Clip clip;
  clip.outgoing = 0;
  Anim anim;
  anim.anim = &clip;
  anim.frameNum = 1;
  anim.originatingCommand.desiredVelocityFloat = 0;
  anim.originatingCommand.desiredDirection = human.direction;
  Humanoid body{&p, &team, &match, &anim};
  assert(body.MobileMovementRetarget());
  anim.frameNum = 0;
  assert(!body.MobileMovementRetarget());
  anim.frameNum = 1;
  anim.originatingCommand.desiredVelocityFloat = 7.8f;
  clip.outgoing = 8;
  assert(!body.MobileMovementRetarget());
  human.direction = Vector3(1, 0, 0);
  assert(body.MobileMovementRetarget());
  anim.touchFrame = 3;
  assert(!body.MobileMovementRetarget());
  anim.touchFrame = -1;
  match.pause = true;
  assert(!body.MobileMovementRetarget());
  match.pause = false;
  match.set = true;
  assert(!body.MobileMovementRetarget());
  match.set = false;
  human.actionMode = 2;
  assert(!body.MobileMovementRetarget());
  human.actionMode = 0;
  for (float current : {10.f, 12.5f, 13.f, 18.f})
    for (float nearest : {3.f, 4.9f, 5.f, 8.f})
      for (bool first : {false, true})
        assert(ufg::FirstPressSwitch(current, nearest, first) ==
               (first && current > 12.5f && nearest < 5 && nearest + 6.5f < current));
  std::printf(
      "PASS %d actual raw-input/final-command press cases: idle/deadzone/360-degree stick, stick-first steering, physical speed caps, physical-controller/non-pressure preservation, frame-one retarget without aligned-sprint requeue loop, protected touch/pause/set-piece/action frames and first-press switching.\n",
      count);
  std::printf(
      "PASS %d ordinary touch/gamepad/analog/sprint/dribble/switch input results exactly equal delivered 20.14.\n",
      preserved);
}
