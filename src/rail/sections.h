#pragma once
#include "section_frame.h"
#include "bus.h"
#include "hardware.h"

namespace rail {
enum class SectionFault : uint8_t {
  NONE, LINK, RESTART, SENSOR, INCONSISTENT, NEGATIVE, OVERFLOW, TOPOLOGY, REMOTE
};

struct SectionView {
  SectionState state = SectionState::UNKNOWN;
  int32_t balance = 0;
  SectionFault fault = SectionFault::NONE;
};

struct ResetRecord {
  Id line = 0, section = 0, operatorId = 0;
  Address owner = 0;
  Millis time = 0;
  AxleSnapshot local, remote;
  SectionView before;
};
struct ResetLog {
  virtual bool append(const ResetRecord& record) = 0;
  virtual ~ResetLog() = default;
};

class SectionManager final : public BusPublisher {
  struct PointSample {
    Id id = 0;
    Millis seen = 0;
    SectionState state = SectionState::UNKNOWN;
  } points_[maxPoints];
  struct Boundary {
    Section config;
    AxleSnapshot remote;
    Millis seen = 0;
    uint32_t sequence = 0, history = 1;
    int32_t balance = 0;
    SectionFault fault = SectionFault::NONE;
    SectionState reported = SectionState::UNKNOWN;
    bool current = false, initialized = false, confirmed = false;
  } boundaries_[2];
  Address address_ = 0;
  Id counter_ = 0, line_ = 0;
  AxleSnapshot local_;
  unsigned count_ = 0, cursor_ = 0;
  Millis freshness_ = 0, sampled_ = 0;
  uint32_t generation_ = 0;
  void interrupt(Boundary& b, SectionFault fault);
  void apply(Boundary& b, const AxleSnapshot& old, const AxleSnapshot& next, Inbound in);
  bool ready(const Boundary& b, Millis now) const;
  SectionView view(const Boundary& b, Millis now) const;
 public:
  bool begin(const Config& config, Mode mode, uint32_t generation);
  void update(const AxleSnapshot& local, uint32_t generation, Millis now);
  void receive(const Frame& f, Millis now);
  bool prepare(Frame& f, Millis now, uint32_t generation) override;
  // Returns true only for messages to be handled by another subsystem.
  bool poll(BusManager& bus, BusPort& port, const AxleSnapshot& local, Millis now, Frame& other);
  bool samplePoint(Id section, const OccupancyDetector& detector, Millis now);
  SectionView view(Id section, Millis now) const;
  bool resetAfterInspection(Id section, Id operatorId, bool inspectedEmpty,
                            Millis now, ResetLog& log);
};
}
