#pragma once
#include "types.h"

namespace rail {
struct Clock {
  virtual Millis now() const = 0;
  virtual ~Clock() = default;
};
enum class Sample : uint8_t { UNKNOWN, INACTIVE, ACTIVE, FAULT };
struct DigitalInput {
  virtual Sample read() const = 0;
  virtual ~DigitalInput() = default;
};
struct OccupancyDetector {
  virtual SectionState read() const = 0;
  virtual ~OccupancyDetector() = default;
};
struct RelayDriver {
  virtual bool setRelay(uint8_t number, bool energized) = 0;
  virtual ~RelayDriver() = default;
};
struct PointDriver {
  virtual bool command(uint8_t number, PointPosition target) = 0;
  virtual ~PointDriver() = default;
};
struct Bitmap { uint8_t rows[8] = {}; };
struct MatrixDriver {
  virtual bool display(const Bitmap& image) = 0;
  virtual ~MatrixDriver() = default;
};
struct Rs485Driver {
  virtual bool trySend(uint8_t byte) = 0;
  virtual bool tryReceive(uint8_t& byte) = 0;
  virtual ~Rs485Driver() = default;
};
}
