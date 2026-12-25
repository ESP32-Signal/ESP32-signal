#if !defined(RAIL_BENCH) && !defined(RAIL_BUS_BENCH) && !defined(RAIL_PANEL_BENCH)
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

void handleLine(char* text) {
  char cmd[16] = {}, arg[16] = {}, extra[2] = {};
  int count = sscanf(text,"%15s %15s %1s",cmd,arg,extra);
  if (count <= 0 || diagnostics::command(console,cmd,arg,count)) return;
  if (!strcmp(cmd,"help")) diagnostics::help();
  else if (!strcmp(cmd,"status")) status();
  else if (!strcmp(cmd,"gpio") || !strcmp(cmd,"axle") || !strcmp(cmd,"signals") ||
           !strcmp(cmd,"points") || !strcmp(cmd,"routes") || !strcmp(cmd,"bus"))
    Serial.printf("%s=unavailable drivers=disabled\n",cmd);
  else Serial.println("Unknown command. Type help.");
}
}

void setup() {
  diagnostics::beginSerial();
  diagnostics::resetReason();
  error = startup.start(store, rail::Mode::DEVICE);
  if (error == rail::Error::OK) error = rail::Error::LOCKED;
  Serial.printf("event=startup error=%u locked=1 outputs=disabled\n", unsigned(error));
  diagnostics::help();
}

void loop() {
  console.poll(Serial,handleLine);
  if (Serial.availableForWrite() >= 80 && console.due(millis())) diagnostics::metrics();
  yield();
}
#endif
