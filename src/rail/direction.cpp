#include "direction.h"

namespace rail {
namespace {
using D = DirectionState;
using M = Message;
bool travel(D d) { return d == D::A_TO_B || d == D::B_TO_A; }
D outbound(Address a, const Config& c) {
  return a == c.ends[0] ? D::A_TO_B : a == c.ends[1] ? D::B_TO_A : D::UNKNOWN;
}
uint8_t code(D d) { return d == D::A_TO_B ? 1 : d == D::B_TO_A ? 2 : 0; }
D decode(unsigned n) { return n == 1 ? D::A_TO_B : n == 2 ? D::B_TO_A : D::UNKNOWN; }
D draining(D d) {
  return d == D::A_TO_B ? D::DRAIN_A_TO_B :
         d == D::B_TO_A ? D::DRAIN_B_TO_A : D::CHANGE_PENDING;
}
}

DirectionManager::Peer* DirectionManager::find(Address address) {
  for (auto& p : peers_) if (address && p.address == address) return &p;
  return nullptr;
}

bool DirectionManager::begin(const Config& c, Mode mode, uint32_t generation, Address desk) {
  *this = DirectionManager{};
  if (validate(c,mode) != Error::OK || c.freshness <= 4*c.peerCount*tokenSlot(c) ||
      c.freshness > 0x7fffffffu/(2*c.peerCount)) return false;
  config_ = c;
  for (unsigned i = 0; i < c.peerCount; ++i) peers_[i].address = c.peers[i];
  if (desk && (!find(desk) || travel(outbound(desk,c)) || c.role != ModuleType::STATION))
    return false;
  if (!operatorRole(c.role) && !sections_.begin(c,mode,generation)) return false;
  dispatcher_ = desk;
  generation_ = generation;
  running_ = true;
  return true;
}

void DirectionManager::fail() {
  local_.state = D::FAULT;
  local_.request = target_ = D::UNKNOWN;
  negotiating_ = committing_ = ackPending_ = settled_ = false;
}

bool DirectionManager::request(D d) {
  if (!running_ || !travel(d) || d != outbound(config_.address,config_) ||
      local_.state == D::FAULT || (travel(target_) && target_ != d)) return false;
  if (local_.state != d && local_.request != d) {
    local_.request = d;
    // Observe B's next vote before acting on A's local intent.
    awaitRemote_ = coordinator();
  }
  return true;
}

void DirectionManager::cancel() {
  if (travel(local_.request) && travel(target_)) fail();
  local_.request = D::UNKNOWN;
  awaitRemote_ = false;
}

bool DirectionManager::unanimous(Millis now, bool clear) const {
  if (!running_ || local_.state == D::FAULT || !local_.healthy ||
      elapsed(now,sampled_,config_.freshness) || (clear && !local_.clear)) return false;
  for (const auto& p : peers_) {
    if (!p.address || p.address == config_.address) continue;
    const auto& r = p.report;
    if (!p.known || elapsed(now,p.seen,config_.freshness) || !r.healthy ||
        r.state != local_.state || r.version != local_.version ||
        r.transaction != local_.transaction || (clear && !r.clear)) return false;
  }
  return true;
}

bool DirectionManager::allowsDeparture(D d, Millis now) const {
  if (!travel(d) || d != local_.state || !settled_ || !unanimous(now,false)) return false;
  for (const auto& p : peers_)
    if (p.address && p.address != config_.address && travel(p.report.request) &&
        p.report.request != d) return false;
  return !travel(local_.request) || local_.request == d;
}

bool DirectionManager::holdsClaim(D d, uint32_t version, Millis now) const {
  if (!running_ || !travel(d) || !version || local_.version != version ||
      (local_.state != d && local_.state != draining(d)) || negotiating_ || committing_ ||
      elapsed(now,sampled_,config_.freshness)) return false;
  // A passage can temporarily suppress FREE and the healthy bit until both
  // boundaries confirm the event. A fault invalidates the direction itself.
  for (const auto& peer : peers_) {
    if (!peer.address || peer.address == config_.address) continue;
    if (!peer.known || elapsed(now,peer.seen,config_.freshness) ||
        elapsed(now,peer.healthyAt,config_.freshness) || peer.report.version != version ||
        (peer.report.state != d && peer.report.state != draining(d))) return false;
  }
  return true;
}

bool DirectionManager::allowsContinuation(D d, Millis now) const {
  return travel(d) && local_.version && (local_.state == d || local_.state == draining(d)) &&
         !negotiating_ && unanimous(now,false);
}

void DirectionManager::receive(const Frame& f, Millis now) {
  Peer* peer = find(f.source);
  if (!peer || f.source == config_.address || local_.state == D::FAULT) return;
  const auto* p = f.payload;
  if (f.type == M::DIRECTION_STATUS) {
    if (get16(p) != config_.line || p[12] != config_.ends[0] || p[13] != config_.ends[1])
      return fail();
    auto& r = peer->report;
    r.transaction = get32(p+2);
    r.version = get32(p+6);
    r.state = D(p[10]);
    r.healthy = p[11] & 1;
    r.clear = p[11] & 2;
    r.request = decode((p[11] >> 2) & 3);
    D target = decode(p[11] >> 4);
    if (f.source == config_.ends[1]) awaitRemote_ = false;
    peer->known = true;
    peer->seen = now;
    if (r.healthy) peer->healthyAt = now;
    if (r.state == D::FAULT || r.state == D::UNKNOWN ||
        (travel(r.request) && r.request != outbound(f.source,config_))) return fail();
    if (travel(target)) {
      D expected = !r.version ? D::CHANGE_PENDING :
                   target == D::A_TO_B ? D::DRAIN_B_TO_A : D::DRAIN_A_TO_B;
      if (r.state != expected) return fail();
      // During sequential COMMIT, other participants still report the old version.
      if (committing_ && !coordinator() && target == local_.state &&
          r.transaction == local_.version && r.version+1 == local_.version) return;
      if (r.version != local_.version || r.transaction != r.version+1 ||
          !r.transaction || target == local_.state || (travel(target_) && target != target_))
        return fail();
      if (f.source == config_.ends[0] && !travel(target_)) {
        if (r.state != draining(local_.state)) return fail();
        local_.state = r.state;
        local_.transaction = r.transaction;
        target_ = target;
        settled_ = false;
      }
    } else if (r.version != r.transaction || (r.version ? !travel(r.state) : r.state != D::NEUTRAL) ||
               (r.version == local_.version && travel(local_.state) && r.state != local_.state) ||
               (r.version != local_.version && !(r.version == local_.transaction && r.state == target_)))
      return fail();
    return;
  }
  if (get16(p+8) != config_.line || !local_.clear || get32(p+10) != local_.transaction ||
      get32(p+14) != local_.version+1 || D(p[18]) != target_) return fail();
  if (f.type == M::DIRECTION_ACK) {
    if (!coordinator() || !negotiating_ || !peer->prepared || peer->ack) return fail();
    peer->ack = true;
  } else {
    if (f.source != config_.ends[0]) return fail();
    if (f.type == M::DIRECTION_PREPARE) {
      if (negotiating_ || !unanimous(now,true)) return fail();
      negotiating_ = ackPending_ = true;
    } else {
      if (!negotiating_ || ackPending_) return fail();
      local_.state = target_;
      local_.version = local_.transaction;
      target_ = local_.request = D::UNKNOWN;
      negotiating_ = false;
      committing_ = true;
    }
  }
  progress_ = now;
}

void DirectionManager::advance(Millis now) {
  if (local_.state == D::FAULT) return;
  for (const auto& p : peers_) {
    if (!p.address || p.address == config_.address) continue;
    if (!p.known || elapsed(now,p.seen,config_.freshness)) {
      if (local_.transaction) fail();
      return;
    }
    if (negotiating_ && !p.report.clear) return fail();
  }
  Millis timeout = 2*config_.freshness*(coordinator() ? 1 : config_.peerCount);
  if ((negotiating_ || committing_) && (!local_.clear || elapsed(now,progress_,timeout)))
    return fail();
  if (committing_ && !coordinator()) {
    if (unanimous(now,true)) {
      committing_ = false;
      settled_ = true;
    }
    return;
  }
  if (!coordinator() || announce_ || awaitRemote_) return;
  if (negotiating_) {
    for (const auto& p : peers_)
      if (p.address && p.address != config_.address && !p.ack) return;
    committing_ = true;
    for (const auto& p : peers_)
      if (p.address && p.address != config_.address &&
          (!p.committed || p.report.version != local_.transaction || p.report.state != target_))
        return;
    local_.state = target_;
    local_.version = local_.transaction;
    local_.request = target_ = D::UNKNOWN;
    negotiating_ = committing_ = false;
    announce_ = true;
    return;
  }
  D remote = find(config_.ends[1])->report.request;
  if (!travel(target_)) {
    if (!unanimous(now,false) || travel(remote) == travel(local_.request)) return;
    target_ = travel(remote) ? remote : local_.request;
    if (target_ == local_.state || local_.version == UINT32_MAX) return fail();
    local_.transaction = local_.version+1;
    local_.state = draining(local_.state);
    settled_ = false;
    for (auto& p : peers_) p.prepared = p.ack = p.committed = false;
  } else if (unanimous(now,true)) {
    if ((target_ == D::A_TO_B ? local_.request : remote) != target_ ||
        (travel(remote) && travel(local_.request))) return fail();
    negotiating_ = true;
    statusDue_ = true;
    progress_ = now;
  }
}

bool DirectionManager::command(Frame& f) {
  if (!negotiating_) return false;
  if (ackPending_) {
    f.type = M::DIRECTION_ACK;
    f.destination = config_.ends[0];
    ackPending_ = false;
  } else if (coordinator()) {
    for (auto& p : peers_) {
      if (!p.address || p.address == config_.address) continue;
      bool& sent = committing_ ? p.committed : p.prepared;
      if (sent) continue;
      sent = true;
      f.destination = p.address;
      f.type = committing_ ? M::DIRECTION_COMMIT : M::DIRECTION_PREPARE;
      break;
    }
  }
  if (f.destination == broadcast) return false;
  f.length = 19;
  put16(f.payload+8,config_.line);
  put32(f.payload+10,local_.transaction);
  put32(f.payload+14,local_.version+1);
  f.payload[18] = uint8_t(target_);
  return true;
}

bool DirectionManager::prepare(Frame& f, Millis now, uint32_t generation) {
  if (generation != generation_ || !boot_) return false;
  sectionTurn_ = !sectionTurn_;
  if (sectionTurn_ && config_.role == ModuleType::CONTROL_PANEL && stationReports_ &&
      stationReports_->prepare(f,now,generation)) {
    f.source = config_.address;
    f.boot = boot_;
    return true;
  }
  if (sectionTurn_ && !operatorRole(config_.role)) {
    if (stationReports_ && config_.role == ModuleType::STATION) {
      panelTurn_ = !panelTurn_;
      if (panelTurn_ && stationReports_->prepare(f,now,generation)) {
        f.source = config_.address;
        f.boot = boot_;
        return true;
      }
    }
    return sections_.prepare(f,now,generation);
  }
  f = Frame{};
  f.source = config_.address;
  f.boot = boot_;
  if (!statusDue_ && command(f)) {
    statusDue_ = true;
    progress_ = now;
    return true;
  }
  statusDue_ = false;
  if (announce_) {
    announce_ = false;
    settled_ = true;
  }
  f.type = M::DIRECTION_STATUS;
  f.length = 14;
  put16(f.payload,config_.line);
  put32(f.payload+2,local_.transaction);
  put32(f.payload+6,local_.version);
  f.payload[10] = uint8_t(local_.state);
  f.payload[11] = local_.healthy | (local_.clear << 1) | (code(local_.request) << 2) |
                  (code(target_) << 4);
  f.payload[12] = config_.ends[0];
  f.payload[13] = config_.ends[1];
  return true;
}

bool DirectionManager::poll(BusManager& bus, BusPort& port, const AxleSnapshot& axle,
                            bool claim, Millis now, Frame& other) {
  if (!running_) return false;
  if (boot_ && (boot_ != axle.boot || elapsed(now,sampled_,config_.freshness))) fail();
  sampled_ = now;
  boot_ = axle.boot;
  bool desk = operatorRole(config_.role);
  if (!desk) sections_.update(axle,bus.generation(),now);
  auto sample = [&]() {
    bool fault = !boot_ || (!desk && !axle.valid);
    local_.healthy = !fault;
    local_.clear = local_.healthy && !claim && (desk || !axle.partial);
    for (const auto& s : config_.adjacent) {
      if (!s.id || s.type != SectionType::LINE_BLOCK) continue;
      auto v = sections_.view(s.id,now);
      if (v.fault != SectionFault::NONE) fault = true;
      if (v.state == SectionState::UNKNOWN || v.state == SectionState::FAULT) local_.healthy = false;
      if (v.state != SectionState::FREE) local_.clear = false;
    }
    local_.healthy &= !fault;
    local_.clear &= local_.healthy;
    if (local_.transaction && fault) fail();
  };
  sample();
  advance(now);
  bus.poll(port,now,this);
  if (generation_ != bus.generation()) {
    generation_ = bus.generation();
    if (local_.transaction) fail();
    for (auto& p : peers_) p.known = false;
    if (!desk) sections_.update(axle,generation_,now);
  }
  bool pass = false;
  if (bus.take(other,now)) {
    if (other.type == M::SECTION_STATUS || other.type == M::AXLE_COUNTER_STATUS)
      sections_.receive(other,now);
    else if (other.type >= M::DIRECTION_PREPARE && other.type <= M::DIRECTION_STATUS)
      receive(other,now);
    else if ((other.type == M::DIRECTION_REQUEST && other.length == 17) || other.type == M::DIRECTION_CANCEL) {
      OperatorRequest r;
      if (unpackRequest(other,config_,dispatcher_,r)) {
        if (r.action == OperatorAction::CANCEL_DIRECTION) cancel();
        else request(r.action == OperatorAction::REQUEST_A_TO_B ? D::A_TO_B : D::B_TO_A);
      }
    } else pass = true;
  }
  sample();
  advance(now);
  return pass;
}
}
