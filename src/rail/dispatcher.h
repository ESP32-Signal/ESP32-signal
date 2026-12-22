#pragma once
#include "rail_config.h"

namespace rail {
enum class OperatorAction : uint8_t {
  REQUEST_ROUTE, CANCEL_ROUTE, RELEASE_ROUTE, REQUEST_A_TO_B, REQUEST_B_TO_A, CANCEL_DIRECTION
};
struct OperatorRequest {
  Address source = 0, destination = 0;
  Id line = 0, station = 0, end = 0, route = 0;
  OperatorAction action = OperatorAction::REQUEST_ROUTE;
};

// Transport-independent intent only. The station must recheck every interlock.
inline bool makeRequest(const Config& desk, Mode runtime, OperatorAction action,
                        Id route, OperatorRequest& out) {
  out = OperatorRequest{};
  if (desk.role != ModuleType::DISPATCHER || validate(desk,runtime) != Error::OK ||
      action > OperatorAction::CANCEL_DIRECTION ||
      (action <= OperatorAction::RELEASE_ROUTE) != (route != 0)) return false;
  out.source = desk.address;
  out.destination = desk.controlledStation;
  out.line = desk.line;
  out.station = desk.station;
  out.end = desk.stationEnd;
  out.route = route;
  out.action = action;
  return true;
}
}
