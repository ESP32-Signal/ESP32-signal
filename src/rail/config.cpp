#include "rail_config.h"

namespace rail {
namespace {
bool member(const Config& c, Address id) {
  for (unsigned i = 0; i < c.peerCount; ++i)
    if (c.peers[i] == id) return true;
  return false;
}

bool validProfile(const Config& c, Mode mode) {
  const auto& h = c.hardware;
  if (!h.id || h.mode != mode || mode > Mode::DEVICE ||
      h.rotation > 3 || h.brightness > 15) return false;
  if (mode == Mode::SIMULATION) return true;

  // Direct GPIO profiles only. Board-specific approval is still required.
  bool used[40] = {};
  auto pin = [&](const Pin& p, Startup startup) {
    int n = p.gpio;
    if (n < 0 || n >= 40 || used[n] || p.startup != startup ||
        p.active == Level::UNSET || p.active > Level::HIGH_ACTIVE ||
        (startup != Startup::UNSET && n >= 34)) return false;
    used[n] = true;
    return true;
  };
  if (!pin(h.rx, Startup::UNSET) || !pin(h.tx, Startup::INACTIVE) ||
      !pin(h.enable, Startup::INACTIVE) || !pin(h.axle[0], Startup::UNSET) ||
      !pin(h.axle[1], Startup::UNSET)) return false;
  for (unsigned i = 0; i < (c.role == ModuleType::STATION ? 8u : 4u); ++i) {
    bool drive = i >= 2 && i < 2u + c.pointCount;
    if (!pin(h.relay[i], drive ? Startup::ISOLATED : Startup::INACTIVE)) return false;
  }
  for (unsigned i = 0; i < c.pointCount; ++i) {
    const auto& a = h.contacts[i];
    if (!pin(a.straight, Startup::UNSET) || !pin(a.diverging, Startup::UNSET) ||
        !pin(a.free, Startup::UNSET)) return false;
  }
  return c.role == ModuleType::BLOCK_POST ||
         (pin(h.data, Startup::INACTIVE) && pin(h.clock, Startup::INACTIVE) &&
          pin(h.select, Startup::INACTIVE));
}

bool validRoutes(const Config& c) {
  for (unsigned i = 0; i < c.routeCount; ++i) {
    const auto& r = c.routes[i];
    bool shunt = r.type == RouteType::SHUNTING_ENTRY || r.type == RouteType::SHUNTING_EXIT;
    if (!r.id || !r.track || r.type > RouteType::SHUNTING_EXIT ||
        (shunt ? r.aspect != Aspect::SHUNTING :
          (r.aspect != Aspect::FREI && r.aspect != Aspect::FREI_REDUCED)) ||
        r.shuntingSection != c.adjacent[0].id || (!shunt && !r.lineBlock) ||
        r.lineBlock == r.shuntingSection || (r.pointMask >> c.pointCount) ||
        (r.conflicts >> c.routeCount) || (r.conflicts & (1u << i))) return false;
    for (unsigned j = 0; j < i; ++j)
      if (c.routes[j].id == r.id ||
          ((r.conflicts >> j) & 1) != ((c.routes[j].conflicts >> i) & 1)) return false;
    for (unsigned j = 0; j < maxPoints; ++j) {
      auto pos = r.required[j];
      if (r.pointMask & (1u << j)) {
        if (pos != PointPosition::STRAIGHT && pos != PointPosition::DIVERGING) return false;
      } else if (pos != PointPosition::UNKNOWN) return false;
    }
  }
  return true;
}
}

Error validate(const Config& c, Mode runtime) {
  if (c.version != schema) return Error::VERSION;
  bool station = c.role == ModuleType::STATION;
  bool block = c.role == ModuleType::BLOCK_POST;
  if (!c.line || !c.counter || c.role > ModuleType::STATION ||
      (!block && (!c.station || !c.stationEnd))) return Error::IDENTITY;
  if (!c.baud || c.peerCount > maxPeers) return Error::BUS;
  for (unsigned i = 0; i < c.peerCount; ++i) {
    if (!c.peers[i] || c.peers[i] == 255) return Error::BUS;
    for (unsigned j = 0; j < i; ++j)
      if (c.peers[i] == c.peers[j]) return Error::BUS;
  }
  if (!member(c,c.address) || !member(c,c.ends[0]) || !member(c,c.ends[1]) ||
      c.ends[0] == c.ends[1] ||
      station != (c.address == c.ends[0] || c.address == c.ends[1])) return Error::TOPOLOGY;
  if (!c.debounce || c.passage <= c.debounce || !c.freshness ||
      (c.pointCount && !c.travel)) return Error::TIMING;
  if (c.pointCount > maxPoints || c.routeCount > maxRoutes ||
      (!station && (c.pointCount || c.routeCount))) return Error::ROUTE;
  for (unsigned i = 0; i < (station ? 1u : 2u); ++i) {
    const auto& s = c.adjacent[i];
    auto expected = !block && !i ? SectionType::SHUNTING_SECTION : SectionType::LINE_BLOCK;
    if (!s.id || s.type != expected || !member(c,s.neighbor) || s.neighbor == c.address ||
        (s.owner != c.address && s.owner != s.neighbor) ||
        (i && (s.id == c.adjacent[0].id || s.neighbor == c.adjacent[0].neighbor)))
      return Error::TOPOLOGY;
  }
  if (station && c.adjacent[1].id) return Error::TOPOLOGY;
  for (unsigned i = 0; i < c.pointCount; ++i) {
    if (!c.pointSections[i] || c.pointSections[i] == c.adjacent[0].id) return Error::TOPOLOGY;
    for (unsigned j = 0; j < i; ++j)
      if (c.pointSections[i] == c.pointSections[j]) return Error::TOPOLOGY;
  }
  if (!validProfile(c,runtime)) return Error::PROFILE;
  return validRoutes(c) ? Error::OK : Error::ROUTE;
}
}
