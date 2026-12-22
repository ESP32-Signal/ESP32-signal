#pragma once
#include "sections.h"

namespace rail {
// The caller supplies all existing line claims, including cleared but unused routes.
class DirectionManager final : public BusPublisher {
  using D = DirectionState;
  struct Report {
    uint32_t transaction = 0, version = 0;
    D state = D::NEUTRAL, request = D::UNKNOWN;
    bool healthy = false, clear = false;
  };
  struct Peer {
    Address address = 0;
    Report report;
    Millis seen = 0, healthyAt = 0;
    bool known = false, prepared = false, ack = false, committed = false;
  } peers_[maxPeers];
  Config config_;
  SectionManager sections_;
  Report local_;
  D target_ = D::UNKNOWN;
  uint32_t generation_ = 0, boot_ = 0;
  Millis progress_ = 0, sampled_ = 0;
  bool running_ = false, negotiating_ = false, committing_ = false, ackPending_ = false;
  bool sectionTurn_ = false, statusDue_ = false, settled_ = false;
  bool awaitRemote_ = false, announce_ = false;
  Address dispatcher_ = 0;
  BusPublisher* stationReports_ = nullptr;
  bool panelTurn_ = false;
  bool coordinator() const { return config_.address == config_.ends[0]; }
  Peer* find(Address address);
  void fail();
  void receive(const Frame& f, Millis now);
  void advance(Millis now);
  bool unanimous(Millis now, bool clear) const;
  bool command(Frame& f);
  bool prepare(Frame& f, Millis now, uint32_t generation) override;
 public:
  bool begin(const Config& config, Mode mode, uint32_t generation, Address dispatcher = 0);
  bool request(D direction);
  void cancel();
  // Returns unrelated application frames to the caller.
  bool poll(BusManager& bus, BusPort& port, const AxleSnapshot& axle,
            bool lineClaim, Millis now, Frame& other);
  void stationReports(BusPublisher* reports) { stationReports_ = reports; }
  DirectionState requested() const { return target_ != D::UNKNOWN ? target_ : local_.request; }
  const Config& config() const { return config_; }
  Address dispatcher() const { return dispatcher_; }
  uint32_t generation() const { return generation_; }
  SectionManager& sections() { return sections_; }
  D state() const { return running_ ? local_.state : D::UNKNOWN; }
  uint32_t version() const { return local_.version; }
  bool allowsDeparture(D direction, Millis now) const;
  // For a previously granted, continuously claimed movement only.
  bool holdsClaim(DirectionState direction, uint32_t version, Millis now) const;
  bool allowsContinuation(D direction, Millis now) const;
};
}
