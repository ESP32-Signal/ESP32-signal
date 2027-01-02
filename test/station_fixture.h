#pragma once
#include "network.h"
namespace {
using P = PointPosition;
struct Memory : RouteStore {
  Id id = 0;
  bool writable = true;
  bool load(Id& out) override { out = id; return true; }
  bool save(Id n) override {
    if (!writable) return false;
    id = n;
    return true;
  }
};

void setupStation(Config& c) {
  c.pointCount = 1;
  c.pointSections[0] = 12;
  c.travel = 1800;
  c.routeCount = 4;
  for (int i = 0; i < 4; ++i) {
    auto& r = c.routes[i];
    r.id = r.track = i+1;
    r.type = RouteType(i);
    r.shuntingSection = 1;
    r.lineBlock = i < 2 ? 2 : 0;
    r.aspect = i < 2 ? Aspect::FREI_REDUCED : Aspect::SHUNTING;
    r.pointMask = 1;
    r.required[0] = i == 1 ? P::DIVERGING : P::STRAIGHT;
    r.conflicts = 15 ^ (1u << i);
  }
}

}
