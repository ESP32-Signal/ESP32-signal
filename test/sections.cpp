#include "sections.h"
#include "axle.h"
#include "simulation.h"
#include "wire.h"
#include <cstdio>

using namespace rail;
using S = SectionState;
using D = Inbound;
using T = SectionType;

namespace {
struct Audit final : ResetLog {
  bool enabled = true;
  std::vector<ResetRecord> entries;
  bool append(const ResetRecord& r) override {
    if (!enabled) return false;
    entries.push_back(r);
    return true;
  }
};

// Addresses 1–5 run left to right. The two rightmost counters face the
// opposite way. Each station end has contact B toward the line.
Config fixture(int index) {
  Config c;
  c.line = 9;
  c.address = index+1;
  c.counter = 101+index;
  c.role = index == 2 ? ModuleType::BLOCK_POST :
           index == 0 || index == 4 ? ModuleType::STATION : ModuleType::ENTRY_SIGNAL;
  c.station = index < 2 ? 10 : 20;
  c.stationEnd = 1;
  c.hardware.mode = Mode::SIMULATION;
  c.hardware.id = 1;
  c.freshness = 1200;
  c.debounce = 2;
  c.passage = 500;
  c.relayRelease = 15;
  c.peerCount = 5;
  c.ends[0] = 1;
  c.ends[1] = 5;
  for (int i = 0; i < 5; ++i) c.peers[i] = i+1;
  const Address owners[] = {1,3,3,5};
  auto direction = [](int from, int to) {
    return (from < 3) == (to > from) ? D::TOWARD_B : D::TOWARD_A;
  };
  for (int j : {index-1,index+1}) {
    if (j < 0 || j >= 5) continue;
    int n = (j < index ? j : index);
    int slot = index == 3 ? (j < index) : (index && j > index);
    auto& s = c.adjacent[slot];
    s.id = n+1;
    s.neighbor = j+1;
    s.type = n == 0 || n == 3 ? T::SHUNTING_SECTION : T::LINE_BLOCK;
    s.owner = owners[n];
    s.neighborCounter = 101+j;
    s.localIn = direction(index,j);
    s.remoteIn = direction(j,index);
  }
  return c;
}

struct Line {
  TestWire<5> wire;
  Audit audit;
  BusManager bus[5];
  SectionManager sections[5];
  AxleSnapshot axle[5];
  Millis now = UINT32_MAX-400;
  Line() {
    for (int i = 0; i < 5; ++i) start(i,1);
    run(1800);
  }
  void start(int i, uint32_t boot) {
    Config c = fixture(i);
    axle[i] = AxleSnapshot{};
    axle[i].boot = boot;
    axle[i].valid = true;
    assert(bus[i].begin(c,boot,now));
    assert(sections[i].begin(c,Mode::SIMULATION,bus[i].generation()));
  }
  void run(unsigned duration) {
    while (duration--) {
      ++now;
      wire.tick();
      for (int i = 0; i < 5; ++i) {
        Frame other;
        assert(!sections[i].poll(bus[i],wire.ports[i],axle[i],now,other));
      }
    }
    assert(!wire.collisions);
  }
  void expect(int id, S state, int balance) {
    for (int i : {id-1,id}) {
      auto v = sections[i].view(id,now);
      if (v.state != state || v.balance != balance)
        std::fprintf(stderr,"section=%d node=%d state=%d count=%d fault=%d\n",
                     id,i+1,int(v.state),v.balance,int(v.fault));
      assert(v.state == state && v.balance == balance);
    }
  }
  void initialize() {
    for (int i = 0; i < 5; ++i) {
      auto c = fixture(i);
      for (const auto& s : c.adjacent) if (s.owner == c.address)
        assert(sections[i].resetAfterInspection(s.id,7,true,now,audit));
    }
    run(1000);
    for (int id = 1; id <= 4; ++id) expect(id,S::FREE,0);
  }
  void move(int i, int signedCount) {
    auto& a = axle[i];
    unsigned n = unsigned(signedCount < 0 ? -signedCount : signedCount);
    a.event += n;
    ((signedCount > 0) == (i < 3) ? a.towardB : a.towardA) += n;
    run(1000);
  }
};

void singleBoundary() {
  Config c = fixture(0);
  c.pointCount = 1;
  c.travel = 100;
  c.pointSections[0] = 8;
  SectionManager m;
  Audit audit;
  assert(m.begin(c,Mode::SIMULATION,0));
  Detector point;
  point.value = S::FREE;
  assert(!m.samplePoint(1,point,0));
  assert(m.samplePoint(8,point,0) && m.view(8,0).state == S::FREE);
  assert(m.view(8,c.freshness).state == S::UNKNOWN);
  point.value = S::FAULT;
  assert(m.samplePoint(8,point,5) && m.view(8,5).state == S::FAULT);

  AxleSnapshot local;
  local.boot = 1;
  local.valid = true;
  m.update(local,0,1);
  BoundaryReport r;
  r.line = c.line;
  r.section = fixture(1).adjacent[0];
  r.counter = 102;
  r.history = 1;
  r.axle = local;
  r.axle.towardA = UINT32_MAX;
  r.axle.event = UINT32_MAX;
  Frame frame;
  auto send = [&](uint32_t seq, Millis time) {
    assert(encodeBoundary(r,2,frame));
    frame.sequence = seq;
    m.receive(frame,time);
  };
  send(UINT32_MAX-1,2);
  assert(m.resetAfterInspection(1,7,true,2,audit));
  assert(m.view(1,2).state == S::UNKNOWN);
  send(UINT32_MAX,3);
  assert(m.view(1,3).state == S::FREE);
  ++r.axle.event;
  ++r.axle.towardA;
  send(0,4);
  assert(m.view(1,4).state == S::OCCUPIED && m.view(1,4).balance == 1);
  assert(!m.resetAfterInspection(1,7,true,4,audit));
  BoundaryReport decoded;
  assert(decodeBoundary(frame,decoded) && decoded.axle.towardA == (uint64_t(1)<<32));
  r.axle.towardB++;
  ++r.axle.event;
  send(0,5);
  send(UINT32_MAX,6);
  assert(m.view(1,6).balance == 1);
  send(1,7);
  assert(m.view(1,7).state == S::FREE);
  m.update(local,0,1000);
  send(1,1000);
  assert(m.view(1,1207).state == S::UNKNOWN);
  send(2,1208);
  assert(m.view(1,1208).state == S::UNKNOWN);
  assert(m.resetAfterInspection(1,7,true,1208,audit));
  send(3,1209);
  ++r.axle.event;
  send(4,1210);
  assert(m.view(1,1210).fault == SectionFault::INCONSISTENT);
  r.axle.towardB++;
  send(5,1211);
  assert(m.view(1,1211).state == S::FAULT);
  r.section.owner = 2;
  send(6,1212);
  assert(m.view(1,1212).fault == SectionFault::TOPOLOGY);
  assert(!m.resetAfterInspection(1,7,true,1212,audit));

  Config invalid = fixture(2);
  invalid.adjacent[1].localIn = invalid.adjacent[0].localIn;
  assert(!m.begin(invalid,Mode::SIMULATION,0));
  assert(m.view(1,1212).state == S::UNKNOWN);
}

void realCounter() {
  Line l;
  l.initialize();
  AxleCounter counter(1,2,500);
  for (int mask : {0,1,3,2,0}) {
    for (int i = 0; i < 4; ++i) {
      counter.poll(mask&1 ? Sample::ACTIVE : Sample::INACTIVE,
                   mask&2 ? Sample::ACTIVE : Sample::INACTIVE,l.now);
      if (counter.snapshot().valid) l.axle[0] = counter.snapshot();
      l.run(1);
    }
    if (mask) assert(l.sections[0].view(1,l.now).state != S::FREE);
  }
  l.run(1000);
  l.expect(1,S::OCCUPIED,1);
  l.axle[0].towardA++;
  l.axle[0].towardB++;
  l.axle[0].event += 2;
  l.run(10);
  assert(l.sections[0].view(1,l.now).fault == SectionFault::INCONSISTENT);
}

void shunting() {
  Line l;
  for (int id = 1; id <= 4; ++id) l.expect(id,S::UNKNOWN,0);
  assert(!l.sections[1].resetAfterInspection(1,7,true,l.now,l.audit));
  assert(!l.sections[0].resetAfterInspection(1,7,false,l.now,l.audit));
  assert(!l.sections[0].resetAfterInspection(1,0,true,l.now,l.audit));
  l.audit.enabled = false;
  assert(!l.sections[0].resetAfterInspection(1,7,true,l.now,l.audit));
  l.audit.enabled = true;
  l.initialize();
  assert(l.audit.entries.size() == 4);
  l.move(0,4);
  l.expect(1,S::OCCUPIED,4);
  l.move(0,-2);
  l.expect(1,S::OCCUPIED,2);
  l.move(0,1);
  l.move(0,-3);
  l.expect(1,S::FREE,0);
  l.expect(2,S::FREE,0);
  l.move(0,3);
  l.move(1,1);
  l.expect(1,S::OCCUPIED,2);
  l.expect(2,S::OCCUPIED,1);
  l.move(1,-1);
  l.expect(1,S::OCCUPIED,3);
  l.expect(2,S::FREE,0);
  l.move(1,3);
  l.expect(1,S::FREE,0);
  l.move(2,3);
  l.expect(2,S::FREE,0);
  l.expect(3,S::OCCUPIED,3);
  l.move(3,3);
  l.expect(3,S::FREE,0);
  l.expect(4,S::OCCUPIED,3);
  l.move(4,3);
  l.expect(4,S::FREE,0);
  for (int i = 4; i >= 0; --i) l.move(i,-2);
  for (int id = 1; id <= 4; ++id) l.expect(id,S::FREE,0);
}

void faults() {
  Line l;
  l.initialize();
  l.axle[1].partial = true;
  l.run(800);
  l.expect(1,S::UNKNOWN,0);
  l.expect(2,S::UNKNOWN,0);
  assert(!l.sections[0].resetAfterInspection(1,1,true,l.now,l.audit));
  l.axle[1].partial = false;
  l.run(1000);
  l.expect(1,S::FREE,0);
  l.move(0,-1);
  l.expect(1,S::FAULT,-1);
  l.move(0,1);
  l.expect(1,S::FAULT,-1);
  assert(l.sections[0].resetAfterInspection(1,7,true,l.now,l.audit));
  assert(l.audit.entries.back().before.balance == -1);
  l.run(1000);
  l.expect(1,S::FREE,0);
  l.move(0,2);
  while (l.wire.sender) l.run(1);
  l.start(1,2);
  l.run(1800);
  assert(l.sections[0].view(1,l.now).state == S::UNKNOWN);
  assert(l.sections[1].view(1,l.now).state != S::FREE);
  l.run(1500);
  assert(l.sections[0].view(1,l.now).state != S::FREE);

  // Only the non-owner loses a frame. Its new history number must also
  // invalidate the owner's previous baseline even if the ring kept running.
  Line asymmetric;
  asymmetric.initialize();
  for (int n = 0; n < 800 && (!asymmetric.wire.sender ||
      asymmetric.wire.history.back().source != 4); ++n) asymmetric.run(1);
  assert(asymmetric.wire.sender && asymmetric.wire.history.back().source == 4);
  asymmetric.wire.omit = 1;
  asymmetric.run(1800);
  asymmetric.expect(1,S::UNKNOWN,0);
  asymmetric.expect(2,S::UNKNOWN,0);
  asymmetric.expect(3,S::FREE,0);
  asymmetric.expect(4,S::FREE,0);

  Line broken;
  broken.initialize();
  broken.wire.drop = true;
  broken.run(2000);
  for (int id = 1; id <= 4; ++id)
    assert(broken.sections[id-1].view(id,broken.now).state != S::FREE);
  broken.initialize();
  broken.axle[1].valid = false;
  broken.axle[1].partial = true;
  broken.run(1100);
  assert(broken.sections[0].view(1,broken.now).state == S::FAULT);
  assert(broken.sections[2].view(2,broken.now).state == S::FAULT);
}
}

int main() {
  singleBoundary();
  realCounter();
  shunting();
  faults();
  puts("sections ok");
}
