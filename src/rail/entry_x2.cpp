#ifdef RAIL_ENTRY_X2
#include <Arduino.h>
#include "axle.h"
#include "esp_bus.h"
#include "profiles.h"
#include "sections.h"
#include "serial_debug.h"

namespace {
using namespace rail;
const Config config = exampleEntryX2();
BusManager bus;
EspBusPort port;
SectionManager sections;
AxleCounter axle(0,config.debounce,config.passage);
diagnostics::Console console;
bool ready = false;

Sample sample(const Pin& pin) {
  return digitalRead(pin.gpio) == HIGH ? Sample::ACTIVE : Sample::INACTIVE;
}

bool handleLine(const char* cmd) {
  const auto& s = axle.snapshot();
  if (!strcmp(cmd,"status"))
    Serial.printf("entry=%u ready=%u signal=HALT locked=1\n",config.address,ready);
  else if (!strcmp(cmd,"axle"))
    Serial.printf("counter=%u A=%llu B=%llu valid=%u partial=%u fault=%u\n",
                  config.counter,s.towardA,s.towardB,s.valid,s.partial,unsigned(axle.fault()));
  else if (!strcmp(cmd,"bus"))
    Serial.printf("tx=%u rx=%u generation=%u\n",unsigned(bus.stats().sent),
                  unsigned(bus.stats().received),unsigned(bus.generation()));
  else return false;
  return true;
}
}

void setup() {
  const auto& h = config.hardware;
  for (unsigned i = 0; i < 2; ++i) {
    digitalWrite(h.relay[i].gpio,LOW);
    pinMode(h.relay[i].gpio,OUTPUT);
    digitalWrite(h.relay[i].gpio,LOW);
    pinMode(h.axle[i].gpio,INPUT);
  }
  diagnostics::beginSerial();
  const auto boot = nextBootId();
  axle = AxleCounter(boot,config.debounce,config.passage);
  ready = boot && bus.begin(config,boot,millis()) &&
          sections.begin(config,Mode::DEVICE,bus.generation()) && port.begin(h,config.baud);
  handleLine("status");
}

void loop() {
  const auto now = millis();
  const auto& pins = config.hardware.axle;
  axle.poll(sample(pins[0]),sample(pins[1]),now);
  if (ready) {
    Frame ignored;
    sections.poll(bus,port,axle.snapshot(),now,ignored);
  }
  diagnostics::service(console,"status axle bus",handleLine);
  yield();
}
#endif
