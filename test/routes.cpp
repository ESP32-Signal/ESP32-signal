#include "station_fixture.h"

namespace {
using R = RouteState;
using P = PointPosition;
using A = OperatorAction;

struct Station : Network<6> {
  Simulation hardware, entryHardware, exitDisplay, entryDisplay;
  Input straight, diverging;
  Detector free;
  PointController point{1,hardware,straight,diverging,free,1800};
  PointController* points[1] = {&point};
  Memory memory;
  MainSignal exit{hardware,exitDisplay,nodes[0].config().hardware};
  MainSignal entry{entryHardware,entryDisplay,nodes[0].config().hardware,SignalSide::ENTRY};
  RouteManager manager{nodes[0],exit,entry,memory};
  Station() : Network(setupStation) {
    straight.value = Sample::ACTIVE;
    diverging.value = Sample::INACTIVE;
    free.value = S::FREE;
    MainSignal shared(hardware,entryDisplay,nodes[0].config().hardware,SignalSide::ENTRY);
    RouteManager invalid(nodes[0],exit,shared,memory);
    assert(!invalid.begin(points,1,now));
    assert(manager.begin(points,1,now));
    station = &manager;
  }
  void send(Id route, A action = A::REQUEST_ROUTE) {
    OperatorRequest r;
    r.source = 6;
    r.destination = 1;
    r.line = 9;
    r.station = 10;
    r.end = 1;
    r.route = route;
    r.action = action;
    Frame f;
    assert(packRequest(r,f) && bus[5].queue(f,now));
    run(500);
  }
  void prepareExit() {
    assert(nodes[0].request(ab));
    run(14000);
    expect(ab,1);
    send(2);
    assert(station->state() == R::SETTING && memory.id == 2);
    assert(hardware.requested[0] == P::DIVERGING && !hardware.relay[0]);
    straight.value = Sample::INACTIVE;
    diverging.value = Sample::ACTIVE;
    run(1);
    assert(station->state() == R::LOCKED);
    run(1);
    assert(station->state() == R::CLEARED && hardware.relay[0] && hardware.relay[1]);
    assert(!hardware.relay[2] && !hardware.relay[3] && exitDisplay.image.rows[3]);
  }
  void reverse(int i) {
    ++axle[i].event;
    ++(i < 3 ? axle[i].towardA : axle[i].towardB);
    run(1700);
  }
};

void departure() {
  Station s;
  s.send(2);
  assert(s.station->state() == R::IDLE);
  s.prepareExit();
  s.send(3);
  assert(s.station->route() == 2 && !s.point.request(P::STRAIGHT,s.now,{false,false,false}));
  s.free.value = S::OCCUPIED;
  s.run(1);
  assert(s.station->state() == R::CLEARED);
  s.move(0);
  assert(s.station->state() == R::OCCUPIED && !s.hardware.relay[0] && !s.exitDisplay.image.rows[3]);
  s.send(2,A::RELEASE_ROUTE);
  assert(s.memory.id == 2);
  s.free.value = S::FREE;
  s.move(1);
  s.move(2);
  s.run(1200);
  s.send(2,A::RELEASE_ROUTE);
  assert(s.station->state() == R::IDLE && !s.memory.id);
  s.run(600);
  bool released = false;
  for (const auto& frame : s.wire.history)
    if (frame.type == Message::ROUTE_STATUS && get16(frame.payload) == 2)
      released = frame.payload[2] == uint8_t(R::IDLE);
  assert(released);
}

void arrival() {
  Station s;
  assert(s.nodes[4].request(ba));
  s.run(15000);
  s.expect(ba,1);
  s.reverse(4);
  s.reverse(3);
  s.reverse(2);
  s.send(1);
  assert(s.station->state() == R::CLEARED && s.entryHardware.relay[0] && s.entryHardware.relay[1]);
  for (int i = 0; i < 4; ++i) assert(!s.hardware.relay[i]);
  s.reverse(1);
  assert(s.station->state() == R::OCCUPIED && !s.entryHardware.relay[0] && !s.entryHardware.relay[1]);
  assert(s.entryDisplay.image.rows[3]);
  s.send(1,A::RELEASE_ROUTE);
  assert(s.station->state() == R::OCCUPIED && s.entryDisplay.image.rows[3]);
  s.free.value = S::OCCUPIED;
  s.reverse(0);
  assert(s.entryDisplay.image.rows[3]);
  s.free.value = S::FREE;
  s.run(2);
  assert(!s.entryDisplay.image.rows[3] && s.memory.id == 1);
  s.send(1,A::RELEASE_ROUTE);
  assert(s.station->state() == R::IDLE);
}

void shunting() {
  Station s;
  s.send(4);
  assert(!s.station->lineClaim() && s.exit.aspect() == Aspect::SHUNTING);
  assert(!s.hardware.relay[0] && !s.hardware.relay[1]);
  s.run(1000);
  assert(s.exitDisplay.image.rows[0] == 2);
  s.move(0);
  assert(s.exit.aspect() == Aspect::HALT && s.station->state() == R::OCCUPIED);
  Station returning;
  returning.move(0);
  returning.send(3);
  assert(returning.entry.aspect() == Aspect::SHUNTING && !returning.entryHardware.relay[0]);
  returning.reverse(0);
  assert(returning.entry.aspect() == Aspect::HALT);
}

void faults() {
  Station s;
  s.prepareExit();
  s.diverging.value = Sample::INACTIVE;
  s.run(1);
  assert(s.station->fault() == RouteFault::POINT && s.memory.id && !s.hardware.relay[0]);
  s.send(2,A::RELEASE_ROUTE);
  assert(s.memory.id);
  Station restarted;
  restarted.prepareExit();
  RouteManager replacement(restarted.nodes[0],restarted.exit,restarted.entry,restarted.memory);
  assert(replacement.begin(restarted.points,1,restarted.now));
  restarted.station = &replacement;
  assert(replacement.fault() == RouteFault::RESTART && !restarted.hardware.relay[0]);
  assert(!restarted.point.request(P::STRAIGHT,restarted.now,{false,false,false}));
  restarted.send(2,A::RELEASE_ROUTE);
  assert(!restarted.memory.id && replacement.state() == R::IDLE);
  Station failed;
  failed.memory.writable = false;
  failed.send(4);
  assert(failed.station->fault() == RouteFault::STORAGE && failed.exit.aspect() == Aspect::HALT);
  Station occupied;
  occupied.free.value = S::OCCUPIED;
  occupied.send(4);
  assert(occupied.station->state() == R::IDLE && !occupied.memory.id);
  Station cancel;
  cancel.send(4);
  cancel.send(4,A::CANCEL_ROUTE);
  assert(cancel.station->fault() == RouteFault::CANCELLED && cancel.memory.id == 4);
  cancel.memory.writable = false;
  cancel.send(4,A::RELEASE_ROUTE);
  assert(cancel.station->fault() == RouteFault::STORAGE && cancel.memory.id == 4);
  cancel.memory.writable = true;
  cancel.send(4,A::RELEASE_ROUTE);
  assert(cancel.station->state() == R::IDLE && !cancel.memory.id);
  Station wrong;
  wrong.send(4);
  wrong.reverse(0);
  assert(wrong.station->state() == R::FAULT && wrong.exit.aspect() == Aspect::HALT);
  Station lost;
  lost.prepareExit();
  lost.wire.drop = true;
  lost.run(1600);
  assert(lost.station->state() == R::FAULT && !lost.hardware.relay[0] && lost.memory.id);
}
}

int main() {
  departure();
  arrival();
  shunting();
  faults();
  puts("routes ok");
}
