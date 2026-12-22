#pragma once
#ifdef ARDUINO
#include "bus.h"

namespace rail {
class EspBusPort final : public BusPort {
  bool ready_ = false;
 public:
  bool begin(const HardwareProfile& profile, uint32_t baud);
  bool receive(uint8_t& byte) override;
  bool transmit(const Packet& packet) override;
  bool busy() const override;
};
uint32_t nextBootId();
}
#endif
