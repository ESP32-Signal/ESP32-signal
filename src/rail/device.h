#pragma once
#include "hardware.h"
#include "rail_config.h"

namespace rail {
struct Gpio {
  virtual void input(int pin, bool pullup) = 0;
  virtual bool read(int pin) const = 0;
  virtual void output(int pin, bool high) = 0;
  virtual void write(int pin, bool high) = 0;
  virtual ~Gpio() = default;
};

class ContactInput final : public DigitalInput {
  Gpio& io_;
  Pin pin_;
  bool ready_ = false;
 public:
  ContactInput(Gpio& io, Pin pin) : io_(io), pin_(pin) {}
  bool begin(bool pullup);
  Sample read() const override;
};

class RelayBank final : public RelayDriver {
  Gpio& io_;
  HardwareProfile profile_;
  bool ready_[8] = {};
 public:
  RelayBank(Gpio& io, const HardwareProfile& profile) : io_(io), profile_(profile) {}
  bool beginSignals();
  bool beginDrive(uint8_t number, bool energized, bool isolated);
  bool setRelay(uint8_t number, bool energized) override;
};

class Max7219 final : public MatrixDriver {
  Gpio& io_;
  HardwareProfile profile_;
  bool ready_ = false;
  SignalSide side_;
  void send(uint8_t reg, uint8_t value);
 public:
  Max7219(Gpio& io, const HardwareProfile& profile, SignalSide side = SignalSide::EXIT)
      : io_(io), profile_(profile), side_(side) {}
  bool begin();
  bool display(const Bitmap& image) override;
};
}
