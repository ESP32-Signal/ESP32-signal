#pragma once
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

}
