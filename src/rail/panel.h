#pragma once
#include "direction.h"
#include "panel_frame.h"

namespace rail {
constexpr unsigned maxBanks = 4, maxChannels = maxBanks*32;
enum class Key : uint8_t {
  START, DESTINATION, LINE, SHUNT, POINT, SIGNAL, WGT, WSpT, WESpT, HaGT, FRT, RWT, StQT, LT
};
enum class Field : uint8_t {
  SECTION, UNMONITORED, STRAIGHT, DIVERGING, LOCKED, SIGNAL, SIGNAL_FAULT,
  TO_A, TO_B, BLOCK, FAULT, LINK, STUCK, IO_FAULT, LAMP_TEST, BUZZER
};
enum class Color : uint8_t { WHITE, RED, GREEN, YELLOW };
struct Button { uint8_t input; Key key; Id object; };
struct Lamp { uint8_t output; Field field; Id object; Color color; };
struct PathKeys { uint8_t start, destination; Id route; };
struct PanelPlan {
  char name[32] = {};
  uint8_t inputs = 0, outputs = 0;
  Millis debounce = 25, overlap = 50, stuck = 10000, blink = 500;
  uint8_t buttons = 0, lamps = 0, paths = 0;
  Button button[maxChannels] = {};
  Lamp lamp[maxChannels] = {};
  PathKeys path[maxRoutes] = {};
};
enum class PanelError : uint8_t { OK, CONFIG, TIMING, BANK, INPUT, OUTPUT, OBJECT, PATH, FUNCTION };
PanelError validatePanel(const Config& panel, const Config& station, const PanelPlan& plan);

struct PanelIO {
  virtual bool readBank(uint8_t bank, uint32_t& pressed) = 0;
  virtual bool writeBank(uint8_t bank, uint32_t lit) = 0;
  virtual ~PanelIO() = default;
};
struct SimulatedPanelIO final : PanelIO {
  uint32_t pressed[maxBanks] = {}, lit[maxBanks] = {};
  uint8_t inputFaults = 0, outputFaults = 0;
  bool readBank(uint8_t bank, uint32_t& value) override {
    if (bank >= maxBanks || (inputFaults & (1u << bank))) return false;
    value = pressed[bank];
    return true;
  }
  bool writeBank(uint8_t bank, uint32_t value) override {
    if (bank >= maxBanks || (outputFaults & (1u << bank))) return false;
    lit[bank] = value;
    return true;
  }
};

struct Chord {
  const Button *first = nullptr, *second = nullptr;
};
class PanelKeys {
  struct Contact {
    Millis changed = 0, since = 0;
    bool raw = false, stable = false;
  } keys_[maxChannels];
  bool blocked_ = true, started_ = false, stuck_ = false, test_ = false;
  uint8_t first_ = 0, second_ = 0;
  Millis together_ = 0, released_ = 0;
 public:
  Chord scan(const PanelPlan& plan, const uint32_t* input, Millis now, bool enabled);
  bool stuck() const { return stuck_; }
  bool testing() const { return test_; }
};

struct Diagnostics {
  bool synced = false, stuck = false, testing = false, acknowledged = false;
  uint8_t inputs = 0, outputs = 0;
  bool ioFault() const { return inputs || outputs; }
};
bool panelAlarm(const PanelState& s, const Config& station, const Diagnostics& diag);
bool illuminated(const Lamp& lamp, const Config& station, const PanelState& state,
                 const Diagnostics& diag, bool onPhase);

class ControlPanel final : private BusPublisher {
  DirectionManager& direction_;
  PanelIO& io_;
  const PanelPlan& plan_;
  const Config& station_;
  PanelKeys keys_;
  PanelState state_;
  Diagnostics diag_;
  PanelCommand cmd_;
  uint32_t boot_ = 0, generation_ = 0, stationBoot_ = 0;
  Millis seen_ = 0, issued_ = 0;
  bool running_ = false, pending_ = false, waiting_ = false, alarm_ = false;
  uint8_t results_ = 0;
  void invalidate();
  bool prepare(Frame& f, Millis now, uint32_t generation) override;
  void action(Chord keys, Millis now);
  void render(Millis now);
 public:
  // The validated station catalog and wiring plan remain immutable for this lifetime.
  ControlPanel(DirectionManager& direction, PanelIO& io, const PanelPlan& plan, const Config& station)
    : direction_(direction), io_(io), plan_(plan), station_(station) {}
  PanelError begin(uint32_t boot);
  bool poll(BusManager& bus, BusPort& port, Millis now, Frame& other);
  const Diagnostics& diagnostics() const { return diag_; }
  const PanelState& state() const { return state_; }
  uint8_t results() const { return results_; }
  uint32_t requestNumber() const { return cmd_.number; }
};
}
