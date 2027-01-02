#pragma once
#include "routes.h"
#include "panel.h"
#include "line_fixture.h"
#include "direction.h"

namespace {
using Dir = DirectionState;
constexpr Dir ab = Dir::A_TO_B, ba = Dir::B_TO_A;

template<int N> struct Network {
  TestWire<N> wire;
  Audit audit;
  BusManager bus[N];
  DirectionManager nodes[N];
  AxleSnapshot axle[N];
  bool claims[N] = {};
  Millis now = UINT32_MAX-400;
  RouteManager* station = nullptr;
  ControlPanel* panels[2] = {};
  void (*configure)(Config&);
  explicit Network(void (*setup)(Config&) = nullptr) : configure(setup) {
    for (int i = 0; i < N; ++i) start(i,1);
    run(2600);
    for (int i = 0; i < 5; ++i) {
      auto c = fixture(i);
      for (const auto& s : c.adjacent) if (s.owner == c.address)
        assert(nodes[i].sections().resetAfterInspection(s.id,7,true,now,audit));
    }
    run(1600);
  }
  void start(int i, uint32_t boot) {
    Config c = fixture(i >= 5 ? 0 : i);
    c.peerCount = N;
    c.peers[5] = 6;
    if (N == 7) c.peers[6] = 7;
    if (i >= 5) {
      c.role = N == 7 ? ModuleType::CONTROL_PANEL : ModuleType::DISPATCHER;
      c.panelRevision = N == 7 ? 1 : 0;
      c.address = i+1;
      c.controlledStation = 1;
      c.counter = 0;
      c.adjacent[0] = Section{};
    }
    if (!i && configure) configure(c);
    c.freshness = N == 7 ? 3500 : 2400;
    axle[i] = AxleSnapshot{};
    axle[i].boot = boot;
    axle[i].valid = true;
    assert(bus[i].begin(c,boot,now));
    assert(nodes[i].begin(c,Mode::SIMULATION,bus[i].generation(),N == 6 && i == 0 ? 6 : 0));
  }
  void run(unsigned duration) {
    while (duration--) {
      ++now;
      wire.tick();
      for (int i = 0; i < N; ++i) {
        Frame other;
        if (!i && station) {
          assert(!station->poll(bus[i],wire.ports[i],axle[i],now,other));
          continue;
        }
        bool pass = i >= 5 && panels[i-5] ?
            panels[i-5]->poll(bus[i],wire.ports[i],now,other) :
            nodes[i].poll(bus[i],wire.ports[i],axle[i],claims[i],now,other);
        if (pass) assert(station && other.source == 1 &&
            (other.type == Message::ROUTE_STATUS || other.type == Message::STATE_SNAPSHOT));
      }
      assert(!(nodes[0].allowsDeparture(ab,now) && nodes[4].allowsDeparture(ba,now)));
    }
    assert(!wire.collisions);
  }
  void expect(Dir d, unsigned version) {
    for (auto& m : nodes) {
      if (m.state()!=d || m.version()!=version)
        fprintf(stderr,"node=%ld now=%u state=%d version=%u\n",&m-nodes,now,int(m.state()),m.version());
      assert(m.state()==d && m.version()==version);
      assert(m.allowsDeparture(ab,now) == (d==ab));
      assert(m.allowsDeparture(ba,now) == (d==ba));
    }
  }
  void move(int i) {
    ++axle[i].event;
    ++(i < 3 ? axle[i].towardB : axle[i].towardA);
    run(1200);
  }
};
using Line = Network<5>;
}

