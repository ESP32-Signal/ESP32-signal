#pragma once
#include "direction.h"
#include "panel_frame.h"
#include "point.h"
#include "signals.h"

namespace rail {
// Atomic durable record for this station and exact configuration. Zero means idle.
// Missing, corrupt or incompatible records must fail closed.
struct RouteStore {
  virtual bool load(Id& route) = 0;
  virtual bool save(Id route) = 0;
  // Panel-equipped stations must also persist manual point locks.
  virtual bool loadLocks(uint8_t&) { return false; }
  virtual bool saveLocks(uint8_t) { return false; }
  virtual ~RouteStore() = default;
};

enum class RouteFault : uint8_t {
  NONE, CONFIG, STORAGE, RESTART, LINK, COUNTER, SECTION, POINT, DIRECTION, OUTPUT, CANCELLED
};

class RouteManager : private BusPublisher {
  struct Client {
    PanelCommand command;
    uint32_t boot = 0;
    uint8_t results = 0;
    PointPosition target = PointPosition::UNKNOWN;
  } clients_[maxPanels];
  uint8_t locks_ = 0, cursor_ = 0;
  uint32_t ticket_ = 0, panelGeneration_ = 0, stationBoot_ = 0;
  Millis sent_ = 0, previousSent_ = 0;
  uint32_t previousTicket_ = 0, pointChanged_[maxPoints] = {};
  Frame lastSnapshot_;
  Id block_ = 0;
  bool panelReady_ = false;
  bool prepare(Frame& f, Millis now, uint32_t generation) override;
  void panelRequest(const Frame& f, Millis now);
  void panelProgress(Millis now);
  void requestRoute(Id route);
  bool beginPanels();
  void pollIdlePoints(Millis now);
  DirectionManager& direction_;
  MainSignal &exit_, &entry_;
  RouteStore& store_;
  PointController* points_[maxPoints] = {};
  const Route* active_ = nullptr;
  RouteState state_ = RouteState::FAULT;
  RouteFault fault_ = RouteFault::CONFIG;
  uint32_t generation_ = 0, version_ = 0;
  AxleSnapshot local_, remote_;
  Millis last_ = 0;
  Id reportedRoute_ = 0;
  bool pendingStatus_ = false;
  bool running_ = false, release_ = false, completed_ = false;
  const Route* lookup(Id id) const;
  bool train() const;
  bool inbound() const;
  bool authorized(Millis now, bool existing) const;
  bool sectionsReady(Millis now, bool release) const;
  bool checkPoints(Millis now, bool free);
  void reserve(bool locked);
  void stop(Millis now);
  void fail(RouteFault fault, Millis now);
  void step(Millis now);
  void operate(const Frame& frame, Millis now);
 public:
  RouteManager(DirectionManager& direction, MainSignal& exit, MainSignal& entry, RouteStore& store)
      : direction_(direction), exit_(exit), entry_(entry), store_(store) {}
  bool begin(PointController* const* points, unsigned count, Millis now);
  // Replaces DirectionManager::poll at the station. Passes unrelated frames through.
  bool poll(BusManager& bus, BusPort& port, const AxleSnapshot& axle, Millis now, Frame& other);
  RouteState state() const { return state_; }
  RouteFault fault() const { return fault_; }
  Id route() const { return active_ ? active_->id : 0; }
  bool lineClaim() const;
  bool status(Frame& frame) const;
};
}
