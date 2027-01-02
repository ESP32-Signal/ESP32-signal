#pragma once
#include "hardware.h"
#include "rail_config.h"

namespace rail {
struct MemoryStore final : ConfigStore {
  Config stored;
  bool present = false;
  bool load(Config& out) override {
    if (!present) return false;
    out = stored;
    return true;
  }
  bool save(const Config& config) override {
    stored = config;
    present = true;
    return true;
  }
};
struct Input final : DigitalInput {
  Sample value = Sample::UNKNOWN;
  Sample read() const override { return value; }
};
struct Detector final : OccupancyDetector {
  SectionState value = SectionState::UNKNOWN;
  SectionState read() const override { return value; }
};
struct Simulation final : Clock, RelayDriver, PointDriver, MatrixDriver, Rs485Driver {
  Millis time = 0;
  bool relay[8] = {};
  PointPosition requested[3] = {};
  Bitmap image;
  Simulation* peer = nullptr;
  bool pending = false;
  uint8_t incoming = 0;

  Millis now() const override { return time; }
  bool setRelay(uint8_t n, bool on) override {
    if (!n || n > 8) return false;
    relay[n-1] = on;
    return true;
  }
  bool command(uint8_t n, PointPosition target) override {
    if (!n || n > 3 || (target != PointPosition::STRAIGHT &&
                        target != PointPosition::DIVERGING)) return false;
    requested[n-1] = target;
    return true;
  }
  bool display(const Bitmap& value) override {
    image = value;
    return true;
  }
  bool trySend(uint8_t byte) override {
    if (!peer || peer->pending || pending) return false;
    peer->incoming = byte;
    peer->pending = true;
    return true;
  }
  bool tryReceive(uint8_t& byte) override {
    if (!pending) return false;
    byte = incoming;
    pending = false;
    return true;
  }
};
}
