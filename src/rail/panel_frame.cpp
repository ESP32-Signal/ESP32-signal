#include "panel_frame.h"

namespace rail {
namespace {
using M = Message;
using A = PanelAction;
M type(A a) {
  switch (a) {
    case A::ROUTE: case A::CANCEL: return M::ROUTE_REQUEST;
    case A::TOGGLE: return M::POINT_TOGGLE_REQUEST;
    case A::LOCK: return M::POINT_LOCK_REQUEST;
    case A::UNLOCK: return M::POINT_UNLOCK_REQUEST;
    case A::STOP: return M::SIGNAL_STOP_REQUEST;
    case A::TO_A: case A::TO_B: return M::DIRECTION_REQUEST;
  }
  return M::HELLO;
}
void identity(const Config& c, uint8_t* p) {
  put16(p,c.line);
  put16(p+2,c.station);
  put16(p+4,c.stationEnd);
  put16(p+6,c.panelRevision);
}
bool matches(const Config& c, const uint8_t* p) {
  return get16(p) == c.line && get16(p+2) == c.station && get16(p+4) == c.stationEnd &&
         get16(p+6) == c.panelRevision;
}
}

bool validPanelFrame(const Frame& f) {
  auto p = f.payload;
  if (f.type != M::STATE_SNAPSHOT) {
    p += 8;
    if (f.length != panelCommandSize || !get16(p) || !get16(p+2) || !get16(p+4) ||
        !get16(p+6) || !get16(p+8) || p[10] > uint8_t(A::TO_B) || type(A(p[10])) != f.type ||
        !get32(p+11) || !get32(p+15) || !get32(p+19)) return false;
    Id id = get16(p+8);
    if (f.type == M::SIGNAL_STOP_REQUEST) return id <= 2;
    if (f.type == M::DIRECTION_REQUEST) return id == get16(p);
    return f.type == M::ROUTE_REQUEST || id <= maxPoints;
  }
  if (f.length != 46 || !get16(p) || !get16(p+2) || !get16(p+4) || !get16(p+6) ||
      p[10] > uint8_t(RouteState::FAULT) || (p[10] == 0) != (get16(p+8) == 0) ||
      p[12] > 3 || p[13] > 3 || p[14] > 3 || p[15] > 3 ||
      p[16] > 3 || p[17] > uint8_t(DirectionState::FAULT) || p[18] > 3 || p[18] == 1 ||
      p[19] || !get32(p+32) || p[36] == broadcast || p[45] > 63) return false;
  for (int i = 20; i < 32; i += 4)
    if (p[i] > uint8_t(PointPosition::FAULT) || p[i+1] > uint8_t(PointPosition::DIVERGING) ||
        p[i+2] > 3 || p[i+3] > 1) return false;
  if (!p[36]) return !get32(p+37) && !get32(p+41) && !p[45];
  if (!get32(p+37) || !get32(p+41)) return false;
  // A rejection cannot coexist with acceptance, nor success with failure.
  auto flags = p[45];
  if (!(flags & resultBit(CommandResult::RECEIVED))) return false;
  if (flags & resultBit(CommandResult::REJECTED))
    return flags == (resultBit(CommandResult::RECEIVED) | resultBit(CommandResult::REJECTED));
  if (flags == resultBit(CommandResult::RECEIVED)) return true;
  return (flags & resultBit(CommandResult::ACCEPTED)) &&
         !((flags & resultBit(CommandResult::DONE)) && (flags & resultBit(CommandResult::FAILED)));
}

bool encodePanelCommand(const Config& c, const PanelCommand& cmd, Frame& f) {
  f = Frame{};
  f.source = c.address;
  f.destination = c.controlledStation;
  f.type = type(cmd.action);
  f.length = panelCommandSize;
  auto p = f.payload+8;
  identity(c,p);
  put16(p+8,cmd.object);
  p[10] = uint8_t(cmd.action);
  put32(p+11,cmd.number);
  put32(p+15,cmd.ticket);
  put32(p+19,cmd.stationBoot);
  return c.role == ModuleType::CONTROL_PANEL && validMessage(f);
}

bool decodePanelCommand(const Config& c, const Frame& f, PanelCommand& cmd) {
  const auto p = f.payload+8;
  if (c.role != ModuleType::STATION || f.destination != c.address || !f.boot ||
      f.length != panelCommandSize || !validMessage(f) || !validPanelFrame(f) || !matches(c,p))
    return false;
  cmd.object = get16(p+8);
  cmd.action = A(p[10]);
  cmd.number = get32(p+11);
  cmd.ticket = get32(p+15);
  cmd.stationBoot = get32(p+19);
  return true;
}

bool encodePanelState(const Config& c, const PanelState& s, Frame& f) {
  f = Frame{};
  f.source = c.address;
  f.type = M::STATE_SNAPSHOT;
  f.length = 46;
  auto p = f.payload;
  identity(c,p);
  put16(p+8,s.route);
  p[10] = uint8_t(s.state);
  p[11] = s.fault;
  p[12] = uint8_t(s.area);
  p[13] = uint8_t(s.block);
  p[14] = uint8_t(s.signal[0]);
  p[15] = uint8_t(s.signal[1]);
  p[16] = s.unknownSignals;
  p[17] = uint8_t(s.direction);
  p[18] = uint8_t(s.requested);
  for (unsigned i = 0; i < maxPoints; ++i) {
    const auto& w = s.points[i];
    auto q = p+20+4*i;
    q[0] = uint8_t(w.position);
    q[1] = uint8_t(w.target);
    q[2] = uint8_t(w.area);
    q[3] = w.locked;
  }
  put32(p+32,s.ticket);
  p[36] = s.recipient;
  put32(p+37,s.panelBoot);
  put32(p+41,s.number);
  p[45] = s.results;
  return validMessage(f);
}

bool decodePanelState(const Config& c, const Frame& f, PanelState& s) {
  auto p = f.payload;
  if (f.type != M::STATE_SNAPSHOT || f.source != c.controlledStation || !f.boot ||
      !validMessage(f) || !matches(c,p)) return false;
  s.route = get16(p+8);
  s.state = RouteState(p[10]);
  s.fault = p[11];
  s.area = SectionState(p[12]);
  s.block = SectionState(p[13]);
  s.signal[0] = Aspect(p[14]);
  s.signal[1] = Aspect(p[15]);
  s.unknownSignals = p[16];
  s.direction = DirectionState(p[17]);
  s.requested = DirectionState(p[18]);
  for (unsigned i = 0; i < maxPoints; ++i) {
    auto q = p+20+4*i;
    s.points[i].position = PointPosition(q[0]);
    s.points[i].target = PointPosition(q[1]);
    s.points[i].area = SectionState(q[2]);
    s.points[i].locked = q[3];
  }
  s.ticket = get32(p+32);
  s.recipient = p[36];
  s.panelBoot = get32(p+37);
  s.number = get32(p+41);
  s.results = p[45];
  return true;
}
}
