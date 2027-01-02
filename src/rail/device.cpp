#include "device.h"

namespace rail {
namespace {
bool high(const Pin& pin, bool active) { return active == (pin.active == Level::HIGH_ACTIVE); }
}

bool ContactInput::begin(bool internalPull) {
  ready_ = usablePin(pin_, Startup::UNSET) && !(internalPull && pin_.gpio >= 34);
  const Pull idle = pin_.active == Level::HIGH_ACTIVE ? Pull::DOWN : Pull::UP;
  if (ready_) io_.input(pin_.gpio, internalPull ? idle : Pull::NONE);
  return ready_;
}

Sample ContactInput::read() const {
  if (!ready_) return Sample::UNKNOWN;
  return io_.read(pin_.gpio) == high(pin_,true) ? Sample::ACTIVE : Sample::INACTIVE;
}

bool RelayBank::beginSignals() {
  const Pin* pins = profile_.relay;
  if (profile_.mode != Mode::DEVICE) return false;
  constexpr int count = 2;
  for (int i = 0; i < count; ++i) {
    if (!usablePin(pins[i], Startup::INACTIVE)) return false;
    for (int j = 0; j < i; ++j)
      if (pins[i].gpio == pins[j].gpio) return false;
  }
  for (int i = count - 1; i >= 0; --i) {
    io_.output(pins[i].gpio,high(pins[i],false));
    ready_[i] = true;
  }
  return true;
}

bool RelayBank::beginDrive(uint8_t n, bool energized, bool isolated) {
  if (!isolated || n < 1 || n > 3 || !ready_[0] || ready_[n+3]) return false;
  const Pin& p = profile_.relay[n+3];
  if (!usablePin(p,Startup::ISOLATED)) return false;
  for (int i = 0; i < 8; ++i)
    if (ready_[i] && profile_.relay[i].gpio == p.gpio) return false;
  io_.output(p.gpio,high(p,energized));
  ready_[n+3] = true;
  return true;
}

// Only for the disconnected bench. Leave unused outputs untouched at boot.
bool RelayBank::prepareBenchRelay(unsigned n) {
  if (ready(n)) return true;
  if (!profile_.dualMatrix || !ready(1) || n < 3 || n > 8) return false;
  if (n >= 5 && n <= 7) return beginDrive(n-4,false,true);
  const Pin& reserve = profile_.relay[n-1];
  if (!usablePin(reserve,Startup::INACTIVE)) return false;
  for (unsigned i = 0; i < 8; ++i)
    if (i != n-1 && profile_.relay[i].gpio == reserve.gpio) return false;
  io_.output(reserve.gpio,high(reserve,false));
  ready_[n-1] = true;
  return true;
}

bool RelayBank::setRelay(uint8_t n, bool energized) {
  if (!n || n > 8 || !ready_[n-1]) return false;
  const Pin& p = profile_.relay[n-1];
  io_.write(p.gpio,high(p,energized));
  return true;
}

void Max7219::send(uint8_t reg, uint8_t value) {
  uint16_t word = (uint16_t(reg) << 8) | value;
  io_.write(profile_.select.gpio,false);
  // Shift the far module first. Register zero leaves the other module unchanged.
  uint32_t frame = word;
  if (profile_.dualMatrix && ((side_ == SignalSide::ENTRY) != profile_.entryFirst))
    frame <<= 16;
  for (uint32_t bit = profile_.dualMatrix ? 0x80000000u : 0x8000u; bit; bit >>= 1) {
    io_.write(profile_.data.gpio,frame & bit);
    io_.write(profile_.clock.gpio,true);
    io_.write(profile_.clock.gpio,false);
  }
  io_.write(profile_.select.gpio,true);
  io_.write(profile_.select.gpio,false);
}

bool Max7219::begin() {
  const auto& h = profile_;
  if (side_ == SignalSide::ENTRY && !h.dualMatrix) return false;
  if (h.entryBrightness > 15 || h.mode != Mode::DEVICE || h.brightness > 15 || h.data.gpio == h.select.gpio ||
      h.clock.gpio == h.select.gpio || h.clock.gpio == h.data.gpio) return false;
  const Pin* pins[] = {&h.select,&h.clock,&h.data};
  for (auto p : pins)
    if (!usablePin(*p,Startup::INACTIVE) || p->active != Level::HIGH_ACTIVE) return false;
  for (auto p : pins) io_.output(p->gpio,false);
  send(12,0);
  send(15,0);
  send(9,0);
  send(11,7);
  send(10,side_ == SignalSide::ENTRY ? h.entryBrightness : h.brightness);
  ready_ = true;
  display(Bitmap{});
  send(12,1);
  return true;
}

bool Max7219::display(const Bitmap& image) {
  if (!ready_) return false;
  for (uint8_t row = 0; row < 8; ++row) send(row+1,image.rows[row]);
  return true;
}
}
