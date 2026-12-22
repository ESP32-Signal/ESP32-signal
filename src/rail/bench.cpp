#ifdef RAIL_BENCH
#include <Arduino.h>
#include "axle.h"
#include "device.h"
#include "profiles.h"
#include "signals.h"

namespace {
using namespace rail;
class EspGpio final : public Gpio {
 public:
  void input(int pin, bool pullup) override { pinMode(pin,pullup ? INPUT_PULLUP : INPUT); }
  bool read(int pin) const override { return digitalRead(pin) == HIGH; }
  void output(int pin, bool level) override {
    digitalWrite(pin,level);
    pinMode(pin,OUTPUT);
    digitalWrite(pin,level);
  }
  void write(int pin, bool level) override { digitalWrite(pin,level); }
} io;

static_assert(RAIL_BENCH == 2 || RAIL_BENCH == 8, "Unknown bench profile");
constexpr bool block = RAIL_BENCH == 2;
const HardwareProfile profile = block ? blockX2() : stationX8();
RelayBank relays(io,profile);
ContactInput contactA(io,profile.axle[0]), contactB(io,profile.axle[1]);
#if RAIL_BENCH == 8
Max7219 matrix(io,profile);
MainSignal stationSignal(relays,matrix,profile);
#else
BlockSignals signals(relays,0); // zero permanently inhibits clearance
#endif
bool inputsReady = false;
}

void setup() {
  Serial.begin(115200);
  bool ok = relays.beginSignals();
#if RAIL_BENCH == 8
  ok = matrix.begin() && ok;
  stationSignal.poll(Aspect::HALT,0,Permission{},millis());
#else
  signals.poll(BlockRequest{},BlockRequest{},millis());
#endif
  inputsReady = contactA.begin(block) && contactB.begin(block);
  Serial.printf("event=bench profile=%u locked=1 outputsReady=%u inputsReady=%u\n",
                unsigned(profile.id),unsigned(ok),unsigned(inputsReady));
}

void loop() {
  static AxleCounter counter(esp_random() | 1u, RAIL_DEBOUNCE_MS, RAIL_PASSAGE_MS);
  static uint32_t lastEvent = 0;
  static bool valid = false;
  static AxleFault fault = AxleFault::NONE;
  if (inputsReady) {
    counter.poll(contactA.read(),contactB.read(),millis());
    const auto& s = counter.snapshot();
    if (s.event != lastEvent || valid != s.valid || fault != counter.fault()) {
      valid = s.valid;
      lastEvent = s.event;
      fault = counter.fault();
      Serial.printf("event=axle boot=%lu seq=%lu A=%llu B=%llu valid=%u fault=%u\n",
                    (unsigned long)s.boot,(unsigned long)s.event,
                    (unsigned long long)s.towardA,(unsigned long long)s.towardB,
                    unsigned(valid),unsigned(fault));
    }
  }
  yield();
}
#endif
