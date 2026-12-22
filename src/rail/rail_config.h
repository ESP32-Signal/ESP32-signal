#pragma once
#include "frame.h"

namespace rail {
constexpr uint16_t schema = 6;
constexpr unsigned maxPanels = 4, maxPeers = 32, maxRoutes = 16, maxPoints = 3;

enum class Level : uint8_t { UNSET, LOW_ACTIVE, HIGH_ACTIVE };
enum class Startup : uint8_t { UNSET, INACTIVE, ISOLATED };
struct Pin {
  int8_t gpio = -1;
  Level active = Level::UNSET;
  Startup startup = Startup::UNSET;
};
inline bool usablePin(const Pin& pin, Startup mode) {
  int n = pin.gpio;
  return n >= 0 && n < (mode == Startup::UNSET ? 40 : 34) &&
         (n < 6 || n > 11) && n != 20 && n != 24 && (n < 28 || n > 31) &&
         pin.startup == mode && (pin.active == Level::LOW_ACTIVE || pin.active == Level::HIGH_ACTIVE);
}
enum class SignalSide { EXIT, ENTRY };
struct HardwareProfile {
  Id id = 0;
  Mode mode = Mode::DEVICE;
  bool dualSignal = false, entryFirst = false;
  uint8_t entryRotation = 0, entryBrightness = 4;
  bool entryMirror = true;
  Pin entryAxle[2], sda, scl;
  uint8_t mcpAddress = 0;
  struct McpContacts { uint8_t straight, diverging, free; } mcp[maxPoints] = {};
  Pin relay[8], axle[2], rx, tx, enable, data, clock, select;
  struct Contacts { Pin straight, diverging, free; } contacts[maxPoints];
  uint8_t rotation = 0, brightness = 0; // quarter turns
  bool mirror = false;
};
enum class Inbound : uint8_t { UNSET, TOWARD_A, TOWARD_B };
struct Section {
  Id id = 0;
  SectionType type = SectionType::LINE_BLOCK;
  Address neighbor = 0, owner = 0;
  Id neighborCounter = 0;
  Inbound localIn = Inbound::UNSET, remoteIn = Inbound::UNSET;
};
struct Route {
  Id id = 0;
  RouteType type = RouteType::ENTRY;
  uint8_t track = 0;
  Aspect aspect = Aspect::HALT;
  PointPosition required[maxPoints] = {};
  uint8_t pointMask = 0;
  uint16_t conflicts = 0; // table index bits
  Id lineBlock = 0, shuntingSection = 0;
};
struct Config {
  uint16_t version = schema;
  Address address = 0;
  ModuleType role = ModuleType::BLOCK_POST;
  Id line = 0, station = 0, stationEnd = 0, counter = 0;
  Address controlledStation = 0;
  Id panelRevision = 0;
  uint8_t panelCount = 0;
  Address panels[maxPanels] = {};
  Address ends[2] = {};
  Section adjacent[2];
  Id pointSections[maxPoints] = {};
  uint8_t pointCount = 0, routeCount = 0;
  Route routes[maxRoutes];
  uint32_t baud = 19200;
  Millis busGuard = 5;
  uint8_t peerCount = 0;
  Address peers[maxPeers] = {};
  Millis debounce = 0, passage = 0, freshness = 0, travel = 0, relayRelease = 0;
  HardwareProfile hardware;
};

inline Millis tokenSlot(const Config& c) {
  if (c.baud < 1200 || c.baud > 1000000 || !c.busGuard || c.busGuard > 1000) return 0;
  return (maxWire*10000u + c.baud-1)/c.baud + 3*c.busGuard;
}

enum class Error : uint8_t {
  OK = 0, VERSION = 1, IDENTITY = 2, BUS = 3, TIMING = 4,
  TOPOLOGY = 5, PROFILE = 6, ROUTE = 7, STORAGE = 8, LOCKED = 9
};
Error validate(const Config& config, Mode runtime);

struct ConfigStore {
  virtual bool load(Config& out) = 0;
  virtual bool save(const Config& config) = 0;
  virtual ~ConfigStore() = default;
};

class StartupCheck {
  Config config_;
 public:
  Error start(ConfigStore& store, Mode mode) {
    config_ = Config{};
    return store.load(config_) ? validate(config_, mode) : Error::STORAGE;
  }
};
}
