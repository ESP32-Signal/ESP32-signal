#ifdef RAIL_BENCH
#include <Arduino.h>
#include "serial_debug.h"
#include "gpio_report.h"
#include "axle.h"
#include "device.h"
#include "profiles.h"
#include "signals.h"
#include "matrix_test.h"
#include "esp_bus.h"
#include "rs485_test.h"

namespace {
using namespace rail;
class EspGpio final : public Gpio {
 public:
  void input(int pin, Pull pull) override {
    pinMode(pin, pull == Pull::DOWN ? INPUT_PULLDOWN : pull == Pull::UP ? INPUT_PULLUP : INPUT);
  }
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
Max7219 matrix(io,profile), entryMatrix(io,profile,SignalSide::ENTRY);
MatrixTest matrixTest(entryMatrix,matrix);
MainSignal stationSignal(relays,matrix,profile);
#else
BlockSignals signals(relays,0); // zero permanently inhibits clearance
#endif
EspBusPort rsPort;
Rs485Test rsTest;
bool rsReady = false;

void reportRs485() {
  Serial.printf("uart2 ready=%u RX=%d TX=%d DE_RE=%d\n",unsigned(rsReady),
                profile.rx.gpio,profile.tx.gpio,profile.enable.gpio);
  Serial.printf("rs485=%s baud=%u pattern=0x55 duration_ms=%u interval_ms=%u sent=%u\n",
                rsTest.failed() ? "error" : rsTest.active() ? "test" : "off",
                unsigned(Rs485Test::baud),unsigned(Rs485Test::duration),
                unsigned(Rs485Test::interval),rsTest.sent());
}

diagnostics::Console console;
bool inputsReady = false, outputsReady = false, relayReady = false;
#if RAIL_BENCH == 8
bool entryReady = false, exitReady = false;
constexpr char commands[] = "rs485 [test|off] gpio axle signals relays matrix [test|off] points relay 1-8|off";
#else
constexpr char commands[] = "rs485 [test|off] gpio axle signals relays relay 1-2|off";
#endif
void status() {
  Serial.printf("event=bench profile=%u locked=1 outputsReady=%u inputsReady=%u\n",
                unsigned(profile.id),unsigned(outputsReady),unsigned(inputsReady));
}
}

void setup() {
  diagnostics::beginSerial();
  relayReady = relays.beginSignals();
#if RAIL_BENCH == 8
  entryReady = entryMatrix.begin();
  exitReady = matrix.begin();
  stationSignal.poll(Aspect::HALT,0,Permission{},millis());
#else
  signals.poll(BlockRequest{},BlockRequest{},millis());
#endif
  // LM393 boards provide their own 4.7 kOhm pull-ups.
  inputsReady = contactA.begin() && contactB.begin();
#if RAIL_BENCH == 8
  const bool matrixReady = entryReady && exitReady && !stationSignal.failed();
  outputsReady = relayReady && matrixReady;
#else
  const bool matrixReady = false;
  outputsReady = relayReady && !signals.failed();
#endif
  reportBenchPins(Serial,profile,relayReady,inputsReady,matrixReady);
  status();
}

namespace {
const char* faultName(AxleFault fault) {
  switch (fault) {
    case AxleFault::NONE: return "NONE";
    case AxleFault::INVALID_INPUT: return "INVALID_INPUT";
    case AxleFault::START_OCCUPIED: return "START_OCCUPIED";
    case AxleFault::SEQUENCE: return "SEQUENCE";
    case AxleFault::TIMEOUT: return "TIMEOUT";
    case AxleFault::CONFIG: return "CONFIG";
    case AxleFault::INCOMPLETE: return "INCOMPLETE";
  }
  return "UNKNOWN";
}

const char* contacts(Sample a, Sample b) {
  if ((a != Sample::ACTIVE && a != Sample::INACTIVE) ||
      (b != Sample::ACTIVE && b != Sample::INACTIVE)) return "unknown";
  if (a == Sample::ACTIVE) return b == Sample::ACTIVE ? "A+B" : "A";
  return b == Sample::ACTIVE ? "B" : "none";
}

struct BenchCounter {
  AxleCounter counter{esp_random() | 1u, RAIL_DEBOUNCE_MS, RAIL_PASSAGE_MS};
  uint32_t lastEvent = 0;
  bool valid = false;
  AxleFault fault = AxleFault::NONE;
  const char* current = "unknown";
  const char* atFault = "unknown";
  void poll(unsigned id, ContactInput& contactA, ContactInput& contactB) {
    const Sample a = contactA.read(), b = contactB.read();
    current = contacts(a,b);
    counter.poll(a,b,millis());
    if (fault == AxleFault::NONE && counter.fault() != AxleFault::NONE) atFault = current;
    const auto& s = counter.snapshot();
    if (s.event != lastEvent || valid != s.valid || fault != counter.fault()) {
      valid = s.valid;
      lastEvent = s.event;
      fault = counter.fault();
      report(id,false);
    }
  }
  void report(unsigned id, bool query = true) const {
    const auto& s = counter.snapshot();
    Serial.printf("event=axle id=%u boot=%lu seq=%lu A=%llu B=%llu valid=%u fault=%u partial=%u\n",
                  id,(unsigned long)s.boot,(unsigned long)s.event,
                  (unsigned long long)s.towardA,(unsigned long long)s.towardB,
                  unsigned(s.valid),unsigned(counter.fault()),unsigned(s.partial));
    if (query || counter.fault() != AxleFault::NONE)
      Serial.printf("event=contacts id=%u active=%s faultName=%s activeAtFault=%s\n",
                    id,current,faultName(counter.fault()),counter.fault() == AxleFault::NONE ? "-" : atFault);
  }
};
BenchCounter& counter() {
  static BenchCounter local;
  return local;
}

constexpr uint32_t pulseMs = 1000;
constexpr unsigned relayCount = block ? 2 : 8;
unsigned testRelay = 0;
uint32_t pulseStart = 0;

void stopPulse() {
  if (!testRelay) {
    Serial.println("relay=idle");
    return;
  }
  if (!relays.setRelay(testRelay,false)) {
    Serial.println("error=relay_off_failed");
    return;
  }
  unsigned stopped = testRelay;
  testRelay = 0;
  Serial.printf("event=relay K%u=off\n",stopped);
}

bool benchCommand(const char* line) {
  char cmd[16] = {}, arg[8] = {}, extra;
  int fields = sscanf(line,"%15s %7s %c",cmd,arg,&extra);
  if (!strcmp(cmd,"rs485")) {
    if (fields == 2 && !strcmp(arg,"test")) {
      if (!rsReady) rsReady = rsPort.begin(profile,Rs485Test::baud);
      if (!rsReady) {
        Serial.println("error=rs485_init_failed");
        return true;
      }
      if (!rsTest.active()) rsTest.start(millis());
    } else if (fields == 2 && !strcmp(arg,"off")) {
      rsTest.stop();
    } else if (fields != 1) {
      Serial.println("usage: rs485 [test|off]");
      return true;
    }
    reportRs485();
    return true;
  }
#if RAIL_BENCH == 8
  if (!strcmp(cmd,"matrix") && fields > 1) {
    if (fields != 2 || (strcmp(arg,"test") && strcmp(arg,"off"))) {
      Serial.println("usage: matrix [test|off]");
    } else if (!entryReady || !exitReady) {
      Serial.println("matrix=unavailable");
    } else if (!strcmp(arg,"off")) {
      matrixTest.stop();
      Serial.println("matrix=dark");
    } else {
      matrixTest.start(millis());
      Serial.printf("matrix=test entry=E exit=A duration_ms=4000 refresh_ms=%u\n",
                    unsigned(MatrixTest::refreshMs));
    }
    return true;
  }
#endif
  if (strcmp(cmd,"relay")) return false;
  if (fields == 2 && !strcmp(arg,"off")) {
    stopPulse();
  } else if (fields != 2 || arg[1] || arg[0] < '1' || unsigned(arg[0] - '0') > relayCount) {
    Serial.printf("usage: relay 1-%u|off\n",relayCount);
  } else if (!outputsReady) {
    Serial.println("relays=unavailable");
  } else if (testRelay) {
    Serial.println("error=relay_busy");
  } else {
    unsigned n = arg[0] - '0';
    if (!relays.prepareBenchRelay(n) || !relays.setRelay(n,true)) {
      Serial.println("error=relay_on_failed");
      return true;
    }
    testRelay = n;
    pulseStart = millis();
    Serial.printf("event=relay K%u=on GPIO%d duration_ms=%u\n",n,profile.relay[n-1].gpio,unsigned(pulseMs));
  }
  return true;
}

bool handleLine(const char* cmd) {
  if (!strcmp(cmd,"status")) status();
  else if (!strcmp(cmd,"axle")) {
    counter().report(1);
  } else if (!strcmp(cmd,"gpio")) {
    if (!inputsReady) Serial.println("contacts=unavailable");
    else {
      const auto* pins = profile.axle;
      Serial.printf("AZ1 GPIO%d=%d GPIO%d=%d active=%s\n",pins[0].gpio,
                    digitalRead(pins[0].gpio),pins[1].gpio,digitalRead(pins[1].gpio),
                    pins[0].active == Level::HIGH_ACTIVE ? "high" : "low");
    }
  } else if (!strcmp(cmd,"signals") || !strcmp(cmd,"relays")) {
    if (!relayReady) Serial.println("relays=unavailable");
    else {
      Serial.print(testRelay ? "target=TEST" : "target=HALT");
      const unsigned count = !strcmp(cmd,"signals") ? 2 : relayCount;
      for (unsigned i = 0; i < count; ++i) {
        int pin = profile.relay[i].gpio;
        if (!relays.ready(i+1)) Serial.printf(" K%u(GPIO%d)=unused",i+1,pin);
        else Serial.printf(" K%u(GPIO%d)=%d",i+1,pin,digitalRead(pin));
      }
      Serial.println();
    }
#if RAIL_BENCH == 8
  } else if (!strcmp(cmd,"matrix")) {
    Serial.printf("target=%s exit_init=%d entry_init=%d feedback=unavailable\n",
                  matrixTest.active() ? "test" : "dark",exitReady,entryReady);
  } else if (!strcmp(cmd,"points")) {
    Serial.println("K5-K7=bench_only K8=reserve feedback=unavailable");
#endif
  } else return false;
  return true;
}
}

void loop() {
  if (testRelay && uint32_t(millis() - pulseStart) >= pulseMs) stopPulse();
  if (inputsReady) counter().poll(1,contactA,contactB);
#if RAIL_BENCH == 8
  matrixTest.poll(millis());
#endif
  diagnostics::service(console,commands,handleLine,benchCommand);
  if (rsTest.active()) {
    rsTest.poll(rsPort,millis());
    if (!rsTest.active()) reportRs485();
  }
  yield();
}
#endif
