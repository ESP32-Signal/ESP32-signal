#if defined(ARDUINO) && defined(RAIL_PANEL_BENCH)
#include "esp_bus.h"
#include "panel_example.h"
#include <Arduino.h>
#include "serial_debug.h"
#include "gpio_report.h"

namespace {
using namespace rail;
static_assert(RAIL_ADDRESS == 6 || RAIL_ADDRESS == 7, "Example panels use address 6 or 7");
diagnostics::Console console;
Config desk, station;
PanelPlan plan;
BusManager bus;
DirectionManager direction;
EspBusPort uart;
SimulatedPanelIO io;
ControlPanel panel(direction,io,plan,station);
bool ready = false, connected = false;

Pin serialPin(int gpio, Startup startup) {
  Pin pin;
  if (gpio < 0 || gpio > 39 || gpio == 1 || gpio == 3) return pin;
  pin.gpio = gpio;
  pin.active = Level::HIGH_ACTIVE;
  pin.startup = startup;
  return pin;
}

void configure() {
  desk.role = ModuleType::CONTROL_PANEL;
  desk.line = 9;
  desk.station = 10;
  desk.stationEnd = 1;
  desk.panelRevision = 1;
  desk.ends[0] = 1;
  desk.ends[1] = 5;
  desk.peerCount = 7;
  for (unsigned i = 0; i < 7; ++i) desk.peers[i] = i+1;
  desk.freshness = 3500;
  desk.hardware.id = 1;
  desk.hardware.mode = Mode::SIMULATION;
  station = desk; // Read-only object catalog for checking the plan.
  station.role = ModuleType::STATION;
  station.address = 1;
  station.counter = 101;
  station.panelCount = 2;
  station.panels[0] = 6;
  station.panels[1] = 7;
  station.debounce = 2;
  station.passage = 500;
  station.travel = 1800;
  station.pointCount = 1;
  station.pointSections[0] = 12;
  auto& area = station.adjacent[0];
  area.id = 1;
  area.type = SectionType::SHUNTING_SECTION;
  area.neighbor = 2;
  area.neighborCounter = 102;
  area.owner = 1;
  area.localIn = Inbound::TOWARD_B;
  area.remoteIn = Inbound::TOWARD_A;
  station.routeCount = 4;
  for (unsigned i = 0; i < station.routeCount; ++i) {
    auto& r = station.routes[i];
    r.id = r.track = i+1;
    r.type = RouteType(i);
    r.shuntingSection = 1;
    r.lineBlock = i < 2 ? 2 : 0;
    r.aspect = i < 2 ? Aspect::FREI_REDUCED : Aspect::SHUNTING;
    r.pointMask = 1;
    r.required[0] = i == 1 ? PointPosition::DIVERGING : PointPosition::STRAIGHT;
    r.conflicts = 15 ^ (1u << i);
  }
  desk.address = RAIL_ADDRESS;
  desk.controlledStation = 1;
  desk.hardware.rx = serialPin(RAIL_RX,Startup::UNSET);
  desk.hardware.tx = serialPin(RAIL_TX,Startup::INACTIVE);
  desk.hardware.enable = serialPin(RAIL_DE,Startup::INACTIVE);
  examplePanel(plan);
}

bool readKeys(const char* text) {
  uint32_t banks[2];
  if (!diagnostics::parseMasks(text,banks)) return false;
  io.pressed[0] = banks[0];
  io.pressed[1] = banks[1];
  return true;
}

void reportPanel() {
  Serial.printf("led=%08lx %08lx sync=%u test=%u request=%lu result=%u\n",
                (unsigned long)io.lit[0],(unsigned long)io.lit[1],
                panel.diagnostics().synced,panel.diagnostics().testing,
                (unsigned long)panel.requestNumber(),unsigned(panel.results()));
}

bool handleLine(const char* cmd) {
  const auto& d = panel.diagnostics();
  const auto& s = panel.state();
  if (!strcmp(cmd,"status"))
    Serial.printf("panel=%u ready=%d bus=%d sync=%d stuck=%d test=%d ioFault=%d\n",
                  unsigned(desk.address),ready,connected,d.synced,d.stuck,d.testing,d.ioFault());
  else if (!strcmp(cmd,"bus")) {
    const auto& stats = bus.stats();
    Serial.printf("connected=%d tx=%u rx=%u crc=%u timeouts=%u\n",connected,
                  unsigned(stats.sent),unsigned(stats.received),unsigned(stats.crc),unsigned(stats.timeouts));
  } else if (!strcmp(cmd,"gpio"))
    Serial.printf("simulated keys=%08lx %08lx led=%08lx %08lx\n",
                  (unsigned long)io.pressed[0],(unsigned long)io.pressed[1],
                  (unsigned long)io.lit[0],(unsigned long)io.lit[1]);
  else if (!strcmp(cmd,"panel")) reportPanel();
  else if (!strcmp(cmd,"signals") || !strcmp(cmd,"points") || !strcmp(cmd,"routes")) {
    if (!d.synced) Serial.println("state=unavailable sync=0");
    else if (!strcmp(cmd,"signals"))
      Serial.printf("exit=%u entry=%u unknownMask=%u\n",
                    unsigned(s.signal[0]),unsigned(s.signal[1]),unsigned(s.unknownSignals));
    else if (!strcmp(cmd,"routes"))
      Serial.printf("route=%u state=%u fault=%u\n",unsigned(s.route),unsigned(s.state),unsigned(s.fault));
    else for (unsigned i = 0; i < station.pointCount; ++i) {
      const auto& w = s.points[i];
      Serial.printf("W%u position=%u target=%u area=%u locked=%d\n",
                    i+1,unsigned(w.position),unsigned(w.target),unsigned(w.area),w.locked);
    }
  } else return false;
  return true;
}
}

void setup() {
  diagnostics::beginSerial();
  configure();
  bool offline = RAIL_RX == -1 && RAIL_TX == -1 && RAIL_DE == -1;
  if (!offline) desk.hardware.mode = Mode::DEVICE;
  uint32_t boot = offline ? 1 : nextBootId();
  ready = boot && bus.begin(desk,boot,millis()) &&
          direction.begin(desk,desk.hardware.mode,bus.generation()) &&
          panel.begin(boot) == PanelError::OK;
  if (ready && !offline) connected = uart.begin(desk.hardware,desk.baud);
  reportBusPins(Serial,desk.hardware,connected);
  Serial.println("gpio panel_io=simulated");
  Serial.printf("panel=%u ready=%u bus=%u\n",unsigned(desk.address),ready,connected);
}

void loop() {
  diagnostics::service(console,"bus gpio panel signals points routes",handleLine,readKeys);
  if (ready) {
    Frame other;
    Millis now = millis();
    panel.poll(bus,uart,now,other);
    static Millis last = 0;
    if (console.periodic() && elapsed(now,last,250) && Serial.availableForWrite() >= 80) {
      last = now;
      reportPanel();
    }
  }
  yield();
}
#endif
