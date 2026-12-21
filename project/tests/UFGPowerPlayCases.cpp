#include <fstream>
struct FlightResult {
  float height, time, heightAt5;
  bool ground;
};
FlightResult Fly(Vector3 origin, Vector3 velocity, float x, float y, float z, float goalX) {
  Ball native;
  native.rotation_ms = QUATERNION_IDENTITY;
  native.SetRotation(x, y, z, .7f);
  BallPhysicsConfig config;
  config.bounce = .62f;
  config.linearBounce = .06f;
  config.drag = .015f;
  config.friction = .04f;
  config.linearFriction = 1.38f;
  BallPhysicsState state{origin, velocity};
  float at5 = 0;
  bool ground = false;
  const float side = goalX > origin.coords[0] ? 1.f : -1.f;
  for (int i = 1; i <= 400; i++) {
    auto previous = state.position;
    NativeAirStep(state, config, native.rotation_ms);
    if (state.position.coords[2] < .11f)
      ground = true;
    if (!at5 && std::fabs(state.position.coords[0] - origin.coords[0]) >= 5)
      at5 = state.position.coords[2];
    if ((state.position.coords[0] - goalX) * side >= 0) {
      float f = (goalX - previous.coords[0]) / (state.position.coords[0] - previous.coords[0]);
      return {previous.coords[2] + (state.position.coords[2] - previous.coords[2]) * f, i * .01f,
              at5, ground};
    }
  }
  return {-999, 4, at5, true};
}
int main(int argc, char** argv) {
  Match m;
  Team team, op;
  team.match = op.match = &m;
  op.id = 1;
  m.teams[0] = &team;
  m.teams[1] = &op;
  HumanController human;
  Player p;
  p.team = &team;
  p.external = &human;
  Clip clip;
  Anim anim;
  anim.anim = &clip;
  SpatialState spatial;
  int unchanged = 0;
  for (int device : {e_HIDeviceType_Gamepad, e_HIDeviceType_Touch})
    for (float distance : {6.f, 12.f, 15.f, 20.f, 25.f, 33.f, 55.f})
      for (int style : {0, int(e_PlayerCommandModifier_Chip), int(e_PlayerCommandModifier_Finesse)})
        for (float chance : {0.f, .5f, .95f}) {
          human.device.type = device;
          p.position = Vector3(pitchHalfW - distance, 0, 0);
          team.side = -1;
          m.cache[0] = Vector3(4, 0, 0);
          anim.originatingCommand.modifier = style;
          fixtureRandom = chance;
          float x, y, z, a, b, c;
          auto shot = GetShotVector(&m, &p, Vector3(0), 0, 0, Vector3(0), &anim, 12, spatial,
                                    Vector3(0), x, y, z, 1);
          auto before = Prior20_14ShotVector(&m, &p, Vector3(0), 0, 0, Vector3(0), &anim, 12,
                                             spatial, Vector3(0), a, b, c, 1);
          if (device != e_HIDeviceType_Touch || style != 0 || distance <= 12 || distance >= 32) {
            assert((shot - before).GetLength() < 1e-6f && x == a && y == b && z == c);
            unchanged++;
          }
        }
  human.device.type = e_HIDeviceType_Touch;
  anim.originatingCommand.modifier = 0;
  fixtureRandom = 0;
  for (int guard = 0; guard < 4; guard++) {
    p.position = Vector3(pitchHalfW - 20, 0, 0);
    team.side = -1;
    m.play = guard != 0;
    m.set = guard == 1;
    m.pause = guard == 2;
    m.ball.position.coords[2] = guard == 3 ? .8f : .11f;
    float x, y, z, a, b, c;
    auto after = GetShotVector(&m, &p, Vector3(0), 0, 0, Vector3(0), &anim, 12, spatial, Vector3(0),
                               x, y, z, 1);
    auto before = Prior20_14ShotVector(&m, &p, Vector3(0), 0, 0, Vector3(0), &anim, 12, spatial,
                                       Vector3(0), a, b, c, 1);
    assert((after - before).GetLength() < 1e-6f && x == a && y == b && z == c);
  }
  m.play = true;
  m.set = m.pause = false;
  m.ball.position.coords[2] = .11f;
  std::ofstream csv(argv[1]);
  csv << "distance,skill,charge,side,old_speed,new_speed,old_goal_z,new_goal_z,new_z_at_5m,flight_time,new_ground\n";
  float lowest = 100, highest = 0;
  int flights = 0;
  for (int side : {-1, 1})
    for (float distance : {15.f, 18.f, 20.f, 23.f, 25.f})
      for (float skill : {.3f, .7f, 1.f})
        for (float charge : {.85f, 1.f}) {
          team.side = side;
          p.position = Vector3(-side * (pitchHalfW - distance), 0, 0);
          p.stats["physical_shotpower"] = skill;
          p.stats["technical_shot"] = skill;
          anim.originatingCommand.touchInfo.desiredDirection = Vector3(-side, 0, 0);
          anim.originatingCommand.touchInfo.desiredPower = charge;
          m.cache[0] = Vector3(-side * 4.f, 0, 0);
          spatial.directionVec = Vector3(-side, 0, 0);
          spatial.bodyDirectionVec = spatial.directionVec;
          float x, y, z, a, b, c;
          auto shot = GetShotVector(&m, &p, Vector3(0), 0, 0, Vector3(0), &anim, 12, spatial,
                                    Vector3(0), x, y, z, 1);
          auto before = Prior20_14ShotVector(&m, &p, Vector3(0), 0, 0, Vector3(0), &anim, 12,
                                             spatial, Vector3(0), a, b, c, 1);
          auto oldFlight =
                   Fly(p.position + Vector3(0, 0, .11f), before, a, b, c, -side * pitchHalfW),
               flight = Fly(p.position + Vector3(0, 0, .11f), shot, x, y, z, -side * pitchHalfW);
          assert(shot.GetLength() <= (32.f + 13.f * skill) * 1.2f + .001f);
          assert(!flight.ground && flight.height > .6f && flight.height < 2.33f);
          csv << distance << ',' << skill << ',' << charge << ',' << side << ','
              << before.GetLength() << ',' << shot.GetLength() << ',' << oldFlight.height << ','
              << flight.height << ',' << flight.heightAt5 << ',' << flight.time << ','
              << flight.ground << '\n';
          lowest = std::min(lowest, flight.height);
          highest = std::max(highest, flight.height);
          flights++;
        }
  csv.close();
  std::printf(
      "MEASURED %d actual-force/spin long-shot flights, goal height %.3f..%.3fm; CSV exported for tuning (no keeper/collision goal-rate claim).\n",
      flights, lowest, highest);
  // Aim responds to real geometry even when the shooter's roster is empty.
  team.side = -1;
  p.position = Vector3(pitchHalfW - 20, 0, 0);
  p.movement = Vector3(0);
  auto corner = AI_GetShotDirection(&p, Vector3(0, 1, 0), 1);
  auto intercept = [&](Vector3 v) {
    return p.position.coords[1] + v.coords[1] * (pitchHalfW - p.position.coords[0]) / v.coords[0];
  };
  assert(std::fabs(intercept(corner)) > goalHalfWidth * .87f &&
         std::fabs(intercept(corner)) <= goalHalfWidth * .901f);
  auto dummy = std::make_shared<Player>();
  dummy->team = &team;
  team.players.push_back(dummy);
  assert((AI_GetShotDirection(&p, Vector3(0, 1, 0), 1) - corner).GetLength() < 1e-6f);
  auto keeper = std::make_shared<Player>();
  keeper->team = &op;
  keeper->formation.role = e_PlayerRole_GK;
  keeper->position = Vector3(pitchHalfW - 1, 1.5f, 0);
  op.players.push_back(keeper);
  auto neutral = AI_GetShotDirection(&p, Vector3(1, 0, 0), 1);
  assert(intercept(neutral) < -1.5f);
  auto block = std::make_shared<Player>();
  block->team = &op;
  block->position = p.position + Vector3(5, -.4f, 0);
  op.players.push_back(block);
  auto adjusted = AI_GetShotDirection(&p, Vector3(1, 0, 0), 1);
  assert(std::fabs(intercept(adjusted)) <= goalHalfWidth * .901f);
  Vector3 positions[]{block->position};
  assert(
      ufg::ShotLaneClearance(p.position, Vector3(pitchHalfW, intercept(adjusted), 0), positions,
                             1) >=
      ufg::ShotLaneClearance(p.position, Vector3(pitchHalfW, intercept(neutral), 0), positions, 1) -
          .001f);
  // Provenance, expiry and subsequent contacts; fast passes never create an event.
  p.id = 7;
  p.touched = m.time = 1000;
  m.last = &p;
  m.ball.movement = Vector3(35, 0, 0);
  m.powerShot = ufg::RecordPowerShot(true, 1, 35, 20, 1000, 0, 7);
  assert(AI_IsFreshMobilePowerShot(&m, 1, 320) && !AI_IsFreshMobilePowerShot(&m, 0, 320));
  for (int age : {0, 95, 189, 190, 191, 320, 321, 1200, 1201}) {
    m.time = 1000 + age;
    assert(AI_IsFreshMobilePowerShot(&m, 1, 320) == (age <= 320));
    assert(AI_IsFreshMobilePowerShot(&m, 1, 1200) == (age <= 1200));
    Vector3 target(5, 3, 0);
    float speed = 8;
    NativeKeeperReaction(&m, &op, keeper.get(), target, speed);
    assert((speed < 8) == (age < 190));
  }
  m.time = 1050;
  auto reach = NativeReach(&m, &op, e_FunctionType_Interfere, Vector3(1, 0, .3f), 0);
  assert(std::fabs(reach.first - .231f) < 1e-6f && reach.second == 0);
  auto save = NativeReach(&m, &op, e_FunctionType_Deflect, Vector3(1, 3, 1.9f), 0);
  assert(std::fabs(save.first - .384f) < 1e-6f && save.second == .15f);
  save = NativeReach(&m, &op, e_FunctionType_Deflect, Vector3(1, 0, .3f), 0);
  assert(std::fabs(save.first - .54f) < 1e-6f && save.second == .4f);
  m.powerShot.valid = false;
  assert(!AI_IsFreshMobilePowerShot(&m, 1, 320));
  reach = NativeReach(&m, &op, e_FunctionType_Interfere, Vector3(1, 0, .3f), 0);
  assert(std::fabs(reach.first - .42f) < 1e-6f && reach.second == .2f);
  m.powerShot = ufg::RecordPowerShot(true, 1, 35, 20, 1000, 0, 7);
  p.touched = 1010;
  assert(!AI_IsFreshMobilePowerShot(&m, 1, 320));
  p.touched = 1000;
  m.pause = true;
  assert(!AI_IsFreshMobilePowerShot(&m, 1, 320));
  m.pause = false;
  m.set = true;
  assert(!AI_IsFreshMobilePowerShot(&m, 1, 320));
  m.set = false;
  m.retainer = &p;
  assert(!AI_IsFreshMobilePowerShot(&m, 1, 320));
  m.retainer = nullptr;
  for (bool normal : {false, true})
    for (float distance : {7.f, 14.f, 20.f, 28.f, 35.f})
      for (float speed : {20.f, 28.f, 40.f})
        for (float charge : {.4f, .8f}) {
          auto e = ufg::RecordPowerShot(normal, charge, speed, distance, 1000, 0, 7);
          assert(e.valid ==
                 (normal && charge > .62 && speed > 27.5 && distance >= 14 && distance <= 28));
        }
  for (int degrees = 0; degrees < 360; degrees += 15) {
    auto heading = Vector3(1, 0, 0).GetRotated2D(degrees * pi / 180.f);
    auto result = ufg::LimitPowerShotSmuggle(Vector3(1, 2, 0), heading);
    auto lateral = result - heading * result.GetDotProduct(heading);
    assert(lateral.GetLength() <= .06001f &&
           std::fabs(result.GetDotProduct(heading) - Vector3(1, 2, 0).GetDotProduct(heading)) <
               1e-5f);
  }
  std::printf(
      "PASS %d unchanged 20.14 AI/device/short/distant/chip/finesse cases; real aim/corner/keeper/blocker geometry without roster test detection; actual shot-event guards, 190ms keeper response, 320/1200ms block/save reach and bounded lateral smuggle.\n",
      unchanged);
}
