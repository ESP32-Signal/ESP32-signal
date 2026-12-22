#pragma once
#include "types.h"

namespace rail {
constexpr Address broadcast = 255;
constexpr uint8_t protocolVersion = 3, maxPayload = 48;
constexpr uint8_t headerSize = 18, maxRaw = headerSize + maxPayload + 2;
constexpr uint8_t maxWire = 2 * maxRaw + 2;

enum class Message : uint8_t {
  HELLO = 1, HEARTBEAT, TOKEN, MODULE_STATUS, AXLE_COUNTER_STATUS, AXLE_EVENT,
  SECTION_STATUS, DIRECTION_REQUEST, DIRECTION_PREPARE, DIRECTION_ACK,
  DIRECTION_COMMIT, DIRECTION_STATUS, DIRECTION_CANCEL, ROUTE_REQUEST,
  ROUTE_STATUS, ROUTE_RELEASE, SIGNAL_COMMAND, SIGNAL_STATUS, POINT_STATUS, FAULT_STATUS,
  POINT_TOGGLE_REQUEST, POINT_LOCK_REQUEST, POINT_UNLOCK_REQUEST, SIGNAL_STOP_REQUEST,
  STATE_SNAPSHOT
};
struct Frame {
  Message type = Message::HEARTBEAT;
  Address source = 0, destination = broadcast, next = 0;
  uint32_t sequence = 0, boot = 0, turn = 0;
  uint8_t length = 0, payload[maxPayload] = {};
};
struct Packet {
  uint8_t size = 0, bytes[maxWire] = {};
};
inline void put16(uint8_t* p, uint16_t n) { p[0] = n; p[1] = n >> 8; }
inline uint16_t get16(const uint8_t* p) { return p[0] | (uint16_t(p[1]) << 8); }
inline void put32(uint8_t* p, uint32_t n) { put16(p,n); put16(p+2,n >> 16); }
inline uint32_t get32(const uint8_t* p) { return get16(p) | (uint32_t(get16(p+2)) << 16); }
inline bool newer(uint32_t n, uint32_t old) { return n != old && n-old < 0x80000000u; }

uint16_t crc16(const uint8_t* bytes, unsigned size);
bool encode(const Frame& frame, Packet& out);
enum class Decode : uint8_t { WAIT, READY, FORMAT, CRC };
class FrameDecoder {
  uint8_t raw_[maxRaw] = {}, used_ = 0;
  bool open_ = false, escape_ = false;
  Decode finish(Frame& out) const;
 public:
  Decode feed(uint8_t byte, Frame& out);
  void reset() { open_ = escape_ = false; used_ = 0; }
};
}
