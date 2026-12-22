#include "rail_config.h"
#include "profiles.h"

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
      h.entryRotation > 3 || h.entryBrightness > 15 || h.rotation > 3 || h.brightness > 15) return false;
  if (mode == Mode::SIMULATION) return true;

  // Board-specific approval is still required.
  bool used[40] = {};
  auto pin = [&](const Pin& p, Startup startup) {
    if (!usablePin(p,startup) || used[p.gpio]) return false;
    used[p.gpio] = true;
    return true;
  };
  if (h.rx.active != Level::HIGH_ACTIVE || h.tx.active != Level::HIGH_ACTIVE ||
      h.enable.active != Level::HIGH_ACTIVE || !pin(h.rx, Startup::UNSET) || !pin(h.tx, Startup::INACTIVE) ||
      !pin(h.enable, Startup::INACTIVE)) return false;
  if (operatorRole(c.role)) {
    for (const auto& relay : h.relay) if (relay.gpio != -1) return false;
    return h.axle[0].gpio == -1 && h.axle[1].gpio == -1 && h.data.gpio == -1 &&
           h.clock.gpio == -1 && h.select.gpio == -1;
  }
  if (!pin(h.axle[0], Startup::UNSET) ||
      !pin(h.axle[1], Startup::UNSET)) return false;
  if ((h.id == relayX2 && c.role != ModuleType::BLOCK_POST) ||
      (h.id == relayX8 && c.role != ModuleType::STATION)) return false;
  if (h.dualSignal != (c.role == ModuleType::STATION)) return false;
  unsigned channels = c.role == ModuleType::STATION ? 8 : (h.id == relayX2 ? 2 : 4);
  for (unsigned i = 0; i < channels; ++i) {
    bool drive = c.role == ModuleType::STATION && i >= 4 && i <= 6;
    if (!pin(h.relay[i], drive ? Startup::ISOLATED : Startup::INACTIVE)) return false;
  }
  if (c.role == ModuleType::STATION &&
      (!pin(h.entryAxle[0], Startup::UNSET) || !pin(h.entryAxle[1], Startup::UNSET))) return false;
  if (h.mcpAddress && (h.mcpAddress < 0x20 || h.mcpAddress > 0x27 ||
      !pin(h.sda, Startup::INACTIVE) || !pin(h.scl, Startup::INACTIVE))) return false;
  bool ports[16] = {};
  for (unsigned i = 0; i < c.pointCount; ++i) {
    if (h.mcpAddress) {
      const auto& group = h.mcp[i];
      const uint8_t channels[] = {group.straight, group.diverging, group.free};
      for (auto channel : channels) {
        if (channel >= 16 || ports[channel]) return false;
        ports[channel] = true;
      }
      continue;
    }
    const auto& a = h.contacts[i];
    if (!pin(a.straight, Startup::UNSET) || !pin(a.diverging, Startup::UNSET) ||
        !pin(a.free, Startup::UNSET)) return false;
  }
  return c.role == ModuleType::BLOCK_POST ||
         (h.data.active == Level::HIGH_ACTIVE && h.clock.active == Level::HIGH_ACTIVE &&
          h.select.active == Level::HIGH_ACTIVE && pin(h.data, Startup::INACTIVE) && pin(h.clock, Startup::INACTIVE) &&
          pin(h.select, Startup::INACTIVE));
}

bool validRoutes(const Config& c) {
  for (unsigned i = 0; i < c.routeCount; ++i) {
    const auto& r = c.routes[i];
    bool shunt = r.type == RouteType::SHUNTING_ENTRY || r.type == RouteType::SHUNTING_EXIT;
    if (!r.id || !r.track || r.track > 9 || r.type > RouteType::SHUNTING_EXIT ||
        (shunt ? r.aspect != Aspect::SHUNTING :
          (r.aspect != Aspect::FREI && r.aspect != Aspect::FREI_REDUCED)) ||
        r.shuntingSection != c.adjacent[0].id || (!shunt && !r.lineBlock) ||
        r.lineBlock == r.shuntingSection || (r.pointMask >> c.pointCount) ||
        (r.conflicts >> c.routeCount) || (r.conflicts & (1u << i))) return false;
    for (unsigned j = 0; j < c.pointCount; ++j)
      if (r.lineBlock && r.lineBlock == c.pointSections[j]) return false;
    for (unsigned j = 0; j < i; ++j)
      if ((r.lineBlock && c.routes[j].lineBlock && r.lineBlock != c.routes[j].lineBlock) ||
          c.routes[j].id == r.id ||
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
  bool desk = operatorRole(c.role);
  if (!c.line || (!desk && !c.counter) || c.role > ModuleType::CONTROL_PANEL ||
      (!block && (!c.station || !c.stationEnd))) return Error::IDENTITY;
  if (!tokenSlot(c) || c.peerCount > maxPeers) return Error::BUS;
  if (c.freshness <= c.peerCount*tokenSlot(c) || c.freshness >= 0x80000000u)
    return Error::TIMING;
  for (unsigned i = 0; i < c.peerCount; ++i) {
    if (!c.peers[i] || c.peers[i] == 255) return Error::BUS;
    for (unsigned j = 0; j < i; ++j)
      if (c.peers[i] == c.peers[j]) return Error::BUS;
  }
  if (!member(c,c.address) || !member(c,c.ends[0]) || !member(c,c.ends[1]) ||
      c.ends[0] == c.ends[1] ||
      station != (c.address == c.ends[0] || c.address == c.ends[1])) return Error::TOPOLOGY;
  if (c.panelCount > maxPanels || (c.panelCount && !station) ||
      ((c.panelCount || c.role == ModuleType::CONTROL_PANEL) && !c.panelRevision))
    return Error::TOPOLOGY;
  for (unsigned i = 0; i < c.panelCount; ++i) {
    Address a = c.panels[i];
    if (!member(c,a) || a == c.ends[0] || a == c.ends[1] ||
        a == c.adjacent[0].neighbor) return Error::TOPOLOGY;
    for (unsigned j = 0; j < i; ++j) if (a == c.panels[j]) return Error::TOPOLOGY;
  }
  if (desk) {
    if (c.counter || c.routeCount || c.pointCount || c.adjacent[0].id || c.adjacent[1].id ||
        (c.controlledStation != c.ends[0] && c.controlledStation != c.ends[1]))
      return Error::TOPOLOGY;
    if (!c.freshness) return Error::TIMING;
    return validProfile(c,runtime) ? Error::OK : Error::PROFILE;
  }
  if (c.controlledStation) return Error::TOPOLOGY;
  if (c.freshness <= 2*c.peerCount*tokenSlot(c)) return Error::TIMING;
  if ((block && !c.relayRelease) || !c.debounce || c.passage <= c.debounce || !c.freshness ||
      (c.pointCount && !c.travel)) return Error::TIMING;
  if (c.pointCount > maxPoints || c.routeCount > maxRoutes ||
      (!station && (c.pointCount || c.routeCount))) return Error::ROUTE;
  for (unsigned i = 0; i < (station ? 1u : 2u); ++i) {
    const auto& s = c.adjacent[i];
    auto expected = !block && !i ? SectionType::SHUNTING_SECTION : SectionType::LINE_BLOCK;
    if (!s.id || s.type != expected || !member(c,s.neighbor) || s.neighbor == c.address ||
        !s.neighborCounter || s.neighborCounter == c.counter ||
        s.localIn == Inbound::UNSET || s.localIn > Inbound::TOWARD_B ||
        s.remoteIn == Inbound::UNSET || s.remoteIn > Inbound::TOWARD_B ||
        (i && (s.localIn == c.adjacent[0].localIn ||
               s.neighborCounter == c.adjacent[0].neighborCounter)) ||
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
