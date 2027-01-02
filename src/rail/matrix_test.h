#pragma once
#include "signals.h"

namespace rail {
class MatrixTest {
  MatrixDriver& entry_;
  MatrixDriver& exit_;
  Millis started_ = 0;
  Millis lastWrite_ = 0;
  unsigned phase_ = 0;

  void show(unsigned phase) {
    phase_ = phase;
    Bitmap entry{}, exit{};
    if (phase == 1) {
      constexpr uint8_t e[] = {0x7e,0x40,0x40,0x7c,0x40,0x40,0x7e,0};
      constexpr uint8_t a[] = {0x3c,0x42,0x42,0x7e,0x42,0x42,0x42,0};
      for (unsigned row = 0; row < 8; ++row) {
        entry.rows[row] = e[row];
        exit.rows[row] = a[row];
      }
      entry = orient(entry,textTurns,false);
      exit = orient(exit,textTurns,false);
    } else if (phase) {
      for (unsigned row = 0; row < 8; ++row)
        entry.rows[row] = exit.rows[row] = (row + phase) % 2 ? 0x55 : 0xaa;
    }
    entry_.display(entry);
    exit_.display(exit);
  }

 public:
  static constexpr Millis refreshMs = 10;
  MatrixTest(MatrixDriver& entry, MatrixDriver& exit) : entry_(entry), exit_(exit) {}
  bool active() const { return phase_ != 0; }
  void start(Millis now) {
    started_ = lastWrite_ = now;
    show(1);
  }
  void stop() { show(0); }
  void poll(Millis now) {
    if (!active()) return;
    const Millis elapsed = now - started_;
    const unsigned next = elapsed < 2000 ? 1 : elapsed < 3000 ? 2 : elapsed < 4000 ? 3 : 0;
    // Repeat unchanged frames so a scope can trigger throughout the test.
    if (next != phase_ || now - lastWrite_ >= refreshMs) {
      lastWrite_ = now;
      show(next);
    }
  }
};
}
