#pragma once
#include "messages.h"

namespace rail {
// Atomic, bounded enqueue. The port owns direction control through the final stop bit.
struct BusPort {
  virtual bool receive(uint8_t& byte) = 0;
  virtual bool transmit(const Packet& packet) = 0;
  virtual bool busy() const = 0;
  virtual ~BusPort() = default;
};

// Polled at the instant of token use, so state reports cannot age in the queue.
struct BusPublisher {
  virtual bool prepare(Frame& out, Millis now, uint32_t generation) = 0;
  virtual ~BusPublisher() = default;
};

struct BusStats {
  uint32_t sent = 0, received = 0, crc = 0, malformed = 0, stale = 0;
  uint32_t gaps = 0, timeouts = 0, restarts = 0, recovered = 0, rejected = 0;
  uint32_t ioErrors = 0, duplicateTokens = 0, expired = 0;
};

class BusManager {
  struct Peer {
    uint32_t boot = 0, sequence = 0;
    Millis seen = 0;
    bool online = false;
  } peers_[maxPeers];
  Address ring_[maxPeers] = {};
  uint8_t size_ = 0, self_ = 0, expected_ = 0;
  Address signalPeer_ = 0;
  ModuleType role_ = ModuleType::BLOCK_POST;
  uint32_t boot_ = 0, sequence_ = 0, turn_ = 0, generation_ = 0;
  Millis guard_ = 0, slot_ = 0, freshness_ = 0, activity_ = 0, queuedAt_ = 0;
  Millis lastTurn_ = 0;
  bool lost_ = false;
  bool matchesChallenge(const Frame& f, Millis now) const;
  bool running_ = false, synchronized_ = false, transmitting_ = false;
  bool hello_ = true, pending_ = false, available_ = false, challenge_ = false;
  Frame outbound_, inbound_;
  FrameDecoder decoder_;
  BusStats stats_;
  int index(Address a) const;
  uint8_t successor(int i) const { return (i+1)%size_; }
  void invalidate();
  void accept(const Frame& f, Millis now);
  void send(BusPort& port, Millis now, bool recover, BusPublisher* publisher);
 public:
  bool begin(const Config& c, uint32_t boot, Millis now, uint32_t initialSequence = 0);
  void poll(BusPort& port, Millis now, BusPublisher* publisher = nullptr);
  bool queue(const Frame& f, Millis now);
  bool take(Frame& f, Millis now);
  bool online(Address address, Millis now) const;
  uint32_t generation() const { return generation_; }
  const BusStats& stats() const { return stats_; }
  Millis slot() const { return slot_; }
};
}
