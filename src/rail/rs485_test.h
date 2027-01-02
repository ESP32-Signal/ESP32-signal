#pragma once
#include "bus.h"

namespace rail {
// Raw scope pattern for a disconnected bench. Never attach to the token ring.
class Rs485Test {
  Millis started_ = 0, last_ = 0;
  bool active_ = false, failed_ = false;
  unsigned sent_ = 0;
 public:
  static constexpr unsigned baud = 19200, duration = 10000, interval = 2;
  bool active() const { return active_; }
  bool failed() const { return failed_; }
  unsigned sent() const { return sent_; }
  void start(Millis now) {
    started_ = now;
    sent_ = 0;
    failed_ = false;
    active_ = true;
  }
  void stop() { active_ = false; }
  void poll(BusPort& port, Millis now) {
    if (!active_) return;
    if (elapsed(now,started_,duration)) return stop();
    if ((sent_ && !elapsed(now,last_,interval)) || port.busy()) return;
    Packet pattern;
    pattern.size = 1;
    pattern.bytes[0] = 0x55;
    if (!port.transmit(pattern)) {
      failed_ = true;
      return stop();
    }
    last_ = now;
    ++sent_;
  }
};
}
