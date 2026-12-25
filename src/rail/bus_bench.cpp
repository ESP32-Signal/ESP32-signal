#if defined(ARDUINO) && defined(RAIL_BUS_BENCH)
#include "esp_bus.h"
#include <Arduino.h>
#include "serial_debug.h"

namespace {
using namespace rail;
BusManager bus;
EspBusPort serialBus;
bool ready = false;
constexpr Address addresses[] = {RAIL_RING};
static_assert(sizeof(addresses) <= maxPeers, "Ring too large");
static_assert(RAIL_ADDRESS >= 0 && RAIL_ADDRESS < 255, "Invalid address");
static_assert(RAIL_ROLE >= 0 && RAIL_ROLE <= 4, "Invalid role");

Pin busPin(int gpio, Startup startup) {
  Pin pin;
  if (gpio < 0 || gpio > 39 || gpio == 1 || gpio == 3) return pin;
  pin.gpio = gpio;
  pin.active = Level::HIGH_ACTIVE;
  pin.startup = startup;
  return pin;
}
}

void setup() {
  diagnostics::beginSerial();
  Config c;
  c.hardware.rx = busPin(RAIL_RX,Startup::UNSET);
  c.hardware.tx = busPin(RAIL_TX,Startup::INACTIVE);
  c.hardware.enable = busPin(RAIL_DE,Startup::INACTIVE);
  c.address = RAIL_ADDRESS;
  c.role = ModuleType(RAIL_ROLE);
  c.freshness = RAIL_FRESHNESS;
  c.baud = RAIL_BAUD;
  for (Address a : addresses) c.peers[c.peerCount++] = a;
  ready = c.address && bus.begin(c,1,millis()) && serialBus.begin(c.hardware,c.baud) &&
          bus.begin(c,nextBootId(),millis());
  Serial.printf("event=bus address=%u ready=%u locked=1\n",unsigned(c.address),unsigned(ready));
}

void loop() {
  if (ready) {
    Millis now = millis();
    bus.poll(serialBus,now);
    Frame ignored;
    bus.take(ignored,now);
    static Millis last = 0;
    if (elapsed(now,last,2000) && Serial.availableForWrite() >= 100) {
      last = now;
      const auto& s = bus.stats();
      Serial.printf("tx=%u rx=%u crc=%u gaps=%u timeouts=%u recoveries=%u\n",
                    unsigned(s.sent),unsigned(s.received),unsigned(s.crc),
                    unsigned(s.gaps),unsigned(s.timeouts),unsigned(s.recovered));
    }
  }
  yield();
}
#endif
