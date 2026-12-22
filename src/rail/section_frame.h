#pragma once
#include "messages.h"

namespace rail {
struct BoundaryReport {
  Id line = 0, counter = 0;
  Section section;
  AxleSnapshot axle;
  uint32_t history = 0;
  SectionState state = SectionState::UNKNOWN;
  int32_t balance = 0;
  uint32_t peerBoot = 0, peerEvent = 0;
};

bool encodeBoundary(const BoundaryReport& report, Address sender, Frame& out);
bool decodeBoundary(const Frame& frame, BoundaryReport& report);
}
