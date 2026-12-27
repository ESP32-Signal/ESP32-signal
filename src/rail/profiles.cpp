#include "profiles.h"

namespace rail {
namespace {
Pin pin(int8_t gpio, Level active, Startup startup) {
  Pin p;
  p.gpio = gpio;
  p.active = active;
  p.startup = startup;
  return p;
}
Pin output(int8_t gpio) { return pin(gpio, Level::HIGH_ACTIVE, Startup::INACTIVE); }
Pin contact(int8_t gpio) { return pin(gpio, Level::HIGH_ACTIVE, Startup::UNSET); }
}
HardwareProfile blockX2() {
  HardwareProfile h;
  h.id = relayX2;
  h.relay[0] = output(16);
  h.relay[1] = output(17);
  h.axle[0] = contact(32);
  h.axle[1] = contact(33);
  h.rx = pin(25, Level::HIGH_ACTIVE, Startup::UNSET);
  h.tx = output(26);
  h.enable = output(27);
  return h;
}

Config exampleEntryX2() {
  Config c;
  c.hardware = blockX2(); // Same wiring, K1 red/green and K2 yellow.
  c.role = ModuleType::ENTRY_SIGNAL;
  c.address = 2;
  c.line = 9;
  c.station = 10;
  c.stationEnd = 1;
  c.counter = 102;
  c.ends[0] = 1;
  c.ends[1] = 5;
  c.peerCount = 5;
  for (unsigned i = 0; i < c.peerCount; ++i) c.peers[i] = i+1;
  for (unsigned i = 0; i < 2; ++i) {
    auto& s = c.adjacent[i];
    s.id = i+1;
    s.type = i ? SectionType::LINE_BLOCK : SectionType::SHUNTING_SECTION;
    s.neighbor = s.owner = i ? 3 : 1;
    s.neighborCounter = i ? 103 : 101;
    s.localIn = i ? Inbound::TOWARD_B : Inbound::TOWARD_A;
    s.remoteIn = i ? Inbound::TOWARD_A : Inbound::TOWARD_B;
  }
  c.debounce = 5;
  c.passage = 2000;
  c.freshness = 1200;
  return c;
}

HardwareProfile stationX8() {
  HardwareProfile h;
  h.id = relayX8;
  h.dualSignal = true;
  const int8_t pins[] = {32,33,25,26,27,14,12,13};
  for (unsigned i = 0; i < 8; ++i) {
    h.relay[i] = output(pins[i]);
    if (i >= 4 && i <= 6) h.relay[i].startup = Startup::ISOLATED;
  }
  h.axle[0] = contact(35);
  h.axle[1] = contact(36);
  h.rx = pin(34, Level::HIGH_ACTIVE, Startup::UNSET);
  h.tx = output(17);
  h.enable = output(19);
  h.sda = output(21);
  h.scl = output(22);
  h.mcpAddress = 0x20;
  h.mcp[0] = {0,1,2};
  h.mcp[1] = {3,4,5};
  h.mcp[2] = {6,7,8};
  h.data = output(2);
  h.clock = output(15);
  h.select = output(16);
  h.mirror = true;
  h.brightness = 4;
  return h;
}
}
