#include "signals.h"

namespace rail {
void BlockSignals::poll(const BlockRequest& a, const BlockRequest& b, Millis now) {
  bool left = a.allows(now), right = b.allows(now);
  bool conflict = a.direction.current(now) && b.direction.current(now);
  uint8_t desired = conflict || left == right || !release_ || failed_ ? 0 : (left ? 1 : 2);
  if (!initialized_ || failed_ || (active_ && desired != active_)) {
    bool first = relays_.setRelay(1,false);
    bool second = relays_.setRelay(2,false);
    if (!first || !second) failed_ = true;
    initialized_ = true;
    active_ = 0;
    breaking_ = true;
    stopped_ = now;
    return;
  }
  if (breaking_ && elapsed(now,stopped_,release_)) breaking_ = false;
  if (!breaking_ && !active_ && desired) {
    if (relays_.setRelay(desired,true)) active_ = desired;
    else {
      failed_ = true;
      relays_.setRelay(desired,false);
    }
  }
}

Bitmap orient(const Bitmap& input, uint8_t turns, bool mirror) {
  Bitmap output;
  if (turns > 3) return output;
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      if (!(input.rows[y] & (128 >> x))) continue;
      int col = mirror ? 7-x : x, row = y;
      for (int i = 0; i < turns; ++i) {
        int next = 7-row;
        row = col;
        col = next;
      }
      output.rows[row] |= 128 >> col;
    }
  }
  return output;
}

namespace {
// Bit 7 is left. Tracks 1–3 retain the original matrix glyphs.
constexpr uint8_t glyphs[][8] = {
  {2,7,2,0,0,64,224,64},
  {24,56,24,24,24,24,24,60},
  {60,102,6,12,24,48,96,126},
  {60,102,6,28,6,6,102,60},
  {12,28,60,108,204,254,12,12},
  {126,96,96,124,6,6,102,60},
  {28,48,96,124,102,102,102,60},
  {126,6,12,24,48,48,48,48},
  {60,102,102,60,102,102,102,60},
  {60,102,102,102,62,6,12,56}
};
}

void MainSignal::halt() {
  bool yellowOff = relays_.setRelay(yellow_,false);
  bool greenOff = relays_.setRelay(green_,false);
  bool dark = matrix_.display(Bitmap{});
  if (!yellowOff || !greenOff || !dark) failed_ = true;
  aspect_ = Aspect::HALT;
  track_ = 0;
  initialized_ = true;
}

// Only retain an already displayed entry track. This cannot initiate a clearance.
void MainSignal::retainTrack(uint8_t track, Permission grant, Millis now) {
  if (failed_ || side() != SignalSide::ENTRY || !track || track != track_ ||
      aspect_ == Aspect::SHUNTING || !grant.current(now)) return halt();
  if (aspect_ == Aspect::HALT) return;
  bool yellowOff = relays_.setRelay(yellow_,false);
  bool greenOff = relays_.setRelay(green_,false);
  aspect_ = Aspect::HALT;
  if (!yellowOff || !greenOff) {
    failed_ = true;
    halt();
  }
}

void MainSignal::poll(Aspect requested, uint8_t track, Permission grant, Millis now) {
  if (!initialized_) halt();
  if (failed_ || !grant.current(now) || !track || track > 9 || rotation_ > 3 ||
      requested == Aspect::HALT || requested > Aspect::SHUNTING) {
    if (failed_ || aspect_ != Aspect::HALT || track_) halt();
    return;
  }
  bool change = aspect_ != requested || track != track_;
  if (change) {
    if (aspect_ != Aspect::HALT) halt();
    if (failed_) return;
    since_ = now;
  }
  bool crosses = requested == Aspect::SHUNTING && ((now-since_)/1000u % 2);
  if (!change && crosses == crosses_) return;
  Bitmap image;
  for (unsigned i = 0; i < 8; ++i) image.rows[i] = glyphs[crosses ? 0 : track][i];
  const auto turns = (rotation_ + (crosses ? 0 : textTurns)) % 4;
  if (!matrix_.display(orient(image,turns,mirror_)) ||
      (change && requested != Aspect::SHUNTING && !relays_.setRelay(green_,true)) ||
      (change && requested == Aspect::FREI_REDUCED && !relays_.setRelay(yellow_,true))) {
    failed_ = true;
    halt();
    return;
  }
  aspect_ = requested;
  track_ = track;
  crosses_ = crosses;
}
}
