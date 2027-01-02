#include "panel.h"

namespace rail {
namespace {
using K = Key;
using F = Field;
using C = Color;
using E = PanelError;
const Button* keyAt(const PanelPlan& plan, unsigned input) {
  for (unsigned i = 0; i < plan.buttons; ++i)
    if (plan.button[i].input == input) return &plan.button[i];
  return nullptr;
}
bool object(const Config& c, const Button& b) {
  if (b.key >= K::WGT) return !b.object;
  if (!b.object) return false;
  if (b.key == K::LINE) return b.object == c.line;
  if (b.key == K::POINT) return b.object <= c.pointCount;
  if (b.key == K::SIGNAL || b.key == K::SHUNT) return b.object <= 2;
  for (unsigned i = 0; i < c.routeCount; ++i) {
    const auto& r = c.routes[i];
    if (b.key == K::DESTINATION && r.type != RouteType::EXIT && b.object == r.track) return true;
    if (b.key == K::START && ((r.type == RouteType::ENTRY && b.object == 2) ||
        (r.type == RouteType::EXIT && b.object == r.track))) return true;
  }
  return false;
}
bool lampObject(const Config& c, const Lamp& l) {
  Id id = l.object;
  if (l.field >= F::FAULT) return !id;
  if (!id) return false;
  if (l.field == F::SECTION) {
    if (id == c.adjacent[0].id) return true;
    for (unsigned i = 0; i < c.pointCount; ++i) if (c.pointSections[i] == id) return true;
    for (unsigned i = 0; i < c.routeCount; ++i) if (c.routes[i].lineBlock == id) return true;
    return false;
  }
  if (l.field == F::UNMONITORED) {
    for (unsigned i = 0; i < c.routeCount; ++i) if (c.routes[i].track == id) return true;
    return false;
  }
  if (l.field <= F::LOCKED) return id <= c.pointCount;
  if (l.field <= F::SIGNAL_FAULT) return id <= 2;
  return id == c.line;
}
bool supported(const Lamp& l) {
  if (l.field > F::BUZZER || l.color > C::YELLOW) return false;
  switch (l.field) {
    case F::SECTION: case F::STRAIGHT: case F::DIVERGING: return l.color != C::GREEN;
    case F::SIGNAL: return true;
    case F::BLOCK: return l.color == C::YELLOW || l.color == C::RED;
    case F::TO_A: case F::TO_B: case F::LAMP_TEST: case F::BUZZER: return l.color == C::WHITE;
    default: return l.color == C::YELLOW;
  }
}
bool matches(const Route& r, const Button& a, const Button& b) {
  if (r.type == RouteType::EXIT)
    return a.key == K::START && a.object == r.track && b.key == K::LINE;
  if (b.key != K::DESTINATION || b.object != r.track) return false;
  if (r.type == RouteType::ENTRY) return a.key == K::START && a.object == 2;
  return a.key == K::SHUNT && a.object == (r.type == RouteType::SHUNTING_ENTRY ? 2 : 1);
}
}

PanelError validatePanel(const Config& c, const Config& station, const PanelPlan& plan) {
  if (c.role != ModuleType::CONTROL_PANEL || station.role != ModuleType::STATION ||
      validate(c,c.hardware.mode) != Error::OK || validate(station,station.hardware.mode) != Error::OK ||
      c.controlledStation != station.address || c.station != station.station ||
      c.stationEnd != station.stationEnd || c.line != station.line ||
      c.panelRevision != station.panelRevision || c.peerCount != station.peerCount ||
      c.baud != station.baud || c.busGuard != station.busGuard || c.freshness != station.freshness ||
      c.ends[0] != station.ends[0] || c.ends[1] != station.ends[1] ||
      !plan.buttons || !plan.lamps || plan.paths > maxRoutes ||
      plan.buttons > maxChannels || plan.lamps > maxChannels) return E::CONFIG;
  for (unsigned i = 0; i < c.peerCount; ++i)
    if (c.peers[i] != station.peers[i]) return E::CONFIG;
  bool assigned = false;
  for (unsigned i = 0; i < station.panelCount; ++i) assigned |= station.panels[i] == c.address;
  if (!assigned) return E::CONFIG;
  if (!plan.inputs || plan.inputs > maxBanks || !plan.outputs || plan.outputs > maxBanks) return E::BANK;
  if (!plan.debounce || !plan.overlap || !plan.blink || plan.blink >= 0x80000000u ||
      plan.stuck >= 0x80000000u || plan.stuck <= plan.overlap || plan.debounce >= plan.stuck)
    return E::TIMING;
  for (unsigned i = 0; i < plan.buttons; ++i) {
    const auto& b = plan.button[i];
    if (!b.input || b.input > plan.inputs*32) return E::BANK;
    if (b.key > K::LT) return E::FUNCTION;
    if (!object(station,b)) return E::OBJECT;
    for (unsigned j = 0; j < i; ++j)
      if (plan.button[j].input == b.input) return E::INPUT;
  }
  for (unsigned i = 0; i < plan.lamps; ++i) {
    const auto& l = plan.lamp[i];
    if (!l.output || l.output > plan.outputs*32) return E::BANK;
    if (!supported(l)) return E::FUNCTION;
    if (!lampObject(station,l)) return E::OBJECT;
    for (unsigned j = 0; j < i; ++j) if (plan.lamp[j].output == l.output) return E::OUTPUT;
  }
  for (unsigned i = 0; i < plan.paths; ++i) {
    auto& p = plan.path[i];
    auto a = keyAt(plan,p.start), b = keyAt(plan,p.destination);
    if (!a || !b || a == b) return E::PATH;
    bool found = false;
    for (unsigned j = 0; j < station.routeCount; ++j)
      if (station.routes[j].id == p.route && matches(station.routes[j],*a,*b)) found = true;
    if (!found) return E::PATH;
    for (unsigned j = 0; j < i; ++j) {
      auto x = keyAt(plan,plan.path[j].start), y = keyAt(plan,plan.path[j].destination);
      if (x->key == a->key && x->object == a->object && y->key == b->key && y->object == b->object)
        return E::PATH;
    }
  }
  return E::OK;
}
}
