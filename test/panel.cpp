#include "panel_example.h"
#include "station_fixture.h"

namespace {
using K = Key;
using F = Field;
using C = Color;
using E = PanelError;
using R = RouteState;
using Result = CommandResult;
void configureStation(Config& c) {
  setupStation(c);
  c.panelCount = 2;
  c.panels[0] = 6;
  c.panels[1] = 7;
  c.panelRevision = 1;
}
PanelPlan example() {
  PanelPlan p;
  examplePanel(p);
  return p;
}
uint32_t key(unsigned i) { return 1u << (i-1); }
struct LockMemory : Memory {
  uint8_t locks = 0;
  bool loadLocks(uint8_t& out) override { out = locks; return true; }
  bool saveLocks(uint8_t value) override { locks = value; return true; }
};
struct Rig : Network<7> {
  Simulation hardware, entryHardware, exitDisplay, entryDisplay;
  Input straight, diverging;
  Detector free;
  PointController point{1,hardware,straight,diverging,free,1800};
  PointController* points[1] = {&point};
  LockMemory memory;
  MainSignal exit{hardware,exitDisplay,nodes[0].config().hardware};
  MainSignal entry{entryHardware,entryDisplay,nodes[0].config().hardware,SignalSide::ENTRY};
  RouteManager manager{nodes[0],exit,entry,memory};
  PanelPlan plan = example();
  SimulatedPanelIO one,two;
  ControlPanel a{nodes[5],one,plan,nodes[0].config()}, b{nodes[6],two,plan,nodes[0].config()};
  Rig() : Network(configureStation) {
    straight.value = Sample::ACTIVE;
    diverging.value = Sample::INACTIVE;
    free.value = S::FREE;
    assert(manager.begin(points,1,now));
    station = &manager;
    assert(a.begin(1) == E::OK && b.begin(1) == E::OK);
    panels[0] = &a;
    panels[1] = &b;
    run(2500);
    assert(a.diagnostics().synced && b.diagnostics().synced);
  }
  void press(unsigned i, unsigned j, unsigned wait = 2300) {
    one.pressed[0] = key(i) | key(j);
    run(100);
    one.pressed[0] = 0;
    run(wait);
  }
  void expectResult(Result r) {
    if (!(a.results() & resultBit(r))) fprintf(stderr,"wanted %d result %d number %u state %d synced %d\n",
         int(r),a.results(),a.requestNumber(),int(manager.state()),a.diagnostics().synced);
    assert(a.results() & resultBit(r));
  }
};

void configuration() {
  Rig rig;
  auto check = [&](const PanelPlan& p) { return validatePanel(rig.nodes[5].config(),rig.nodes[0].config(),p); };
  auto p = example();
  assert(check(p) == E::OK);
  p.button[1].input = 1; assert(check(p) == E::INPUT);
  p = example(); p.lamp[1].output = 1; assert(check(p) == E::OUTPUT);
  p = example(); p.button[3].object = 2; assert(check(p) == E::OBJECT);
  p = example(); p.button[4].key = K(99); assert(check(p) == E::FUNCTION);
  p = example(); p.outputs = 1; assert(check(p) == E::BANK);
  p = example(); p.path[1] = p.path[0]; assert(check(p) == E::PATH);
  p = example(); p.lamp[3].color = C::GREEN; assert(check(p) == E::FUNCTION);
}

void keyboard() {
  PanelPlan plan = example();
  PanelKeys keys;
  unsigned actions = 0;
  Millis now = UINT32_MAX-15;
  auto sample = [&](uint32_t raw, unsigned time) {
    uint32_t words[2] = {raw,0};
    while (time--) if (keys.scan(plan,words,++now,true).first) ++actions;
  };
  sample(3,100); assert(!actions);
  sample(0,30); sample(1,90); sample(0,30); assert(!actions);
  sample(7,90); sample(3,90); sample(0,30); assert(!actions);
  sample(3,4); sample(0,3); sample(3,4); sample(0,25); assert(!actions);
  sample(1,50); sample(3,60); assert(actions == 1);
  sample(1,70); sample(3,2100); assert(actions == 1 && keys.stuck());
  sample(0,30); sample(3,70); assert(actions == 2 && !keys.stuck());
  Rig s;
  s.press(1,4);
  assert(!s.a.requestNumber());
  s.one.pressed[0] = key(12);
  s.run(150);
  assert(s.a.diagnostics().testing && (s.one.lit[0]&0x5f) == 0x5f && s.one.lit[1]);
  s.one.pressed[0] = 3;
  s.run(150);
  assert(!s.a.requestNumber());
}

void points() {
  Rig s;
  s.press(6,4); s.expectResult(Result::DONE);
  assert(s.memory.locks && (s.one.lit[0]&8));
  s.press(5,4); s.expectResult(Result::REJECTED);
  s.press(7,4); s.expectResult(Result::DONE);
  s.free.value = S::OCCUPIED;
  s.press(5,4); s.expectResult(Result::REJECTED);
  s.free.value = S::FREE;
  s.one.pressed[1] = 1;
  s.one.pressed[0] = key(4);
  s.run(100);
  s.one.pressed[0] = s.one.pressed[1] = 0;
  s.run(600);
  assert(s.point.position() == P::MOVING && s.hardware.requested[0] == P::DIVERGING);
  Frame duplicate;
  for (auto& f : s.wire.history) if (f.type == Message::POINT_TOGGLE_REQUEST) duplicate = f;
  s.straight.value = Sample::INACTIVE;
  s.diverging.value = Sample::ACTIVE;
  s.run(2200);
  s.expectResult(Result::DONE);
  assert(s.bus[5].queue(duplicate,s.now));
  s.run(900);
  assert(s.point.position() == P::DIVERGING);
  s.straight.value = Sample::ACTIVE;
  s.run(1600);
  assert(s.a.state().points[0].position == P::FAULT && (s.one.lit[0]&32));
  s.press(13,13);
  assert(!(s.one.lit[0]&32) && s.point.fault() == PointFault::CONTACTS);
}

void routes() {
  Rig s;
  s.press(1,2); s.expectResult(Result::REJECTED);
  s.press(11,2,18000); s.expectResult(Result::DONE);
  s.expect(ab,1);
  s.press(11,2); s.expectResult(Result::REJECTED);
  s.free.value = S::OCCUPIED;
  s.press(1,2); s.expectResult(Result::REJECTED);
  s.free.value = S::FREE;
  s.press(1,2,700);
  assert(s.point.position() == P::MOVING);
  s.straight.value = Sample::INACTIVE;
  s.diverging.value = Sample::ACTIVE;
  s.run(2200);
  s.expectResult(Result::DONE);
  assert(s.one.lit[0]&1);
  s.press(5,4); s.expectResult(Result::REJECTED);
  s.move(0);
  s.press(10,1);
  assert(s.manager.state() == R::FAULT && s.memory.id == 2 && !s.hardware.relay[0]);
}

void arrival() {
  Rig s;
  assert(s.nodes[4].request(ba));
  s.run(18000);
  s.expect(ba,1);
  for (int i : {4,3,2}) {
    ++s.axle[i].event;
    ++(i < 3 ? s.axle[i].towardA : s.axle[i].towardB);
    s.run(2000);
  }
  s.press(3,1);
  s.expectResult(Result::DONE);
  assert(s.manager.route() == 1 && s.one.lit[0]&4);
}

void conflictingPoints() {
  Rig s;
  s.one.pressed[0] = key(6)|key(4);
  s.two.pressed[0] = key(7)|key(4);
  s.run(100);
  s.one.pressed[0] = s.two.pressed[0] = 0;
  s.run(3400);
  assert(s.memory.locks == 1 && (s.a.results() & resultBit(Result::DONE)));
  assert(s.b.results() & resultBit(Result::REJECTED));
}

void competing() {
  Rig s;
  s.one.pressed[0] = s.two.pressed[0] = key(14)|key(15);
  s.run(100);
  s.one.pressed[0] = s.two.pressed[0] = 0;
  s.run(3600);
  assert(s.manager.state() == R::CLEARED && s.one.lit[0]&2);
  assert(((s.a.results() | s.b.results()) & resultBit(Result::REJECTED)) &&
         ((s.a.results() | s.b.results()) & resultBit(Result::DONE)));
  s.press(8,16);
  assert(s.manager.state() == R::CLEARED);
  s.press(8,9);
  assert(s.manager.state() == R::FAULT && s.memory.id == 4);
}

void outage() {
  Rig s;
  s.press(14,15);
  assert(s.one.lit[0]&2);
  s.one.inputFaults = 1;
  s.run(100);
  assert(!s.a.diagnostics().synced && !(s.one.lit[0]&2));
  s.one.inputFaults = 0;
  s.one.outputFaults = 2;
  s.run(120);
  assert(s.a.diagnostics().outputs == 2 && !s.a.diagnostics().synced);
  s.one.outputFaults = 0;
  s.run(2800);
  assert(s.a.diagnostics().synced);
  s.wire.drop = true;
  for (int i = 0; i < 1800 && s.a.diagnostics().synced; ++i) s.run(1);
  assert(!s.a.diagnostics().synced && !s.memory.locks && s.memory.id == 4);
  s.run(3000);
  assert(s.a.diagnostics().synced && !(s.one.lit[0]&2));
  s.start(5,2);
  ControlPanel reboot(s.nodes[5],s.one,s.plan,s.nodes[0].config());
  assert(reboot.begin(2) == E::OK);
  s.panels[0] = &reboot;
  s.one.pressed[0] = key(4)|key(6);
  s.run(5000);
  assert(reboot.diagnostics().synced && !reboot.requestNumber());
}

void lamps() {
  Config c = fixture(0);
  configureStation(c);
  Diagnostics d;
  d.synced = true;
  PanelState s;
  s.route = 2;
  s.state = R::CLEARED;
  s.area = S::FREE;
  Lamp l{1,F::SECTION,1,C::WHITE};
  assert(illuminated(l,c,s,d,true));
  s.area = S::OCCUPIED;
  assert(!illuminated(l,c,s,d,true));
  l.color = C::RED;
  assert(illuminated(l,c,s,d,true));
  s.area = S::UNKNOWN;
  l.color = C::YELLOW;
  assert(illuminated(l,c,s,d,true) && !illuminated(l,c,s,d,false));
  s.points[0].position = P::MOVING;
  s.points[0].target = P::DIVERGING;
  s.points[0].area = S::FREE;
  l = {2,F::DIVERGING,1,C::WHITE};
  assert(illuminated(l,c,s,d,true) && !illuminated(l,c,s,d,false));
  l.field = F::STRAIGHT;
  assert(!illuminated(l,c,s,d,true));
}
}

int main() {
  configuration();
  keyboard();
  points();
  routes();
  arrival();
  conflictingPoints();
  competing();
  outage();
  lamps();
  puts("panel ok");
}
