#if !defined(RAIL_BENCH) && !defined(RAIL_BUS_BENCH) && !defined(RAIL_PANEL_BENCH)
#include <Arduino.h>
#include "rail_config.h"

namespace {
// No verified device profiles or persistent backend yet.
struct EmptyStore final : rail::ConfigStore {
  bool load(rail::Config&) override { return false; }
  bool save(const rail::Config&) override { return false; }
} store;
rail::StartupCheck startup;
}

void setup() {
  Serial.begin(115200);
  auto error = startup.start(store, rail::Mode::DEVICE);
  if (error == rail::Error::OK) error = rail::Error::LOCKED;
  Serial.printf("event=startup error=%u locked=1 outputs=disabled\n", unsigned(error));
}

void loop() { yield(); }
#endif
