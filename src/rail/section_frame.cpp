#include "section_frame.h"

namespace rail {
namespace {
void put64(uint8_t* p, uint64_t value) {
  put32(p,value);
  put32(p+4,value >> 32);
}
uint64_t get64(const uint8_t* p) { return get32(p) | (uint64_t(get32(p+4)) << 32); }
}

bool encodeBoundary(const BoundaryReport& r, Address sender, Frame& out) {
  out = Frame{};
  const auto& s = r.section;
  bool owner = sender == s.owner;
  if (!sender || sender == broadcast || sender == s.neighbor ||
      (!owner && s.owner != s.neighbor) || s.type > SectionType::SHUNTING_SECTION ||
      s.localIn == Inbound::UNSET || s.localIn > Inbound::TOWARD_B ||
      s.remoteIn == Inbound::UNSET || s.remoteIn > Inbound::TOWARD_B || !r.axle.boot) return false;
  out.source = sender;
  out.boot = r.axle.boot;
  out.type = owner ? Message::SECTION_STATUS : Message::AXLE_COUNTER_STATUS;
  out.length = owner ? 48 : 35;
  auto p = out.payload;
  put16(p,r.counter);
  put32(p+2,r.axle.event);
  put64(p+6,r.axle.towardA);
  put64(p+14,r.axle.towardB);
  p[22] = r.axle.valid | (r.axle.partial << 1);
  put16(p+23,r.line);
  put16(p+25,s.id);
  p[27] = s.neighbor;
  p[28] = uint8_t(s.type) | ((s.localIn == Inbound::TOWARD_B) << 1) |
          ((s.remoteIn == Inbound::TOWARD_B) << 2);
  put16(p+29,s.neighborCounter);
  put32(p+31,r.history);
  if (owner) {
    p[35] = uint8_t(r.state);
    put32(p+36,uint32_t(r.balance));
    put32(p+40,r.peerBoot);
    put32(p+44,r.peerEvent);
  }
  return validMessage(out);
}

bool decodeBoundary(const Frame& f, BoundaryReport& r) {
  r = BoundaryReport{};
  if ((f.type != Message::SECTION_STATUS && f.type != Message::AXLE_COUNTER_STATUS) ||
      !f.boot || !f.source || f.source == broadcast || !validMessage(f)) return false;
  auto p = f.payload;
  r.counter = get16(p);
  r.axle.boot = f.boot;
  r.axle.event = get32(p+2);
  r.axle.towardA = get64(p+6);
  r.axle.towardB = get64(p+14);
  r.axle.valid = p[22] & 1;
  r.axle.partial = p[22] & 2;
  r.line = get16(p+23);
  r.section.id = get16(p+25);
  r.section.neighbor = p[27];
  r.section.type = SectionType(p[28] & 1);
  r.section.localIn = p[28] & 2 ? Inbound::TOWARD_B : Inbound::TOWARD_A;
  r.section.remoteIn = p[28] & 4 ? Inbound::TOWARD_B : Inbound::TOWARD_A;
  r.section.neighborCounter = get16(p+29);
  r.history = get32(p+31);
  r.section.owner = r.section.neighbor;
  if (f.type == Message::SECTION_STATUS) {
    r.section.owner = f.source;
    r.state = SectionState(p[35]);
    uint32_t value = get32(p+36);
    r.balance = value <= INT32_MAX ? int32_t(value) : -1-int32_t(~value);
    r.peerBoot = get32(p+40);
    r.peerEvent = get32(p+44);
  }
  return true;
}
}
