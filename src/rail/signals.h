#pragma once
#include "hardware.h"
#include "rail_config.h"

namespace rail {
struct Permission {
  Permission() = default;
  Permission(bool v, Millis time, Millis duration) : valid(v), updated(time), lifetime(duration) {}
  bool valid = false;
  Millis updated = 0, lifetime = 0;
  bool current(Millis now) const { return valid && lifetime && !elapsed(now,updated,lifetime); }
};
struct BlockRequest {
  Permission direction, section;
  bool claimed = true;
  SectionState state = SectionState::UNKNOWN;
  bool allows(Millis now) const {
    return state == SectionState::FREE && !claimed && direction.current(now) && section.current(now);
  }
};

class BlockSignals {
  RelayDriver& relays_;
  uint8_t active_ = 0;
  bool failed_ = false, breaking_ = true, initialized_ = false;
  Millis stopped_ = 0, release_;
 public:
  BlockSignals(RelayDriver& relays, Millis release) : relays_(relays), release_(release) {}
  void poll(const BlockRequest& a, const BlockRequest& b, Millis now);
  uint8_t active() const { return active_; }
  bool failed() const { return failed_; }
};

Bitmap orient(const Bitmap& input, uint8_t turns, bool mirror);
constexpr uint8_t textTurns = 1; // Clockwise quarter turns
class MainSignal {
  RelayDriver& relays_;
  MatrixDriver& matrix_;
  SignalSide side_;
  static constexpr uint8_t green_ = 1, yellow_ = 2;
  uint8_t rotation_, track_ = 0;
  bool mirror_, failed_ = false, initialized_ = false, crosses_ = false;
  Aspect aspect_ = Aspect::HALT;
  Millis since_ = 0;
  void halt();
 public:
  MainSignal(RelayDriver& relays, MatrixDriver& matrix, const HardwareProfile& profile, SignalSide side = SignalSide::EXIT)
      : relays_(relays), matrix_(matrix), side_(side),
        rotation_(side == SignalSide::ENTRY ? profile.entryRotation : profile.rotation),
        mirror_(side == SignalSide::ENTRY ? profile.entryMirror : profile.mirror) {}
  void poll(Aspect requested, uint8_t track, Permission grant, Millis now);
  void retainTrack(uint8_t track, Permission grant, Millis now);
  SignalSide side() const { return side_; }
  bool sharesRelays(const MainSignal& other) const { return &relays_ == &other.relays_; }
  Aspect aspect() const { return aspect_; }
  bool failed() const { return failed_; }
};
}
