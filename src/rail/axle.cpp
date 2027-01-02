#include "axle.h"

namespace rail {
AxleCounter::AxleCounter(uint32_t boot, Millis debounce, Millis timeout)
    : debounce_(debounce), timeout_(timeout) {
  count_.boot = boot;
  if (!boot || !debounce || timeout <= debounce) fail(AxleFault::CONFIG);
}

void AxleCounter::Contact::update(bool value, Millis now, Millis debounce) {
  if (value != raw) {
    raw = value;
    changed = now;
  }
  if (elapsed(now, changed, debounce)) stable = raw;
}

void AxleCounter::fail(AxleFault reason) {
  fault_ = reason;
  count_.valid = false;
  count_.partial = true;
}

void AxleCounter::poll(Sample a, Sample b, Millis now) {
  if (fault_ != AxleFault::NONE) return;
  auto known = [](Sample s) { return s == Sample::ACTIVE || s == Sample::INACTIVE; };
  if (!known(a) || !known(b)) return fail(AxleFault::INVALID_INPUT);
  bool raw = a == Sample::ACTIVE || b == Sample::ACTIVE;
  if (!started_) {
    started_ = true;
    start_ = now;
    if (raw) return fail(AxleFault::START_OCCUPIED);
  }
  if (!count_.valid) {
    if (raw) return fail(AxleFault::START_OCCUPIED);
    count_.valid = elapsed(now, start_, debounce_);
    return;
  }
  if (raw && !monitoring_) {
    monitoring_ = true;
    start_ = now;
  }
  if (monitoring_ && elapsed(now, start_, timeout_)) return fail(AxleFault::TIMEOUT);

  a_.update(a == Sample::ACTIVE, now, debounce_);
  b_.update(b == Sample::ACTIVE, now, debounce_);
  uint8_t zone = a_.stable | (b_.stable << 1);
  // Only one contact may change at a time on the ring 0-1-3-2-0.
  if ((zone ^ previous_) == 3) return fail(AxleFault::SEQUENCE);
  if (!previous_ && zone) origin_ = zone;
  if (zone == 3) overlap_ = true;
  if (previous_ && !zone) {
    // A single pulse cannot distinguish a retreat from a missing second sensor.
    if (!overlap_) return fail(AxleFault::INCOMPLETE);
    overlap_ = false;
    if (previous_ != origin_) {
      if (origin_ == 1) ++count_.towardB;
      else ++count_.towardA;
      ++count_.event;
    }
    origin_ = 0;
  }
  previous_ = zone;
  // Hold partial even during a transient raw edge until both inputs settle.
  if (!zone && !raw && elapsed(now,a_.changed,debounce_) && elapsed(now,b_.changed,debounce_))
    monitoring_ = false;
  count_.partial = monitoring_;
}
}
