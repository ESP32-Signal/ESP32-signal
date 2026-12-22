#pragma once
#include <stdint.h>

namespace rail {
using Id = uint16_t;
using Address = uint8_t;
using Millis = uint32_t;

enum class ModuleType : uint8_t { BLOCK_POST, ENTRY_SIGNAL, STATION, DISPATCHER, CONTROL_PANEL };
inline bool operatorRole(ModuleType r) {
  return r == ModuleType::DISPATCHER || r == ModuleType::CONTROL_PANEL;
}
enum class SectionType : uint8_t { LINE_BLOCK, SHUNTING_SECTION, POINT_SECTION };
enum class SectionState : uint8_t { UNKNOWN, FREE, OCCUPIED, FAULT };
enum class DirectionState : uint8_t {
  UNKNOWN, NEUTRAL, A_TO_B, B_TO_A, DRAIN_A_TO_B, DRAIN_B_TO_A, CHANGE_PENDING, FAULT
};
enum class PointPosition : uint8_t { UNKNOWN, STRAIGHT, DIVERGING, MOVING, FAULT };
enum class RouteType : uint8_t { ENTRY, EXIT, SHUNTING_ENTRY, SHUNTING_EXIT };
enum class RouteState : uint8_t {
  IDLE, REQUESTED, SETTING, LOCKED, CLEARED, OCCUPIED, RELEASING, FAULT
};
enum class Aspect : uint8_t { HALT, FREI, FREI_REDUCED, SHUNTING };
enum class Mode : uint8_t { SIMULATION, DEVICE };

struct AxleSnapshot {
  uint32_t boot = 0, event = 0;
  uint64_t towardA = 0, towardB = 0;
  bool valid = false, partial = false;
};

struct State {
  Aspect signal[2] = {Aspect::HALT, Aspect::HALT};
  SectionState adjacent[2] = {SectionState::UNKNOWN, SectionState::UNKNOWN};
  DirectionState direction = DirectionState::UNKNOWN;
  RouteState route = RouteState::IDLE;
  bool movementLocked = true;
  AxleSnapshot axle;
};

inline bool elapsed(Millis now, Millis start, Millis interval) {
  return now - start >= interval;
}
}
