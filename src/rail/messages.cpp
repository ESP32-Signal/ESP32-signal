#include "panel_frame.h"
#include "messages.h"

namespace rail {
namespace {
using M = Message;
using A = OperatorAction;
Message actionType(A action) {
  switch (action) {
    case A::REQUEST_ROUTE: case A::CANCEL_ROUTE: return M::ROUTE_REQUEST;
    case A::RELEASE_ROUTE: return M::ROUTE_RELEASE;
    case A::REQUEST_A_TO_B: case A::REQUEST_B_TO_A: return M::DIRECTION_REQUEST;
    case A::CANCEL_DIRECTION: return M::DIRECTION_CANCEL;
  }
  return M::HELLO;
}

bool validAction(M type, A action, Id route) {
  return action <= A::CANCEL_DIRECTION && type == actionType(action) &&
         (action <= A::RELEASE_ROUTE) == (route != 0);
}
}

bool directed(Message type) {
  switch (type) {
    case M::DIRECTION_REQUEST: case M::DIRECTION_PREPARE: case M::DIRECTION_ACK:
    case M::DIRECTION_COMMIT: case M::DIRECTION_CANCEL: case M::ROUTE_REQUEST:
    case M::POINT_TOGGLE_REQUEST: case M::POINT_LOCK_REQUEST:
    case M::POINT_UNLOCK_REQUEST: case M::SIGNAL_STOP_REQUEST:
    case M::ROUTE_RELEASE: case M::SIGNAL_COMMAND: return true;
    default: return false;
  }
}

bool validMessage(const Frame& f) {
  const uint8_t* p = f.payload;
  if (!f.destination || directed(f.type) != (f.destination != broadcast)) return false;
  switch (f.type) {
    case M::HELLO: return f.length == 1 && p[0] <= uint8_t(ModuleType::CONTROL_PANEL);
    case M::TOKEN: case M::HEARTBEAT: return f.length == 0;
    case M::MODULE_STATUS: return f.length == 3 && p[0] <= uint8_t(ModuleType::CONTROL_PANEL);
    case M::AXLE_COUNTER_STATUS: case M::SECTION_STATUS:
      if (!get16(p) || p[22] > 3 || !get16(p+23) || !get16(p+25) ||
          !p[27] || p[27] == broadcast || p[28] > 7 || !get16(p+29)) return false;
      if (f.type == M::AXLE_COUNTER_STATUS) return f.length == 35 && get32(p+31);
      return f.length == 48 && p[35] <= uint8_t(SectionState::FAULT);
    case M::AXLE_EVENT: return f.length == 7 && get16(p) && p[6] <= 1;
    case M::POINT_TOGGLE_REQUEST: case M::POINT_LOCK_REQUEST:
    case M::POINT_UNLOCK_REQUEST: case M::SIGNAL_STOP_REQUEST:
    case M::STATE_SNAPSHOT: return validPanelFrame(f);
    case M::DIRECTION_REQUEST: case M::ROUTE_REQUEST:
      if (f.length == panelCommandSize) return validPanelFrame(f);
      // fall through
    case M::DIRECTION_CANCEL: case M::ROUTE_RELEASE:
      return f.length == 17 && get16(p+8) && get16(p+10) && get16(p+12) &&
             validAction(f.type,A(p[16]),get16(p+14));
    case M::DIRECTION_PREPARE: case M::DIRECTION_ACK: case M::DIRECTION_COMMIT:
      return f.length == 19 && get16(p+8) && get32(p+10) && get32(p+14) &&
             (p[18] == uint8_t(DirectionState::A_TO_B) || p[18] == uint8_t(DirectionState::B_TO_A));
    case M::DIRECTION_STATUS:
      return f.length == 14 && get16(p) && p[10] <= uint8_t(DirectionState::FAULT) &&
             (p[11] & 15) < 12 && p[11] < 48 && (p[11] & 3) != 2 && p[12] && p[13] && p[12] != p[13] &&
             p[12] != broadcast && p[13] != broadcast;
    case M::ROUTE_STATUS: return f.length == 3 && get16(p) && p[2] <= uint8_t(RouteState::FAULT);
    case M::SIGNAL_COMMAND:
      return f.length == 18 && get16(p+8) && get32(p+10) && get16(p+14) &&
             p[16] <= uint8_t(Aspect::SHUNTING) &&
             (p[16] ? p[17] >= 1 && p[17] <= 9 : p[17] == 0);
    case M::SIGNAL_STATUS: return f.length == 2 && p[0] <= uint8_t(Aspect::SHUNTING) &&
                                   (p[0] ? p[1] >= 1 && p[1] <= 9 : p[1] == 0);
    case M::POINT_STATUS: return f.length == 3 && p[0] && p[0] <= maxPoints &&
                                 p[1] <= uint8_t(PointPosition::FAULT) && p[2] <= uint8_t(SectionState::FAULT);
    case M::FAULT_STATUS: return f.length == 4;
  }
  return false;
}

bool packRequest(const OperatorRequest& r, Frame& f) {
  f = Frame{};
  if (!r.source || r.source == broadcast || r.destination == r.source ||
      !validAction(actionType(r.action),r.action,r.route)) return false;
  f.source = r.source;
  f.destination = r.destination;
  f.type = actionType(r.action);
  f.length = 17;
  put16(f.payload+8,r.line);
  put16(f.payload+10,r.station);
  put16(f.payload+12,r.end);
  put16(f.payload+14,r.route);
  f.payload[16] = uint8_t(r.action);
  return validMessage(f);
}

bool unpackRequest(const Frame& f, const Config& c, Address dispatcher, OperatorRequest& out) {
  out = OperatorRequest{};
  if (c.role != ModuleType::STATION || f.destination != c.address || !dispatcher ||
      dispatcher != f.source || f.length != 17 || !validMessage(f) ||
      c.line != get16(f.payload+8) || c.station != get16(f.payload+10) ||
      c.stationEnd != get16(f.payload+12) || c.routeCount > maxRoutes) return false;
  Id route = get16(f.payload+14);
  bool found = !route;
  for (unsigned i = 0; i < c.routeCount; ++i) found |= c.routes[i].id == route;
  if (!found) return false;
  out.source = dispatcher;
  out.destination = c.address;
  out.line = c.line;
  out.station = c.station;
  out.end = c.stationEnd;
  out.route = route;
  out.action = A(f.payload[16]);
  return true;
}
}
