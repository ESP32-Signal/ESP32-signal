#pragma once
#include "messages.h"

namespace rail {
enum class PanelAction : uint8_t { ROUTE, CANCEL, TOGGLE, LOCK, UNLOCK, STOP, TO_A, TO_B };
enum class CommandResult : uint8_t {
  NONE, RECEIVED = 1, ACCEPTED = 2, REJECTED = 4, RUNNING = 8, DONE = 16, FAILED = 32
};
constexpr uint8_t resultBit(CommandResult r) { return uint8_t(r); }
struct PanelCommand {
  PanelAction action = PanelAction::ROUTE;
  Id object = 0;
  uint32_t number = 0, ticket = 0, stationBoot = 0;
};
struct PointReport {
  PointPosition position = PointPosition::UNKNOWN, target = PointPosition::UNKNOWN;
  SectionState area = SectionState::UNKNOWN;
  bool locked = false;
};
struct PanelState {
  Id route = 0;
  RouteState state = RouteState::IDLE;
  uint8_t fault = 0;
  SectionState area = SectionState::UNKNOWN, block = SectionState::UNKNOWN;
  Aspect signal[2] = {};
  uint8_t unknownSignals = 3;
  DirectionState direction = DirectionState::UNKNOWN, requested = DirectionState::UNKNOWN;
  PointReport points[maxPoints];
  uint32_t ticket = 0;
  Address recipient = 0;
  uint32_t panelBoot = 0, number = 0;
  uint8_t results = 0;
};
constexpr uint8_t panelCommandSize = 31;
bool validPanelFrame(const Frame& f);
bool encodePanelCommand(const Config& panel, const PanelCommand& cmd, Frame& f);
bool decodePanelCommand(const Config& station, const Frame& f, PanelCommand& cmd);
bool encodePanelState(const Config& station, const PanelState& s, Frame& f);
bool decodePanelState(const Config& panel, const Frame& f, PanelState& s);
}
