#pragma once
#include "bus.h"
#include <cassert>
#include <deque>
#include <vector>

namespace rail {
template<int N> struct TestWire {
  struct Port final : BusPort {
    TestWire* wire = nullptr;
    std::deque<uint8_t> bytes;
    bool receive(uint8_t& byte) override {
      if (bytes.empty()) return false;
      byte = bytes.front();
      bytes.pop_front();
      return true;
    }
    bool transmit(const Packet& p) override {
      if (wire->sender) { ++wire->collisions; return false; }
      wire->sender = this;
      wire->packet = p;
      wire->progress = 0;
      wire->offset = 0;
      FrameDecoder d;
      Frame f;
      Decode status = Decode::WAIT;
      for (int i = 0; i < p.size; ++i) status = d.feed(p.bytes[i],f);
      assert(status == Decode::READY);
      wire->history.push_back(f);
      if (wire->corrupt) wire->packet.bytes[3] ^= 0x40;
      return true;
    }
    bool busy() const override { return wire->sender == this; }
    void inject(const Packet& p) { bytes.insert(bytes.end(),p.bytes,p.bytes+p.size); }
  };
  static constexpr int count = N;
  Port ports[count];
  Port* sender = nullptr;
  Packet packet;
  unsigned offset = 0, progress = 0, collisions = 0;
  bool drop = false, corrupt = false, duplicate = false;
  int omit = -1;
  std::vector<Frame> history;
  TestWire() { for (auto& p : ports) p.wire = this; }
  void tick() {
    if (!sender) return;
    progress += 19200;
    while (progress >= 10000) {
      progress -= 10000;
      for (int i = 0; i < count; ++i) {
        Port& p = ports[i];
        if (&p != sender && !drop && omit != i) p.bytes.push_back(packet.bytes[offset]);
      }
      if (++offset == packet.size) {
        if (duplicate) for (auto& p : ports) if (&p != sender) p.inject(packet);
        sender = nullptr;
        drop = duplicate = corrupt = false;
        omit = -1;
        break;
      }
    }
  }
};
using Wire = TestWire<4>;
}
