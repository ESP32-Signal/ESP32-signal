#include "frame.h"
#include <string.h>

namespace rail {
namespace {
constexpr uint8_t flag = 0x7e, escapeByte = 0x7d;
bool valid(const Frame& f) {
  return f.type >= Message::HELLO && f.type <= Message::STATE_SNAPSHOT &&
         f.source && f.source != broadcast && f.destination && f.destination != f.source &&
         f.next && f.next != broadcast && f.next != f.source && f.boot && f.length <= maxPayload;
}
}

uint16_t crc16(const uint8_t* bytes, unsigned size) {
  uint16_t crc = 0xffff;
  for (unsigned i = 0; i < size; ++i) {
    crc ^= uint16_t(bytes[i]) << 8;
    for (int bit = 0; bit < 8; ++bit)
      crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
  }
  return crc;
}

bool encode(const Frame& f, Packet& out) {
  out.size = 0;
  if (!valid(f)) return false;
  uint8_t raw[maxRaw] = {protocolVersion,uint8_t(f.type),f.source,f.destination,f.next,f.length};
  put32(raw+6,f.sequence);
  put32(raw+10,f.boot);
  put32(raw+14,f.turn);
  memcpy(raw+headerSize,f.payload,f.length);
  unsigned end = headerSize + f.length;
  put16(raw+end,crc16(raw,end));
  out.bytes[out.size++] = flag;
  for (unsigned i = 0; i < end+2; ++i) {
    uint8_t b = raw[i];
    if (b == flag || b == escapeByte) {
      out.bytes[out.size++] = escapeByte;
      b ^= 0x20;
    }
    out.bytes[out.size++] = b;
  }
  out.bytes[out.size++] = flag;
  return true;
}

Decode FrameDecoder::finish(Frame& out) const {
  if (escape_ || used_ < headerSize+2 || raw_[5]+headerSize+2 != used_) return Decode::FORMAT;
  if (crc16(raw_,used_-2) != get16(raw_+used_-2)) return Decode::CRC;
  if (raw_[0] != protocolVersion) return Decode::FORMAT;
  Frame f;
  f.type = Message(raw_[1]);
  f.source = raw_[2];
  f.destination = raw_[3];
  f.next = raw_[4];
  f.length = raw_[5];
  f.sequence = get32(raw_+6);
  f.boot = get32(raw_+10);
  f.turn = get32(raw_+14);
  if (!valid(f)) return Decode::FORMAT;
  memcpy(f.payload,raw_+headerSize,f.length);
  out = f;
  return Decode::READY;
}

Decode FrameDecoder::feed(uint8_t b, Frame& out) {
  if (b == flag) {
    Decode result = open_ && (used_ || escape_) ? finish(out) : Decode::WAIT;
    reset();
    open_ = true;
    return result;
  }
  if (!open_) return Decode::WAIT;
  if (escape_) {
    b ^= 0x20;
    if (b != flag && b != escapeByte) { reset(); return Decode::FORMAT; }
    escape_ = false;
  } else if (b == escapeByte) {
    escape_ = true;
    return Decode::WAIT;
  }
  if (used_ == maxRaw) { reset(); return Decode::FORMAT; }
  raw_[used_++] = b;
  return Decode::WAIT;
}
}
