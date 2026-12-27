#include "profiles.h"
#include <initializer_list>
#include "simulation.h"
#include <cassert>
#include <cstdio>

using namespace rail;

Config fixture(ModuleType role) {
  Config c;
  c.role = role;
  c.address = role == ModuleType::STATION ? 1 : role == ModuleType::ENTRY_SIGNAL ? 2 : 3;
  c.station = c.stationEnd = c.line = 1;
  c.counter = c.address;
  c.hardware.mode = Mode::SIMULATION;
  c.hardware.id = 1;
  c.peerCount = 5;
  for (unsigned i = 0; i < c.peerCount; ++i) c.peers[i] = i+1;
  c.ends[0] = 1;
  c.ends[1] = 5;
  c.debounce = 5;
  c.passage = 500;
  c.freshness = 1000;
  c.travel = 2000;
  c.relayRelease = 50;
  if (role == ModuleType::STATION) {
    c.adjacent[0] = {1, SectionType::SHUNTING_SECTION, 2, 1};
    c.pointCount = c.routeCount = 1;
    c.pointSections[0] = 10;
    auto& r = c.routes[0];
    r.id = r.track = r.pointMask = r.shuntingSection = 1;
    r.lineBlock = 2;
    r.required[0] = PointPosition::STRAIGHT;
    r.aspect = Aspect::FREI_REDUCED;
  } else if (role == ModuleType::ENTRY_SIGNAL) {
    c.adjacent[0] = {1, SectionType::SHUNTING_SECTION, 1, 1};
    c.adjacent[1] = {2, SectionType::LINE_BLOCK, 3, 2};
  } else {
    c.adjacent[0] = {2, SectionType::LINE_BLOCK, 2, 2};
    c.adjacent[1] = {3, SectionType::LINE_BLOCK, 4, 3};
  }
  for (unsigned i = 0; i < (role == ModuleType::STATION ? 1u : 2u); ++i) {
    auto& section = c.adjacent[i];
    section.neighborCounter = section.neighbor;
    section.localIn = section.neighbor > c.address ? Inbound::TOWARD_B : Inbound::TOWARD_A;
    section.remoteIn = section.neighbor > c.address ? Inbound::TOWARD_A : Inbound::TOWARD_B;
  }
  return c;
}

int main() {
  auto entryDevice = exampleEntryX2();
  assert(validate(entryDevice,Mode::DEVICE) == Error::OK);
  entryDevice.hardware.axle[0] = entryDevice.hardware.rx;
  assert(validate(entryDevice,Mode::DEVICE) == Error::PROFILE);
  auto x8 = fixture(ModuleType::STATION);
  x8.hardware = stationX8();
  assert(validate(x8,Mode::DEVICE) == Error::OK);
  x8.hardware.axle[1] = x8.hardware.axle[0];
  assert(validate(x8,Mode::DEVICE) == Error::PROFILE);
  x8.hardware = stationX8();
  x8.hardware.mcp[0].free = x8.hardware.mcp[0].straight;
  assert(validate(x8,Mode::DEVICE) == Error::PROFILE);
  constexpr Mode sim = Mode::SIMULATION;
  State state;
  assert(state.movementLocked && !state.axle.valid && state.signal[0] == Aspect::HALT);
  assert(state.direction == DirectionState::UNKNOWN && state.adjacent[1] == SectionState::UNKNOWN);
  MemoryStore store;
  StartupCheck startup;
  assert(startup.start(store, sim) == Error::STORAGE);
  for (auto role : {ModuleType::STATION, ModuleType::ENTRY_SIGNAL, ModuleType::BLOCK_POST}) {
    assert(store.save(fixture(role)));
    assert(startup.start(store, sim) == Error::OK);
    assert(startup.start(store, Mode::DEVICE) == Error::PROFILE);
  }
  auto c = fixture(ModuleType::STATION);
  auto reject = [&](Config bad, Error e) { assert(validate(bad, sim) == e); };
  auto bad = c;
  bad.version++; reject(bad, Error::VERSION);
  bad = c; bad.peerCount = 255; reject(bad, Error::BUS);
  bad = c; bad.peers[1] = 1; reject(bad, Error::BUS);
  bad = c; bad.ends[1] = 1; reject(bad, Error::TOPOLOGY);
  bad = c; bad.adjacent[0].owner = 4; reject(bad, Error::TOPOLOGY);
  bad = c; bad.freshness = 0; reject(bad, Error::TIMING);
  bad = c; bad.hardware.rotation = 4; reject(bad, Error::PROFILE);
  bad = c; bad.pointCount = 4; reject(bad, Error::ROUTE);
  bad = c; bad.routes[0].pointMask = 2; reject(bad, Error::ROUTE);
  bad = c; bad.routes[0].aspect = Aspect::SHUNTING; reject(bad, Error::ROUTE);
  bad = c; bad.routeCount = 2; bad.routes[1] = c.routes[0];
  bad.routes[1].id = 2; bad.routes[1].conflicts = 1;
  reject(bad, Error::ROUTE);
  bad.routes[0].conflicts = 2;
  assert(validate(bad, sim) == Error::OK);
  // Synthetic channel numbers exercise uniqueness only, never a wiring example.
  c = fixture(ModuleType::BLOCK_POST);
  auto& h = c.hardware;
  h.mode = Mode::DEVICE;
  assert(validate(c, Mode::DEVICE) == Error::PROFILE);
  int8_t channel = 34;
  for (auto pin : {&h.rx, &h.axle[0], &h.axle[1]})
    *pin = {channel++, Level::HIGH_ACTIVE, Startup::UNSET};
  channel = 12;
  for (auto pin : {&h.tx, &h.enable, &h.relay[0], &h.relay[1], &h.relay[2], &h.relay[3]})
    *pin = {channel++, Level::HIGH_ACTIVE, Startup::INACTIVE};
  assert(validate(c, Mode::DEVICE) == Error::OK);
  h.tx.gpio = h.rx.gpio;
  assert(validate(c, Mode::DEVICE) == Error::PROFILE);

  Simulation a, b;
  a.time = UINT32_MAX-1;
  auto start = a.now();
  a.time += 4;
  assert(elapsed(a.now(), start, 4) && !elapsed(a.now(), start, 5));
  Input input;
  Detector detector;
  assert(input.read() == Sample::UNKNOWN && detector.read() == SectionState::UNKNOWN);
  detector.value = SectionState::FREE;
  assert(detector.read() == SectionState::FREE);
  assert(!a.setRelay(0,true) && a.setRelay(1,true) && a.relay[0]);
  assert(!a.command(4,PointPosition::STRAIGHT) && a.command(1,PointPosition::DIVERGING));
  Bitmap image;
  image.rows[3] = 9;
  assert(a.display(image) && a.image.rows[3] == 9);
  a.peer = &b;
  b.peer = &a;
  uint8_t byte;
  assert(a.trySend(42) && !b.trySend(17) && !a.trySend(19));
  assert(b.tryReceive(byte) && byte == 42 && !b.tryReceive(byte));
  puts("foundation ok");
}
