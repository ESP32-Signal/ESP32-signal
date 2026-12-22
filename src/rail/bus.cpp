#include "panel_frame.h"
#include "bus.h"

namespace rail {
int BusManager::index(Address a) const {
  for (int i = 0; i < size_; ++i) if (ring_[i] == a) return i;
  return -1;
}

bool BusManager::begin(const Config& c, uint32_t boot, Millis now, uint32_t initialSequence) {
  *this = BusManager{};
  if (c.peerCount < 2 || c.peerCount > maxPeers || !boot || !c.freshness ||
      !tokenSlot(c) ||
      c.role > ModuleType::CONTROL_PANEL) return false;
  guard_ = c.busGuard;
  slot_ = tokenSlot(c);
  for (int i = 0; i < c.peerCount; ++i) {
    Address a = c.peers[i];
    if (!a || a == broadcast || index(a) >= 0) return false;
    ring_[size_++] = a;
  }
  int id = index(c.address);
  if (id < 0 || c.freshness <= size_*slot_ || c.freshness >= 0x80000000u) return false;
  self_ = id;
  role_ = c.role;
  signalPeer_ = c.adjacent[0].neighbor;
  boot_ = boot;
  sequence_ = initialSequence;
  activity_ = now;
  freshness_ = c.freshness;
  running_ = true;
  return true;
}

bool BusManager::online(Address a, Millis now) const {
  int i = index(a);
  return running_ && i >= 0 && peers_[i].online && !elapsed(now,peers_[i].seen,freshness_);
}

void BusManager::invalidate() {
  pending_ = available_ = challenge_ = false;
  ++generation_;
}

bool BusManager::queue(const Frame& f, Millis now) {
  if (f.type == Message::STATE_SNAPSHOT || f.type == Message::SECTION_STATUS || f.type == Message::AXLE_COUNTER_STATUS ||
      (f.type >= Message::DIRECTION_PREPARE && f.type <= Message::DIRECTION_STATUS)) return false;
  if (!running_ || pending_ || f.type <= Message::TOKEN || !validMessage(f) ||
      (f.source && f.source != ring_[self_]) || f.destination == ring_[self_]) return false;
  if (directed(f.type) && (!synchronized_ || !online(f.destination,now))) return false;
  if (f.type == Message::SIGNAL_COMMAND &&
      (role_ != ModuleType::STATION || f.destination != signalPeer_)) return false;
  outbound_ = f;
  queuedAt_ = now;
  pending_ = true;
  return true;
}

bool BusManager::matchesChallenge(const Frame& f, Millis now) const {
  if (!directed(f.type)) return true;
  if (!challenge_ || !online(ring_[self_],now) ||
      get32(f.payload) != boot_ || get32(f.payload+4) != sequence_) return false;
  // The target's own transmission predates the command. No shared clock is needed.
  return f.type != Message::SIGNAL_COMMAND ||
         !elapsed(now,peers_[self_].seen,get16(f.payload+14));
}

bool BusManager::take(Frame& f, Millis now) {
  if (!available_) return false;
  available_ = false;
  if (!online(inbound_.source,now) || !matchesChallenge(inbound_,now)) return false;
  f = inbound_;
  if (f.type == Message::SIGNAL_COMMAND)
    put16(f.payload+14,get16(f.payload+14) - (now-peers_[self_].seen));
  return true;
}

void BusManager::accept(const Frame& f, Millis now) {
  int i = index(f.source);
  if (i < 0 || i == self_ || f.next != ring_[successor(i)] ||
      (f.destination != broadcast && index(f.destination) < 0) || !validMessage(f)) {
    ++stats_.malformed;
    invalidate();
    return;
  }
  Peer& p = peers_[i];
  bool reboot = p.boot && f.boot != p.boot;
  bool recovery = f.type == Message::TOKEN;
  if ((reboot && !newer(f.boot,p.boot)) ||
      (p.boot == f.boot && !newer(f.sequence,p.sequence)) ||
      (synchronized_ && !newer(f.turn,turn_) && !(recovery && reboot))) {
    ++stats_.stale;
    if (f.turn == turn_ || recovery) ++stats_.duplicateTokens;
    return;
  }
  if (synchronized_ && ((recovery && !elapsed(now,lastTurn_,slot_)) ||
      (!recovery && f.turn == turn_+1 && i != expected_))) {
    ++stats_.duplicateTokens;
    invalidate();
    return;
  }
  bool continuous = synchronized_ && !lost_ && !recovery && !reboot && p.online &&
                    f.sequence == p.sequence+1 && f.turn == turn_+1 && i == expected_;
  if (!continuous) {
    if (reboot) ++stats_.restarts;
    if (synchronized_ && !recovery && (f.turn != turn_+1 || i != expected_ ||
        (p.online && !reboot && f.sequence != p.sequence+1))) ++stats_.gaps;
    invalidate();
  }
  p.boot = f.boot;
  p.sequence = f.sequence;
  p.seen = now;
  p.online = true;
  lastTurn_ = now;
  lost_ = false;
  turn_ = f.turn;
  expected_ = successor(i);
  synchronized_ = true;
  ++stats_.received;

  if (f.type <= Message::TOKEN || (f.destination != broadcast && f.destination != ring_[self_])) return;
  if (!continuous || !matchesChallenge(f,now) ||
      (f.type == Message::SIGNAL_COMMAND &&
       (role_ != ModuleType::ENTRY_SIGNAL || f.source != signalPeer_))) {
    ++stats_.rejected;
    invalidate();
    return;
  }
  if (available_) {
    ++stats_.rejected;
    invalidate();
    return;
  }
  inbound_ = f;
  available_ = true;
}

void BusManager::send(BusPort& port, Millis now, bool recover, BusPublisher* publisher) {
  Frame f;
  if (recover) {
    invalidate();
    ++stats_.recovered;
    f.type = Message::TOKEN;
  } else if (hello_) {
    f.type = Message::HELLO;
    f.length = 1;
    f.payload[0] = uint8_t(role_);
  } else if (pending_) {
    f = outbound_;
    if (f.type == Message::SIGNAL_COMMAND)
      put16(f.payload+14,get16(f.payload+14) - (now-queuedAt_));
    pending_ = false;
  } else if (publisher) {
    Frame report;
    if (publisher->prepare(report,now,generation_) && report.boot == boot_ &&
        report.source == ring_[self_] && validMessage(report) &&
        (report.type == Message::AXLE_COUNTER_STATUS || report.type == Message::SECTION_STATUS ||
         report.type == Message::DIRECTION_STATUS ||
         (role_ == ModuleType::CONTROL_PANEL && report.length == panelCommandSize &&
          report.destination != ring_[self_] && online(report.destination,now)) ||
         (report.type == Message::STATE_SNAPSHOT && role_ == ModuleType::STATION) ||
         (report.type >= Message::DIRECTION_PREPARE && report.type <= Message::DIRECTION_COMMIT &&
          report.destination != ring_[self_] && online(report.destination,now))))
      f = report;
  }
  f.source = ring_[self_];
  f.next = ring_[successor(self_)];
  f.sequence = sequence_+1;
  f.boot = boot_;
  f.turn = turn_+1;
  if (directed(f.type)) {
    const Peer& target = peers_[index(f.destination)];
    put32(f.payload,target.boot);
    put32(f.payload+4,target.sequence);
  }
  Packet packet;
  if (!encode(f,packet) || !port.transmit(packet)) {
    ++stats_.ioErrors;
    invalidate();
    synchronized_ = false;
    activity_ = now;
    return;
  }
  if (f.type == Message::HELLO) hello_ = false;
  ++stats_.sent;
  ++sequence_;
  ++turn_;
  Peer& me = peers_[self_];
  me.online = true;
  me.boot = boot_;
  me.sequence = sequence_;
  me.seen = now;
  expected_ = successor(self_);
  activity_ = now;
  lastTurn_ = now;
  lost_ = false;
  transmitting_ = synchronized_ = true;
  challenge_ = !recover;
}

void BusManager::poll(BusPort& port, Millis now, BusPublisher* publisher) {
  if (!running_) return;
  for (int i = 0; i < size_; ++i) {
    Peer& p = peers_[i];
    if (p.online && elapsed(now,p.seen,freshness_)) {
      p.online = false;
      ++stats_.timeouts;
      invalidate();
    }
  }
  if (pending_ && (elapsed(now,queuedAt_,freshness_) ||
      (outbound_.type == Message::SIGNAL_COMMAND &&
       elapsed(now,queuedAt_,get16(outbound_.payload+14))))) {
    ++stats_.expired;
    pending_ = false;
  }
  if (transmitting_) {
    if (port.busy()) {
      if (elapsed(now,activity_,slot_)) {
        ++stats_.ioErrors;
        invalidate();
        running_ = false;
      }
      return;
    }
    transmitting_ = false;
    lastTurn_ = activity_ = now;
  }
  if (synchronized_ && !lost_ && elapsed(now,lastTurn_,slot_)) {
    lost_ = true;
    invalidate();
  }
  uint8_t b;
  Frame frame;
  for (unsigned n = 0; n < maxWire*2u && port.receive(b); ++n) {
    activity_ = now;
    Decode status = decoder_.feed(b,frame);
    if (status == Decode::READY) accept(frame,now);
    else if (status != Decode::WAIT) {
      if (status == Decode::CRC) ++stats_.crc;
      else ++stats_.malformed;
      invalidate();
    }
  }
  if (port.busy()) return;
  if (synchronized_ && !lost_ && expected_ == self_ && elapsed(now,activity_,guard_) &&
      !elapsed(now,activity_,slot_)) {
    send(port,now,false,publisher);
    return;
  }
  // Following a missed turn, the successor of the absent participant tries first.
  int first = synchronized_ ? successor(expected_) : 0;
  unsigned rank = (self_ + size_ - first) % size_;
  if (elapsed(now,activity_,slot_*(rank+1))) send(port,now,true,publisher);
}
}
