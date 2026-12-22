#pragma once
#include "hardware.h"

namespace rail {
enum class AxleFault : uint8_t { NONE, INVALID_INPUT, START_OCCUPIED, SEQUENCE, TIMEOUT, CONFIG, INCOMPLETE };
class AxleCounter {
  struct Contact {
    bool raw = false, stable = false;
    Millis changed = 0;
    void update(bool value, Millis now, Millis debounce);
  } a_, b_;
  Millis debounce_, timeout_, start_ = 0;
  bool started_ = false, monitoring_ = false, overlap_ = false;
  uint8_t previous_ = 0, origin_ = 0;
  AxleSnapshot count_;
  AxleFault fault_ = AxleFault::NONE;
  void fail(AxleFault reason);
 public:
  AxleCounter(uint32_t boot, Millis debounce, Millis timeout);
  void poll(Sample a, Sample b, Millis now);
  const AxleSnapshot& snapshot() const { return count_; }
  AxleFault fault() const { return fault_; }
};
}
