#pragma once
#include "hardware.h"

namespace rail {
class DigitalDetector final : public OccupancyDetector {
  const DigitalInput& free_;
 public:
  explicit DigitalDetector(const DigitalInput& input) : free_(input) {}
  SectionState read() const override {
    switch (free_.read()) {
      case Sample::ACTIVE: return SectionState::FREE;
      case Sample::INACTIVE: return SectionState::OCCUPIED;
      case Sample::FAULT: return SectionState::FAULT;
      default: return SectionState::UNKNOWN;
    }
  }
};

class RelayPointDriver final : public PointDriver {
  RelayDriver& relays_;
 public:
  explicit RelayPointDriver(RelayDriver& relays) : relays_(relays) {}
  bool command(uint8_t n, PointPosition target) override {
    if (!n || n > 3 || (target != PointPosition::STRAIGHT &&
                        target != PointPosition::DIVERGING)) return false;
    return relays_.setRelay(n + 4, target == PointPosition::DIVERGING);
  }
};

struct Interlock {
  Interlock() = default;
  Interlock(bool l, bool c, bool f) : locked(l), conflict(c), fault(f) {}
  bool locked = true, conflict = true, fault = true;
};
enum class PointFault : uint8_t { NONE, CONTACTS, LOST_POSITION, TIMEOUT, DRIVER, INTERLOCK };
class PointController {
  uint8_t number_;
  PointDriver& driver_;
  const DigitalInput &straight_, &diverging_;
  const OccupancyDetector& detector_;
  Millis travel_, start_ = 0;
  PointPosition position_ = PointPosition::UNKNOWN, target_ = PointPosition::UNKNOWN;
  friend class RouteManager;
  bool reserved_ = false, manualLock_ = false;
  PointFault fault_ = PointFault::NONE;
  void fail(PointFault fault);
 public:
  PointController(uint8_t number, PointDriver& driver, const DigitalInput& straight,
                  const DigitalInput& diverging, const OccupancyDetector& detector, Millis travel)
      : number_(number), driver_(driver), straight_(straight), diverging_(diverging),
        detector_(detector), travel_(travel) {}
  void poll(Millis now, Interlock guard);
  bool request(PointPosition target, Millis now, Interlock guard);
  PointPosition position() const { return position_; }
  PointFault fault() const { return fault_; }
};
}
