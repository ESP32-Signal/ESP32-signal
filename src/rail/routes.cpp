#include "routes.h"

namespace rail {
namespace {
using R = RouteState;
using F = RouteFault;
using T = RouteType;
using S = SectionState;
using D = DirectionState;
bool changed(const AxleSnapshot& a, const AxleSnapshot& b) {
  return a.towardA != b.towardA || a.towardB != b.towardB;
}
bool wrongWay(const AxleSnapshot& before, const AxleSnapshot& after, Inbound in, bool entering) {
  bool towardB = (in == Inbound::TOWARD_B) == entering;
  return towardB ? before.towardA != after.towardA : before.towardB != after.towardB;
}
}

const Route* RouteManager::lookup(Id id) const {
  const auto& c = direction_.config();
  for (unsigned i = 0; i < c.routeCount; ++i)
    if (c.routes[i].id == id) return &c.routes[i];
  return nullptr;
}

bool RouteManager::train() const {
  return active_ && (active_->type == T::ENTRY || active_->type == T::EXIT);
}

bool RouteManager::inbound() const {
  return active_->type == T::ENTRY || active_->type == T::SHUNTING_ENTRY;
}

bool RouteManager::lineClaim() const {
  return !running_ || (train() && state_ != R::REQUESTED);
}

void RouteManager::reserve(bool locked) {
  for (unsigned i = 0; i < maxPoints; ++i)
    if (points_[i] && (!active_ || (active_->pointMask & (1u << i))))
      points_[i]->reserved_ = locked;
}

void RouteManager::stop(Millis now) {
  exit_.poll(Aspect::HALT,0,{},now);
  entry_.poll(Aspect::HALT,0,{},now);
}

void RouteManager::fail(F reason, Millis now) {
  stop(now);
  state_ = R::FAULT;
  fault_ = reason;
  release_ = false;
  reserve(true);
}

bool RouteManager::begin(PointController* const* points, unsigned count, Millis now) {
  stop(now);
  const auto& c = direction_.config();
  if (running_) {
    fail(F::CONFIG,now);
    running_ = false;
    return false;
  }
  if (count != c.pointCount || count > maxPoints || (count && !points) ||
      c.role != ModuleType::STATION || (!direction_.dispatcher() && !c.panelCount) || !c.routeCount ||
      exit_.side() != SignalSide::EXIT || entry_.side() != SignalSide::ENTRY ||
      exit_.sharesRelays(entry_) ||
      exit_.failed() || entry_.failed()) return false;
  for (unsigned i = 0; i < count; ++i) {
    if (!points[i] || points[i]->number_ != i+1) return false;
    points_[i] = points[i];
  }
  reserve(true);
  Id saved = 0;
  if (!store_.load(saved) || (saved && !(active_ = lookup(saved)))) {
    fault_ = F::STORAGE;
    return false;
  }
  if (c.panelCount && !beginPanels()) {
    fault_ = F::STORAGE;
    return false;
  }
  running_ = true;
  last_ = now;
  generation_ = direction_.generation();
  if (saved) {
    reportedRoute_ = saved;
    pendingStatus_ = true;
    fault_ = F::RESTART;
    for (unsigned i = 0; i < count; ++i)
      points_[i]->reserved_ = active_->pointMask & (1u << i);
  } else {
    reserve(false);
    state_ = R::IDLE;
    fault_ = F::NONE;
  }
  return true;
}

bool RouteManager::authorized(Millis now, bool existing) const {
  if (!train()) return true;
  const auto& c = direction_.config();
  D d = (c.address == c.ends[0]) != inbound() ? D::A_TO_B : D::B_TO_A;
  if (!direction_.version() || version_ != direction_.version()) return false;
  if (existing) return direction_.holdsClaim(d,version_,now);
  return inbound() ? direction_.allowsContinuation(d,now)
                   : direction_.allowsDeparture(d,now);
}

bool RouteManager::sectionsReady(Millis now, bool release) const {
  auto& sections = direction_.sections();
  S area = sections.view(active_->shuntingSection,now).state;
  if (!release && active_->type == T::SHUNTING_ENTRY) {
    if (area != S::OCCUPIED) return false;
  } else if (area != S::FREE) return false;
  if (!train()) return true;
  S block = sections.view(active_->lineBlock,now).state;
  return block == (!release && inbound() ? S::OCCUPIED : S::FREE);
}

bool RouteManager::checkPoints(Millis now, bool free) {
  bool setting = state_ == R::SETTING;
  for (unsigned i = 0; i < maxPoints; ++i) {
    if (!(active_->pointMask & (1u << i))) continue;
    auto& p = *points_[i];
    p.poll(now,{!setting,false,false});
    S s = p.detector_.read();
    if (p.fault() != PointFault::NONE || (s != S::FREE && (free || s != S::OCCUPIED)))
      return false;
    if (p.position() != active_->required[i] && !(setting && p.position() == PointPosition::MOVING))
      return false;
  }
  return true;
}

void RouteManager::requestRoute(Id id) {
  // All configured paths share the single shunting section.
  if (state_ != R::IDLE || !(active_ = lookup(id))) return;
  reportedRoute_ = id;
  pendingStatus_ = true;
  state_ = R::REQUESTED;
  version_ = direction_.version();
  generation_ = direction_.generation();
  completed_ = false;
}

void RouteManager::operate(const Frame& frame, Millis now) {
  OperatorRequest r;
  if (!unpackRequest(frame,direction_.config(),direction_.dispatcher(),r)) return;
  if (r.action == OperatorAction::REQUEST_ROUTE) {
    requestRoute(r.route);
  } else if (active_ && active_->id == r.route) {
    if (r.action == OperatorAction::CANCEL_ROUTE) {
      if (state_ == R::REQUESTED) {
        active_ = nullptr;
        state_ = R::IDLE;
      } else fail(F::CANCELLED,now);
    } else if (r.action == OperatorAction::RELEASE_ROUTE &&
               (state_ == R::FAULT || state_ == R::OCCUPIED)) release_ = true;
  }
}

void RouteManager::step(Millis now) {
  if (!active_) return;
  const auto& c = direction_.config();
  auto& sections = direction_.sections();
  AxleSnapshot a,b;
  bool counters = sections.stationCounters(a,b,now);
  if (state_ == R::REQUESTED) {
    if (!counters || !sectionsReady(now,false) || !authorized(now,false)) {
      active_ = nullptr;
      state_ = R::IDLE;
      return;
    }
    for (unsigned i = 0; i < c.pointCount; ++i) {
      if (!(active_->pointMask & (1u << i))) continue;
      auto& p = *points_[i];
      p.poll(now,{false,false,false});
      if (p.manualLock_ || p.reserved_ || p.detector_.read() != S::FREE || p.fault() != PointFault::NONE ||
          (p.position() != PointPosition::STRAIGHT && p.position() != PointPosition::DIVERGING)) {
        active_ = nullptr;
        state_ = R::IDLE;
        return;
      }
    }
    if (!store_.save(active_->id)) return fail(F::STORAGE,now);
    local_ = a;
    remote_ = b;
    state_ = R::SETTING;
    for (unsigned i = 0; i < c.pointCount; ++i) {
      if ((active_->pointMask & (1u << i)) &&
          !points_[i]->request(active_->required[i],now,{false,false,false}))
        return fail(F::POINT,now);
    }
    reserve(true);
    return;
  }
  if (release_ || state_ == R::RELEASING) {
    release_ = false;
    bool safe = counters && sectionsReady(now,true) && checkPoints(now,true) &&
                !exit_.failed() && !entry_.failed();
    if (state_ == R::RELEASING) {
      if (!safe || generation_ != direction_.generation() || elapsed(now,last_,c.freshness))
        return fail(F::SECTION,now);
      if (!store_.save(0)) return fail(F::STORAGE,now);
      reserve(false);
      active_ = nullptr;
      state_ = R::IDLE;
      fault_ = F::NONE;
      return;
    }
    if (safe && (state_ == R::FAULT || (generation_ == direction_.generation() &&
        !elapsed(now,last_,c.freshness) && authorized(now,true)))) {
      stop(now);
      if (exit_.failed() || entry_.failed()) return fail(F::OUTPUT,now);
      generation_ = direction_.generation();
      state_ = R::RELEASING;
      return;
    }
    // A denied release never suppresses monitoring or clears the entry display.
  }
  if (state_ == R::FAULT) {
    checkPoints(now,false);
    return;
  }
  if (generation_ != direction_.generation() || elapsed(now,last_,c.freshness))
    return fail(F::LINK,now);
  if (!counters || a.boot != local_.boot || b.boot != remote_.boot) return fail(F::COUNTER,now);
  const auto& area = c.adjacent[0];
  bool az1 = changed(local_,a), az2 = changed(remote_,b);
  if (train() && sections.view(active_->lineBlock,now).state == S::FAULT)
    return fail(F::SECTION,now);
  if (wrongWay(local_,a,area.localIn,!inbound()) || wrongWay(remote_,b,area.remoteIn,inbound()) ||
      (!train() && az2)) return fail(F::COUNTER,now);
  if (state_ == R::SETTING || state_ == R::LOCKED) {
    if (az1 || az2 || !sectionsReady(now,false)) return fail(F::SECTION,now);
    if (!authorized(now,false)) return fail(F::DIRECTION,now);
    if (!checkPoints(now,true)) return fail(F::POINT,now);
    if (state_ == R::SETTING) {
      for (unsigned i = 0; i < c.pointCount; ++i)
        if ((active_->pointMask & (1u << i)) && points_[i]->position() == PointPosition::MOVING)
          return;
      state_ = R::LOCKED;
      return;
    }
    state_ = R::CLEARED;
  }
  if (!checkPoints(now,false)) return fail(F::POINT,now);
  if (!authorized(now,true))
    return fail(F::DIRECTION,now);
  auto& signal = inbound() ? entry_ : exit_;
  Permission grant{true,now,c.freshness};
  if (state_ == R::CLEARED) {
    bool first = active_->type == T::ENTRY ? az2 : az1;
    if (first) state_ = R::OCCUPIED;
    else {
      if (az1 || az2) return fail(F::COUNTER,now);
      if (!a.partial && !b.partial && !sectionsReady(now,false)) return fail(F::SECTION,now);
      signal.poll(active_->aspect,active_->track,grant,now);
    }
  }
  if (state_ == R::OCCUPIED) {
    if (active_->type == T::ENTRY && az1 && sectionsReady(now,true) && checkPoints(now,true))
      completed_ = true;
    if (active_->type == T::ENTRY && !completed_) entry_.retainTrack(active_->track,grant,now);
    else stop(now);
  }
  if (exit_.failed() || entry_.failed()) fail(F::OUTPUT,now);
}

bool RouteManager::poll(BusManager& bus, BusPort& port, const AxleSnapshot& axle,
                        Millis now, Frame& other) {
  if (!running_) return false;
  R before = state_;
  if (direction_.config().panelCount) {
    stationBoot_ = axle.boot;
    pollIdlePoints(now);
  }
  bool pass = direction_.poll(bus,port,axle,lineClaim(),now,other);
  if (pass && other.length == panelCommandSize &&
      (other.type == Message::ROUTE_REQUEST || other.type == Message::DIRECTION_REQUEST ||
       (other.type >= Message::POINT_TOGGLE_REQUEST && other.type <= Message::SIGNAL_STOP_REQUEST))) {
    panelRequest(other,now);
    pass = false;
  }
  if (pass && (other.type == Message::ROUTE_REQUEST || other.type == Message::ROUTE_RELEASE)) {
    operate(other,now);
    pass = false;
  }
  step(now);
  panelProgress(now);
  last_ = now;
  // Short intermediate states can change before the next token.
  // Report the resulting state, never use status as a movement authority.
  if (state_ != before) pendingStatus_ = true;
  if (pendingStatus_ && state_ != R::SETTING && state_ != R::LOCKED && state_ != R::RELEASING) {
    Frame report;
    if (status(report) && bus.queue(report,now)) pendingStatus_ = false;
  }
  return pass;
}

bool RouteManager::status(Frame& f) const {
  if (!reportedRoute_) return false;
  f = Frame{};
  f.type = Message::ROUTE_STATUS;
  f.length = 3;
  put16(f.payload,reportedRoute_);
  f.payload[2] = uint8_t(state_);
  return true;
}
}
