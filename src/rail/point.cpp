#include "point.h"

namespace rail {
using P = PointPosition;

void PointController::fail(PointFault fault) {
  fault_ = fault;
  position_ = P::FAULT;
}

void PointController::poll(Millis now, Interlock guard) {
  if (fault_ != PointFault::NONE) return;
  Sample s = straight_.read(), d = diverging_.read();
  if (s == Sample::FAULT || d == Sample::FAULT ||
      (s == Sample::ACTIVE && d == Sample::ACTIVE)) return fail(PointFault::CONTACTS);
  if (s == Sample::UNKNOWN || d == Sample::UNKNOWN) {
    if (position_ != P::UNKNOWN || guard.locked) fail(PointFault::CONTACTS);
    return;
  }
  P actual = s == Sample::ACTIVE ? P::STRAIGHT :
             d == Sample::ACTIVE ? P::DIVERGING : P::UNKNOWN;
  if (position_ == P::MOVING) {
    if (guard.locked || guard.conflict || guard.fault || detector_.read() != SectionState::FREE)
      return fail(PointFault::INTERLOCK);
    if (elapsed(now, start_, travel_)) return fail(PointFault::TIMEOUT);
    if (actual == target_) position_ = actual;
    return;
  }
  if (actual == P::UNKNOWN || (position_ != P::UNKNOWN && position_ != actual))
    return fail(PointFault::LOST_POSITION);
  position_ = actual;
}

bool PointController::request(P target, Millis now, Interlock guard) {
  if (reserved_ || manualLock_) return false;
  poll(now, guard);
  if (!number_ || number_ > 3 || !travel_ || guard.locked || guard.conflict || guard.fault ||
      detector_.read() != SectionState::FREE ||
      (position_ != P::STRAIGHT && position_ != P::DIVERGING) ||
      (target != P::STRAIGHT && target != P::DIVERGING)) return false;
  if (position_ == target) return true;
  if (!driver_.command(number_, target)) {
    fail(PointFault::DRIVER);
    return false;
  }
  target_ = target;
  position_ = P::MOVING;
  start_ = now;
  return true;
}
}
