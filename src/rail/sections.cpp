#include "sections.h"

namespace rail {
namespace {
bool plausible(const AxleSnapshot& s) {
  return s.boot && s.event == uint32_t(s.towardA + s.towardB);
}
bool clearContacts(const AxleSnapshot& s) { return s.valid && !s.partial && plausible(s); }
}

bool SectionManager::begin(const Config& c, Mode mode, uint32_t generation) {
  *this = SectionManager{};
  if (operatorRole(c.role) || validate(c,mode) != Error::OK) return false;
  address_ = c.address;
  line_ = c.line;
  counter_ = c.counter;
  freshness_ = c.freshness;
  for (unsigned i = 0; i < c.pointCount; ++i) points_[i].id = c.pointSections[i];
  count_ = c.role == ModuleType::STATION ? 1 : 2;
  generation_ = generation;
  for (unsigned i = 0; i < c.routeCount; ++i)
    if (c.routes[i].lineBlock) observed_ = c.routes[i].lineBlock;
  for (unsigned i = 0; i < count_; ++i) boundaries_[i].config = c.adjacent[i];
  return true;
}

void SectionManager::interrupt(Boundary& b, SectionFault reason) {
  if (b.config.owner != address_ && (b.current || b.initialized)) {
    if (!++b.history) ++b.history;
  }
  b.current = b.initialized = b.confirmed = false;
  if (reason == SectionFault::TOPOLOGY || b.fault == SectionFault::NONE || b.fault == SectionFault::LINK ||
      b.fault == SectionFault::RESTART) b.fault = reason;
}

void SectionManager::apply(Boundary& b, const AxleSnapshot& old,
                           const AxleSnapshot& next, Inbound in) {
  if (!next.valid && !next.partial && !old.valid && !b.initialized) return;
  if (!plausible(next) || !next.valid) {
    interrupt(b,next.valid ? SectionFault::INCONSISTENT : SectionFault::SENSOR);
    return;
  }
  if (!old.boot) return;
  if (next.boot != old.boot) {
    interrupt(b,SectionFault::RESTART);
    return;
  }
  uint64_t a = next.towardA-old.towardA, d = next.towardB-old.towardB;
  // With both directions in one interval the order, including a possible
  // negative intermediate balance, cannot be reconstructed.
  if (next.towardA < old.towardA || next.towardB < old.towardB ||
      (a && d) || a > INT32_MAX || d > INT32_MAX ||
      next.event-old.event != a+d) {
    interrupt(b,SectionFault::INCONSISTENT);
    return;
  }
  if (!b.initialized || b.config.owner != address_) return;
  int64_t delta = int64_t(a)-int64_t(d);
  int64_t result = b.balance + (in == Inbound::TOWARD_A ? delta : -delta);
  if (result > INT32_MAX || result < INT32_MIN) {
    interrupt(b,SectionFault::OVERFLOW);
    return;
  }
  b.balance = int32_t(result);
  if (result < 0) interrupt(b,SectionFault::NEGATIVE);
}

void SectionManager::update(const AxleSnapshot& local, uint32_t generation, Millis now) {
  for (unsigned i = 0; i < count_; ++i) {
    auto& b = boundaries_[i];
    if (generation != generation_ || (b.current && elapsed(now,b.seen,freshness_)) ||
        (local_.boot && elapsed(now,sampled_,freshness_))) interrupt(b,SectionFault::LINK);
    if (local.event != local_.event || local.partial || !local.valid) b.confirmed = false;
    apply(b,local_,local,b.config.localIn);
  }
  if (generation != generation_) owner_ = mirror_ = Observation{};
  generation_ = generation;
  local_ = local;
  sampled_ = now;
}

void SectionManager::receive(const Frame& f, Millis now) {
  BoundaryReport r;
  if (!decodeBoundary(f,r) || r.line != line_) return;
  if (observed_ && r.section.id == observed_) {
    const auto& entry = boundaries_[0].config;
    auto& sample = f.type == Message::SECTION_STATUS ? owner_ : mirror_;
    if (r.section.type != SectionType::LINE_BLOCK ||
        (sample.source && sample.source != f.source) ||
        (f.source != entry.neighbor && r.section.neighbor != entry.neighbor))
      topologyFault_ = true;
    sample.report = r;
    sample.source = f.source;
    sample.seen = now;
  }
  for (unsigned i = 0; i < count_; ++i) {
    auto& b = boundaries_[i];
    const auto& s = b.config;
    if (r.section.id != s.id && f.source != s.neighbor) continue;
    if (f.source != s.neighbor) {
      interrupt(b,SectionFault::TOPOLOGY);
      continue;
    }
    if (b.fault == SectionFault::TOPOLOGY) continue;
    if (b.remote.boot == f.boot && !newer(f.sequence,b.sequence)) continue;
    if (b.remote.boot && f.boot != b.remote.boot && !newer(f.boot,b.remote.boot)) continue;
    // The neighbor also publishes its other section. A changed counter there
    // must immediately inhibit FREE without refreshing this section's timer.
    if (r.section.id != s.id && r.section.neighbor != address_) {
      if (r.counter != s.neighborCounter) interrupt(b,SectionFault::TOPOLOGY);
      else if (b.remote.boot && b.remote.boot != f.boot) interrupt(b,SectionFault::RESTART);
      else if (b.current) {
        if (r.axle.partial || r.axle.event != b.remote.event) b.confirmed = false;
        apply(b,b.remote,r.axle,s.remoteIn);
        b.remote = r.axle;
        b.sequence = f.sequence;
      }
      continue;
    }
    if (s.id != r.section.id || f.source != s.neighbor || r.section.neighbor != address_ ||
        r.counter != s.neighborCounter || r.section.neighborCounter != counter_ ||
        s.owner != r.section.owner || s.type != r.section.type ||
        s.localIn != r.section.remoteIn || s.remoteIn != r.section.localIn) {
      interrupt(b,SectionFault::TOPOLOGY);
      continue;
    }
    if (b.current && elapsed(now,b.seen,freshness_)) interrupt(b,SectionFault::LINK);
    if (s.owner == address_ && b.history != r.history) {
      interrupt(b,SectionFault::LINK);
      b.history = r.history;
    }
    apply(b,b.remote,r.axle,s.remoteIn);
    b.remote = r.axle;
    b.sequence = f.sequence;
    b.seen = now;
    b.current = plausible(r.axle) && r.axle.valid;
    b.confirmed = b.current && !r.axle.partial && clearContacts(local_);
    if (s.owner == address_) continue;

    // A mirror never derives FREE from zero. The owner must have observed
    // this exact local session and event after the last interruption.
    b.reported = r.state;
    b.balance = r.balance;
    b.initialized = false;
    if (r.history != b.history || r.peerBoot != local_.boot ||
        r.peerEvent != local_.event || !b.current) continue;
    if (r.state == SectionState::FAULT) {
      b.fault = SectionFault::REMOTE;
      continue;
    }
    if ((r.state == SectionState::FREE && (r.balance || r.axle.partial)) ||
        (r.state == SectionState::OCCUPIED && r.balance <= 0) || r.balance < 0) {
      interrupt(b,SectionFault::INCONSISTENT);
      continue;
    }
    b.fault = SectionFault::NONE;
    b.initialized = r.state != SectionState::UNKNOWN;
  }
}

bool SectionManager::ready(const Boundary& b, Millis now) const {
  return b.current && !elapsed(now,b.seen,freshness_) && !elapsed(now,sampled_,freshness_) &&
         clearContacts(local_) && clearContacts(b.remote);
}

SectionView SectionManager::view(const Boundary& b, Millis now) const {
  SectionView v;
  v.balance = b.balance;
  v.fault = b.fault;
  if (b.fault != SectionFault::NONE && b.fault != SectionFault::LINK &&
      b.fault != SectionFault::RESTART) v.state = SectionState::FAULT;
  else if (b.initialized && ready(b,now) && b.confirmed) {
    v.state = b.config.owner == address_ ?
        (b.balance ? SectionState::OCCUPIED : SectionState::FREE) : b.reported;
  }
  return v;
}

bool SectionManager::samplePoint(Id section, const OccupancyDetector& detector, Millis now) {
  for (auto& point : points_) {
    if (!section || point.id != section) continue;
    point.state = detector.read();
    point.seen = now;
    return true;
  }
  return false;
}

bool SectionManager::stationCounters(AxleSnapshot& local, AxleSnapshot& remote, Millis now) const {
  const auto& b = boundaries_[0];
  local = local_;
  remote = b.remote;
  return count_ == 1 && b.current && b.fault == SectionFault::NONE &&
         !elapsed(now,b.seen,freshness_) && !elapsed(now,sampled_,freshness_) &&
         local.valid && remote.valid;
}

SectionView SectionManager::observedLine(Millis now) const {
  const auto& a = owner_.report;
  const auto& b = mirror_.report;
  const auto& entry = boundaries_[0];
  if (topologyFault_) return {SectionState::FAULT,0,SectionFault::TOPOLOGY};
  if (!owner_.source || !mirror_.source || elapsed(now,owner_.seen,freshness_) ||
      elapsed(now,mirror_.seen,freshness_)) return {};
  const auto& near = owner_.source == entry.config.neighbor ? a : b;
  if (a.section.neighbor != mirror_.source || b.section.neighbor != owner_.source ||
      a.section.neighborCounter != b.counter || b.section.neighborCounter != a.counter ||
      a.section.localIn != b.section.remoteIn || a.section.remoteIn != b.section.localIn ||
      near.counter != entry.config.neighborCounter || near.section.localIn == entry.config.remoteIn)
    return {SectionState::FAULT,0,SectionFault::TOPOLOGY};
  if (!clearContacts(a.axle) || !clearContacts(b.axle) || a.peerBoot != b.axle.boot ||
      a.peerEvent != b.axle.event || a.history != b.history ||
      near.axle.boot != entry.remote.boot || near.axle.event != entry.remote.event) return {};
  if ((a.state == SectionState::FREE && a.balance != 0) ||
      (a.state == SectionState::OCCUPIED && a.balance <= 0))
    return {SectionState::FAULT,0,SectionFault::INCONSISTENT};
  return {a.state,a.balance,a.state == SectionState::FAULT ? SectionFault::REMOTE : SectionFault::NONE};
}

SectionView SectionManager::view(Id section, Millis now) const {
  if (section && section == observed_) return observedLine(now);
  for (const auto& point : points_) {
    if (section && point.id == section && !elapsed(now,point.seen,freshness_)) {
      SectionView v;
      v.state = point.state;
      if (v.state == SectionState::FAULT) v.fault = SectionFault::SENSOR;
      return v;
    }
  }
  for (unsigned i = 0; i < count_; ++i)
    if (boundaries_[i].config.id == section) return view(boundaries_[i],now);
  return SectionView{};
}

bool SectionManager::resetAfterInspection(Id section, Id operatorId, bool inspectedEmpty,
                                           Millis now, ResetLog& log) {
  if (!operatorId || !inspectedEmpty) return false;
  for (unsigned i = 0; i < count_; ++i) {
    auto& b = boundaries_[i];
    if (b.config.id != section || b.config.owner != address_) continue;
    if (b.initialized || !ready(b,now) || !b.confirmed || b.fault == SectionFault::TOPOLOGY)
      return false;
    ResetRecord record;
    record.line = line_;
    record.section = section;
    record.operatorId = operatorId;
    record.owner = address_;
    record.time = now;
    record.local = local_;
    record.remote = b.remote;
    record.before = view(b,now);
    if (!log.append(record)) return false;
    b.balance = 0;
    b.initialized = true;
    b.confirmed = false;
    b.fault = SectionFault::NONE;
    return true;
  }
  return false;
}

bool SectionManager::poll(BusManager& bus, BusPort& port, const AxleSnapshot& local,
                          Millis now, Frame& other) {
  update(local,bus.generation(),now);
  bus.poll(port,now,this);
  if (generation_ != bus.generation()) update(local,bus.generation(),now);
  if (!bus.take(other,now)) return false;
  if (other.type != Message::SECTION_STATUS && other.type != Message::AXLE_COUNTER_STATUS)
    return true;
  receive(other,now);
  return false;
}

bool SectionManager::prepare(Frame& out, Millis now, uint32_t generation) {
  if (generation != generation_) return false;
  if (!count_ || !local_.boot || elapsed(now,sampled_,freshness_)) return false;
  const auto& b = boundaries_[cursor_];
  cursor_ = (cursor_+1)%count_;
  auto v = view(b,now);
  BoundaryReport r;
  r.line = line_;
  r.counter = counter_;
  r.axle = local_;
  r.section = b.config;
  r.history = b.history;
  r.state = v.state;
  r.balance = v.balance;
  r.peerBoot = b.remote.boot;
  r.peerEvent = b.remote.event;
  return encodeBoundary(r,address_,out);
}
}
