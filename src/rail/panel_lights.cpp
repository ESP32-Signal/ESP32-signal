#include "panel.h"

namespace rail {
namespace {
using F = Field;
using C = Color;
using P = PointPosition;
using D = DirectionState;
using R = RouteState;
using S = SectionState;
bool unknown(S s) { return s == S::FAULT || s == S::UNKNOWN; }
bool badPoint(const PointReport& p) {
  return p.position == P::UNKNOWN || p.position == P::FAULT || unknown(p.area) ||
         (p.position == P::MOVING && p.target != P::STRAIGHT && p.target != P::DIVERGING);
}
bool track(C color, S s, R route, bool blink) {
  if (unknown(s) || route == R::FAULT) {
    if (s == S::OCCUPIED && color == C::RED) return true;
    return color == C::YELLOW && blink;
  }
  if (s == S::OCCUPIED) return color == C::RED;
  if (color != C::WHITE) return false;
  if (route == R::SETTING || route == R::REQUESTED) return blink;
  return route == R::LOCKED || route == R::CLEARED || route == R::OCCUPIED;
}
}

bool panelAlarm(const PanelState& s, const Config& c, const Diagnostics& diag) {
  if (!diag.synced || diag.stuck || diag.ioFault() || s.fault || s.unknownSignals ||
      unknown(s.area) || s.direction == D::FAULT || s.direction == D::UNKNOWN) return true;
  for (unsigned i = 0; i < c.routeCount; ++i)
    if (c.routes[i].lineBlock && unknown(s.block)) return true;
  for (unsigned i = 0; i < c.pointCount; ++i) if (badPoint(s.points[i])) return true;
  return false;
}

bool illuminated(const Lamp& l, const Config& c, const PanelState& s,
                 const Diagnostics& diag, bool blink) {
  const auto color = l.color;
  const auto id = l.object;
  bool valid = diag.synced && !diag.ioFault();
  if (l.field == F::BUZZER) return !diag.acknowledged && panelAlarm(s,c,diag);
  if (l.field == F::LAMP_TEST) return diag.testing;
  if (diag.testing) return true;
  const Route* active = nullptr;
  for (unsigned i = 0; i < c.routeCount; ++i)
    if (s.route == c.routes[i].id) active = &c.routes[i];
  switch (l.field) {
    case F::SECTION: {
      S state = S::UNKNOWN;
      bool part = false;
      if (id == c.adjacent[0].id) {
        state = s.area;
        part = active && active->shuntingSection == id;
      }
      for (unsigned i = 0; i < c.pointCount; ++i) if (id == c.pointSections[i]) {
        state = s.points[i].area;
        part = active && (active->pointMask & (1u << i));
      }
      for (unsigned i = 0; i < c.routeCount; ++i) if (id == c.routes[i].lineBlock) {
        state = s.block;
        part = active && active->lineBlock == id;
      }
      return track(color,valid ? state : S::UNKNOWN,part ? s.state : R::IDLE,blink);
    }
    case F::UNMONITORED: return blink;
    case F::LOCKED: case F::STRAIGHT: case F::DIVERGING: {
      if (!id || id > c.pointCount) return false;
      const auto& p = s.points[id-1];
      if (l.field == F::LOCKED) return valid && p.locked;
      if (!valid) return color == C::YELLOW && blink;
      if (color == C::RED) return p.area == S::OCCUPIED;
      if (badPoint(p)) return color == C::YELLOW && blink;
      if (p.area == S::OCCUPIED || color != C::WHITE) return false;
      P field = l.field == F::STRAIGHT ? P::STRAIGHT : P::DIVERGING;
      return p.position == field || (p.position == P::MOVING && p.target == field && blink);
    }
    case F::SIGNAL_FAULT: case F::SIGNAL: {
      if (!id || id > 2) return false;
      bool fault = !valid || (s.unknownSignals & (1u << (id-1)));
      if (l.field == F::SIGNAL_FAULT) return fault && blink;
      if (fault) return false;
      Aspect a = s.signal[id-1];
      if (a == Aspect::HALT) return color == C::RED;
      if (a == Aspect::SHUNTING) return color == C::WHITE;
      return color == C::GREEN || (a == Aspect::FREI_REDUCED && color == C::YELLOW);
    }
    case F::TO_A: case F::TO_B: {
      if (!valid || s.direction == D::FAULT || s.direction == D::UNKNOWN || unknown(s.block))
        return false;
      D d = l.field == F::TO_A ? D::B_TO_A : D::A_TO_B;
      return s.requested == d ? blink : s.direction == d;
    }
    case F::BLOCK:
      if (color == C::RED) return valid && s.block == S::OCCUPIED;
      return blink && (!valid || unknown(s.block) || s.direction == D::FAULT || s.direction == D::UNKNOWN);
    case F::FAULT: return panelAlarm(s,c,diag) && (blink || diag.acknowledged);
    case F::LINK: return !diag.synced;
    case F::STUCK: return diag.stuck;
    case F::IO_FAULT: return diag.ioFault();
    default: return false;
  }
}
}
