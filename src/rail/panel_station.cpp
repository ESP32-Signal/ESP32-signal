#include <string.h>
#include "routes.h"

namespace rail {
namespace {
using A = PanelAction;
using C = CommandResult;
using P = PointPosition;
using D = DirectionState;
using R = RouteState;
constexpr uint8_t terminal = resultBit(C::REJECTED) | resultBit(C::FAILED) | resultBit(C::DONE);
D desired(A action) { return action == A::TO_A ? D::B_TO_A : D::A_TO_B; }
}

bool RouteManager::beginPanels() {
  const auto& c = direction_.config();
  if (c.pointCount && (!store_.loadLocks(locks_) || (locks_ >> c.pointCount))) return false;
  for (unsigned i = 0; i < c.pointCount; ++i) points_[i]->manualLock_ = locks_ & (1u << i);
  for (unsigned i = 0; i < c.routeCount; ++i)
    if (c.routes[i].lineBlock) block_ = c.routes[i].lineBlock;
  direction_.stationReports(this);
  return true;
}

void RouteManager::pollIdlePoints(Millis now) {
  for (auto p : points_)
    if (p && !p->reserved_) p->poll(now,{p->manualLock_,false,false});
}

void RouteManager::panelRequest(const Frame& f, Millis now) {
  const auto& c = direction_.config();
  PanelCommand cmd;
  if (!decodePanelCommand(c,f,cmd)) return;
  unsigned i = 0;
  while (i < c.panelCount && c.panels[i] != f.source) ++i;
  if (i == c.panelCount) return;
  auto& client = clients_[i];
  if (client.boot == f.boot && cmd.number <= client.command.number) return;
  if (client.boot && client.boot != f.boot && !newer(f.boot,client.boot)) return;
  client.boot = f.boot;
  client.command = cmd;
  client.results = resultBit(C::RECEIVED);
  auto reject = [&]() { client.results |= resultBit(C::REJECTED); };
  bool current = cmd.ticket == ticket_ && !elapsed(now,sent_,c.freshness);
  bool previous = cmd.ticket == previousTicket_ && !elapsed(now,previousSent_,c.freshness);
  if (!panelReady_ || cmd.stationBoot != stationBoot_ || panelGeneration_ != direction_.generation() ||
      (!current && !previous))
    return reject();

  bool pending = false;
  switch (cmd.action) {
    case A::ROUTE:
      if (state_ != R::IDLE || !lookup(cmd.object)) return reject();
      requestRoute(cmd.object);
      // The regular route step checks occupancy, direction, point locks and storage.
      return;
    case A::CANCEL:
      if (!active_ || active_->id != cmd.object || state_ == R::FAULT) return reject();
      fail(RouteFault::CANCELLED,now);
      break;
    case A::STOP:
      if (active_ && inbound() == (cmd.object == 2)) fail(RouteFault::CANCELLED,now);
      else (cmd.object == 1 ? exit_ : entry_).poll(Aspect::HALT,0,{},now);
      break;
    case A::TO_A: case A::TO_B:
      if (direction_.state() == desired(cmd.action) ||
          !direction_.request(desired(cmd.action))) return reject();
      pending = true;
      break;
    case A::TOGGLE: case A::LOCK: case A::UNLOCK: {
      if (!cmd.object || cmd.object > c.pointCount || state_ != R::IDLE) return reject();
      auto& changed = pointChanged_[cmd.object-1];
      if (changed && !newer(cmd.ticket,changed)) return reject();
      auto& point = *points_[cmd.object-1];
      if (point.reserved_ || point.fault() != PointFault::NONE ||
          (point.position() != P::STRAIGHT && point.position() != P::DIVERGING))
        return reject();
      if (cmd.action == A::TOGGLE) {
        client.target = point.position() == P::STRAIGHT ? P::DIVERGING : P::STRAIGHT;
        if (point.manualLock_ || point.detector_.read() != SectionState::FREE ||
            !point.request(client.target,now,{false,false,false})) {
          if (point.fault() == PointFault::NONE) return reject();
          client.results |= resultBit(C::ACCEPTED) | resultBit(C::FAILED);
          return;
        }
        pending = true;
      } else {
        bool lock = cmd.action == A::LOCK;
        if (point.manualLock_ == lock) return reject();
        uint8_t next = locks_ ^ (1u << (cmd.object-1));
        if (!store_.saveLocks(next)) {
          client.results |= resultBit(C::ACCEPTED) | resultBit(C::FAILED);
          return;
        }
        locks_ = next;
        point.manualLock_ = lock;
      }
      // A second desk cannot undo a change using the same displayed state.
      changed = ticket_;
      break;
    }
  }
  client.results |= resultBit(C::ACCEPTED);
  if (pending) client.results |= resultBit(C::RUNNING);
  else client.results |= resultBit(exit_.failed() || entry_.failed() ? C::FAILED : C::DONE);
}

void RouteManager::panelProgress(Millis now) {
  for (auto& client : clients_) {
    if (!client.results || (client.results & terminal)) continue;
    const auto& cmd = client.command;
    bool done = false, failed = false;
    if (cmd.action == A::ROUTE) {
      if (client.results == resultBit(C::RECEIVED) && !active_) {
        client.results |= resultBit(C::REJECTED);
        continue;
      }
      client.results |= resultBit(C::ACCEPTED) | resultBit(C::RUNNING);
      failed = route() != cmd.object || state_ == R::FAULT;
      done = state_ == R::CLEARED || state_ == R::OCCUPIED;
    } else if (cmd.action == A::TOGGLE) {
      auto& point = *points_[cmd.object-1];
      failed = point.fault() != PointFault::NONE;
      done = point.position() == client.target;
    } else {
      failed = direction_.state() == D::FAULT;
      done = direction_.allowsDeparture(desired(cmd.action),now);
    }
    if (failed || done) client.results |= resultBit(failed ? C::FAILED : C::DONE);
  }
}

bool RouteManager::prepare(Frame& f, Millis now, uint32_t generation) {
  const auto& c = direction_.config();
  if (!running_ || !c.panelCount || generation != direction_.generation()) return false;
  if (active_ && state_ == R::CLEARED) {
    // The publisher runs inside direction.poll, just before the route step.
    // Never rebroadcast a clearance whose inputs have already changed.
    AxleSnapshot a,b;
    if (generation_ != generation || elapsed(now,last_,c.freshness) ||
        !direction_.sections().stationCounters(a,b,now) || !authorized(now,true) ||
        !checkPoints(now,false) || a.event != local_.event || b.event != remote_.event ||
        !sectionsReady(now,false)) return false;
  }
  PanelState s;
  s.route = route();
  s.state = state_;
  s.fault = uint8_t(fault_);
  s.area = direction_.sections().view(c.adjacent[0].id,now).state;
  s.block = direction_.sections().view(block_,now).state;
  s.signal[0] = exit_.aspect();
  s.signal[1] = entry_.aspect();
  s.unknownSignals = exit_.failed() | (entry_.failed() << 1);
  s.direction = direction_.state();
  if ((s.direction == D::A_TO_B || s.direction == D::B_TO_A) &&
      !direction_.allowsContinuation(s.direction,now)) s.direction = D::UNKNOWN;
  s.requested = direction_.requested();
  for (unsigned i = 0; i < c.pointCount; ++i) {
    auto& p = *points_[i];
    auto& w = s.points[i];
    w.position = p.position();
    if (w.position == P::MOVING) w.target = p.target_;
    w.area = p.detector_.read();
    w.locked = p.manualLock_ || p.reserved_;
  }
  s.ticket = ticket_ == UINT32_MAX ? 1 : ticket_+1;
  for (unsigned n = 0; n < c.panelCount; ++n) {
    unsigned i = cursor_;
    cursor_ = (cursor_+1)%c.panelCount;
    const auto& client = clients_[i];
    if (!client.results) continue;
    s.recipient = c.panels[i];
    s.panelBoot = client.boot;
    s.number = client.command.number;
    s.results = client.results;
    break;
  }
  if (!encodePanelState(c,s,f)) return false;
  // Skip unchanged images while leaving four worst-case token rounds for refresh.
  bool continuous = panelReady_ && generation == panelGeneration_;
  Millis margin = 4*c.peerCount*tokenSlot(c);
  if (continuous && c.freshness > margin && !elapsed(now,sent_,c.freshness-margin) &&
      !memcmp(lastSnapshot_.payload,f.payload,32) &&
      !memcmp(lastSnapshot_.payload+36,f.payload+36,10)) return false;
  lastSnapshot_ = f;
  previousTicket_ = continuous ? ticket_ : 0;
  previousSent_ = sent_;
  ticket_ = s.ticket;
  panelGeneration_ = generation;
  sent_ = now;
  panelReady_ = true;
  return true;
}
}
