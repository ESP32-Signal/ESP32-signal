#if !defined(RAIL_BENCH) && !defined(RAIL_BUS_BENCH) && !defined(RAIL_PANEL_BENCH) && !defined(RAIL_ENTRY_X2)
#include <Arduino.h>
#include "rail_config.h"
#include "serial_debug.h"

namespace {
// No verified device profiles or persistent backend yet.
struct EmptyStore final : rail::ConfigStore {
  bool load(rail::Config&) override { return false; }
  bool save(const rail::Config&) override { return false; }
} store;
rail::StartupCheck startup;
diagnostics::Console console;
rail::Error error = rail::Error::LOCKED;

void status() {
  Serial.printf("module=rail schema=%u error=%u locked=1 outputs=disabled\n",
                unsigned(rail::schema),unsigned(error));
  if (error == rail::Error::STORAGE) Serial.println("config=unavailable store=EmptyStore");
}

constexpr char commands[] = "gpio axle signals points routes bus";
bool handleLine(const char* cmd) {
  if (!strcmp(cmd,"status")) status();
  else if (!strcmp(cmd,"gpio") || !strcmp(cmd,"axle") || !strcmp(cmd,"signals") ||
           !strcmp(cmd,"points") || !strcmp(cmd,"routes") || !strcmp(cmd,"bus"))
    Serial.printf("%s=unavailable drivers=disabled\n",cmd);
  else return false;
  return true;
}
}

void setup() {
  diagnostics::beginSerial();
  error = startup.start(store, rail::Mode::DEVICE);
  if (error == rail::Error::OK) error = rail::Error::LOCKED;
  Serial.println("gpio hardware=unconfigured drivers=disabled");
  Serial.printf("event=startup error=%u locked=1 outputs=disabled\n", unsigned(error));
  diagnostics::help(commands);
}

void loop() {
  diagnostics::service(console,commands,handleLine);
  yield();
}
#endif
