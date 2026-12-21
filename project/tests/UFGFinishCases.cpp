// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
int main() {
  Match m;
  Team t, op;
  t.match = &m;
  op.match = &m;
  op.id = 1;
  m.teams[0] = &t;
  m.teams[1] = &op;
  HumanController h;
  Player p, other;
  p.team = &t;
  p.external = &h;
  other.team = &op;
  m.last = &p;
  m.carrier = &other;
  Clip clip;
  Anim anim;
  anim.anim = &clip;
  Humanoid humanoid{&p, &anim};
  assert(AI_HasRecentRecoveryContact(&p) && humanoid.MobileRecoveryKickReady() &&
         !CancelBuffer(&p, &m, 100));
  for (Function f : {e_FunctionType_Interfere, e_FunctionType_Trap, e_FunctionType_BallControl}) {
    p.type = f;
    p.pending = true;
    assert(!AI_HasRecentRecoveryContact(&p) && !humanoid.MobileRecoveryKickReady());
    p.pending = false;
    for (int frame : {10, 11, 12, 30}) {
      anim.frameNum = frame;
      assert(humanoid.MobileRecoveryKickReady() == (frame >= 12));
    }
    p.needed = 1200;
    assert(!CancelBuffer(&p, &m, 100));
    p.needed = 100;
  }
  anim.frameNum = 12;
  assert(CancelBuffer(&p, &m, 2001));
  for (int age : {0, 20, 649, 650, 651}) {
    m.time = p.touched + age;
    assert(AI_HasRecentRecoveryContact(&p) == (age <= 650));
  }
  m.time = 1020;
  m.last = &other;
  assert(!AI_HasRecentRecoveryContact(&p));
  m.last = &p;
  m.pause = true;
  assert(!humanoid.MobileRecoveryKickReady());
  m.pause = false;
  m.set = true;
  assert(!humanoid.MobileRecoveryKickReady());
  m.set = false;
  m.retainer = &p;
  assert(!humanoid.MobileRecoveryKickReady());
  m.retainer = nullptr;
  m.play = false;
  assert(!humanoid.MobileRecoveryKickReady());
  m.play = true;
  p.active = false;
  assert(!humanoid.MobileRecoveryKickReady());
  p.active = true;
  p.touchFrame = -1;
  assert(!humanoid.MobileRecoveryKickReady());
  p.touchFrame = 10;
  m.ball.position = Vector3(3.5f, 0, .11f);
  assert(!humanoid.MobileRecoveryKickReady());
  m.ball.position = Vector3(0, 0, .11f);
  h.mode = 0;
  assert(!humanoid.MobileRecoveryKickReady());
  h.mode = 2;
  clip.vars["incoming_special_state"] = "hold";
  assert(!humanoid.MobileRecoveryKickReady());
  clip.vars.clear();
  clip.vars["outgoing_special_state"] = "hold";
  assert(!humanoid.MobileRecoveryKickReady());
  clip.vars.clear();
  h.device.type = e_HIDeviceType_Gamepad;
  assert(!humanoid.MobileRecoveryKickReady());
  h.device.type = e_HIDeviceType_Touch;
  p.type = e_FunctionType_Interfere;
  p.pending = true;
  assert(CancelBuffer(&p, &m, 100));
  p.pending = false;
  std::puts(
      "PASS exact recovery methods: own post-contact window <=650ms, pending contact blocked, kick tail opens at touch+2 frames, special/pause/set-piece/retainer/remote/expired guards; buffer retained after contact and bounded at 2s.");
  int aims = 0, physical = 0;
  for (int side : {-1, 1})
    for (float bx : {-40.f, 0.f, 40.f})
      for (float by : {-30.f, 0.f, 30.f})
        for (int degrees = 0; degrees < 360; degrees += 5) {
          t.side = side;
          p.position = Vector3(bx, by, 0);
          p.movement = Vector3(0, 3, 0);
          Vector3 input(std::cos(degrees * pi / 180), std::sin(degrees * pi / 180), 0);
          h.device.type = e_HIDeviceType_Touch;
          auto direction = AI_GetShotDirection(&p, input, 1);
          auto origin = p.position + p.movement * .12f;
          float flight = (-side * pitchHalfW - origin.coords[0]) / direction.coords[0];
          assert(flight > 0 && std::fabs(origin.coords[1] + direction.coords[1] * flight) <=
                                   goalHalfWidth * .9001f);
          if ((Vector3(-side * pitchHalfW, 0, 0) - p.position).GetLength() <= 12.f ||
              (Vector3(-side * pitchHalfW, 0, 0) - p.position).GetLength() >= 32.f)
            assert(std::fabs(origin.coords[1] + direction.coords[1] * flight) <=
                   goalHalfWidth * .8401f);
          aims++;
          for (float bias : {0.f, .5f, 1.f}) {
            h.device.type = e_HIDeviceType_Gamepad;
            assert((AI_GetShotDirection(&p, input, bias) - OldShotDirection(&p, input, bias))
                       .GetLength() < 1e-6f);
            physical++;
          }
        }
  h.device.type = e_HIDeviceType_Touch;
  p.position = Vector3(0);
  p.movement = Vector3(0);
  assert(std::fabs(AI_GetShotDirection(&p, Vector3(0), 1).coords[1]) < 1e-6f);
  int shots = 0;
  float maximum = 0, minimumGain = 1e6f;
  SpatialState spatial;
  for (int device : {-1, int(e_HIDeviceType_Gamepad), int(e_HIDeviceType_Touch)})
    for (int style : {0, int(e_PlayerCommandModifier_Chip), int(e_PlayerCommandModifier_Finesse)})
      for (float offset : {0.f, .04f, .08f, .12f})
        for (float skill : {0.f, .5f, 1.f})
          for (float speed : {0.f, 4.f, 7.f})
            for (float chance : {0.f, .5f, 1.f}) {
              p.external = device < 0 ? nullptr : &h;
              h.device.type = device;
              m.cache[0] = Vector3(speed, 0, 0);
              p.stats["physical_shotpower"] = skill;
              p.stats["technical_shot"] = skill;
              anim.originatingCommand.modifier = style;
              fixtureRandom = chance;
              float x, y, z, ox, oy, oz;
              auto shot = GetShotVector(&m, &p, Vector3(0), 0, 0, Vector3(0), &anim, 12, spatial,
                                        Vector3(offset, 0, 0), x, y, z, 1);
              auto prior = OldShotVector(&m, &p, Vector3(0), 0, 0, Vector3(0), &anim, 12, spatial,
                                         Vector3(offset, 0, 0), ox, oy, oz, 1);
              assert(std::isfinite(shot.GetLength()) && std::isfinite(x) && std::isfinite(y) &&
                     std::isfinite(z));
              assert(shot.GetLength() <= (32 + 13 * skill) * 1.2f + .001f);
              maximum = std::max(maximum, shot.GetLength());
              if (device != e_HIDeviceType_Touch) {
                assert((shot - prior).GetLength() < 1e-6f && x == ox && y == oy && z == oz);
              }
              if (device == e_HIDeviceType_Touch && style == 0 && offset >= .08f && chance == 0) {
                minimumGain = std::min(minimumGain, shot.GetLength() - prior.GetLength());
                assert(shot.GetLength() > prior.GetLength() + 3);
              }
              shots++;
            }
  p.external = &h;
  h.device.type = e_HIDeviceType_Touch;
  p.stats["physical_shotpower"] = 1;
  m.cache[0] = Vector3(4, 0, 0);
  fixtureRandom = 0;
  anim.originatingCommand.modifier = 0;
  clip.vars["touch_maxpowerfactor"] = "0.4";
  float x, y, z;
  auto capped = GetShotVector(&m, &p, Vector3(0), 0, 0, Vector3(0), &anim, 12, spatial, Vector3(0),
                              x, y, z, 1);
  assert(capped.GetLength() <= 45 * .52f * 1.2f + .001f);
  clip.vars.clear();
  std::printf(
      "PASS exact shot methods: %d goal-intersection aims, %d unchanged physical-controller aims; %d native shot/AI/device/style/skill/speed/offset/random comparisons; stat/animation caps and spin retained; strong offset-shot minimum gain %.2fm/s, max fixture speed %.2fm/s.\n",
      aims, physical, shots, minimumGain, maximum);
  t.side = 1;
  p.position = Vector3(0);
  p.movement = Vector3(0);
  other.position = Vector3(0);
  other.movement = Vector3(0);
  m.carrier = &other;
  auto add = [&](int id, Vector3 pos, float speed, bool human = false, int role = 0) {
    auto q = std::make_shared<Player>();
    q->id = id;
    q->team = &t;
    q->position = pos;
    q->maxSpeed = speed;
    q->external = human ? &h : nullptr;
    q->formation.role = role;
    t.players.push_back(q);
    return q;
  };
  add(1, Vector3(1.8f, 0, 0), 8, true);
  auto slow = add(2, Vector3(8, 0, 0), 3);
  auto fast = add(3, Vector3(10, 0, 0), 10);
  auto keeper = add(4, Vector3(1.8f, 0, 0), 10, false, e_PlayerRole_GK);
  auto inactive = add(5, Vector3(1.8f, 0, 0), 10);
  inactive->active = false;
  assert(AI_GetBestSwitchTargetPlayer(&m, &t, Vector3(0)) == fast.get());
  fast->position = slow->position;
  fast->maxSpeed = slow->maxSpeed;
  assert(AI_GetBestSwitchTargetPlayer(&m, &t, Vector3(0)) == slow.get());
  for (int side : {-1, 1}) {
    t.side = side;
    slow->position = Vector3(side * 2, 0, 0);
    fast->position = Vector3(-side * 2, 0, 0);
    assert(AI_GetBestSwitchTargetPlayer(&m, &t, Vector3(0)) == slow.get());
  }
  m.carrier = nullptr;
  assert(!AI_GetBestSwitchTargetPlayer(&m, &t, Vector3(0)));
  assert(!ufg::MobileSwitchPresser(25, 3, true, 5000) &&
         ufg::MobileSwitchPresser(25, 3, true, 5001));
  assert(!ufg::MobileSwitchPresser(25, 3, false, 9000));
  std::puts(
      "PASS defensive switch with native arrival-time solver: faster arrival wins over raw distance, stable ID tie, both goal sides, selected/GK/inactive excluded, null carrier; pressure protects manual selection.");
}
