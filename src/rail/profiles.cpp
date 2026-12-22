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
Pin contact(int8_t gpio) { return pin(gpio, Level::LOW_ACTIVE, Startup::UNSET); }
}
HardwareProfile blockX2() {
  HardwareProfile h;
  h.id = relayX2;
  h.relay[0] = output(16);
  h.relay[1] = output(17);
  h.axle[0] = contact(32);
  h.axle[1] = contact(33);
  return h;
}

HardwareProfile stationX8() {
  HardwareProfile h;
  h.id = relayX8;
  const int8_t pins[] = {32,33,25,26,27,14,12,13};
  for (unsigned i = 0; i < 8; ++i) {
    h.relay[i] = output(pins[i]);
    if (i >= 2 && i <= 4) h.relay[i].startup = Startup::ISOLATED;
  }
  h.axle[0] = contact(35);
  h.axle[1] = contact(36);
  h.data = output(2);
  h.clock = output(15);
  h.select = output(16);
  h.mirror = true;
  h.brightness = 4;
  return h;
}
}
