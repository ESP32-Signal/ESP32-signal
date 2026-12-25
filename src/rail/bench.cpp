#ifdef RAIL_BENCH
#include <Arduino.h>
#include "serial_debug.h"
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
ContactInput entryA(io,profile.entryAxle[0]), entryB(io,profile.entryAxle[1]);
Max7219 matrix(io,profile), entryMatrix(io,profile,SignalSide::ENTRY);
MainSignal stationSignal(relays,matrix,profile);
#else
BlockSignals signals(relays,0); // zero permanently inhibits clearance
#endif
bool inputsReady = false;
}

void setup() {
  diagnostics::beginSerial();
  bool ok = relays.beginSignals();
#if RAIL_BENCH == 8
  ok = entryMatrix.begin() && ok;
  ok = matrix.begin() && ok;
  stationSignal.poll(Aspect::HALT,0,Permission{},millis());
#else
  signals.poll(BlockRequest{},BlockRequest{},millis());
#endif
  inputsReady = contactA.begin(block) && contactB.begin(block);
#if RAIL_BENCH == 8
  inputsReady = entryA.begin(false) && entryB.begin(false) && inputsReady;
#endif
  Serial.printf("event=bench profile=%u locked=1 outputsReady=%u inputsReady=%u\n",
                unsigned(profile.id),unsigned(ok),unsigned(inputsReady));
}

namespace {
struct BenchCounter {
  AxleCounter counter{esp_random() | 1u, RAIL_DEBOUNCE_MS, RAIL_PASSAGE_MS};
  uint32_t lastEvent = 0;
  bool valid = false;
  AxleFault fault = AxleFault::NONE;
  void poll(unsigned id, ContactInput& contactA, ContactInput& contactB) {
    counter.poll(contactA.read(),contactB.read(),millis());
    const auto& s = counter.snapshot();
    if (s.event != lastEvent || valid != s.valid || fault != counter.fault()) {
      valid = s.valid;
      lastEvent = s.event;
      fault = counter.fault();
      Serial.printf("event=axle id=%u boot=%lu seq=%lu A=%llu B=%llu valid=%u fault=%u\n",
                    id,(unsigned long)s.boot,(unsigned long)s.event,
                    (unsigned long long)s.towardA,(unsigned long long)s.towardB,
                    unsigned(valid),unsigned(fault));
    }
  }
};
}

void loop() {
  static BenchCounter exitCounter;
  if (inputsReady) exitCounter.poll(1,contactA,contactB);
#if RAIL_BENCH == 8
  static BenchCounter entryCounter;
  if (inputsReady) entryCounter.poll(2,entryA,entryB);
#endif
  yield();
}
#endif
