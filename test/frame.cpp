#include "frame.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace rail;
int main() {
  assert(crc16(reinterpret_cast<const uint8_t*>("123456789"),9) == 0x29b1);
  Frame f, result;
  Packet p;
  FrameDecoder d;
  auto receive = [&]() {
    Decode status = Decode::WAIT;
    for (int i = 0; i < p.size; ++i) {
      Decode step = d.feed(p.bytes[i],result);
      if (step != Decode::WAIT) status = step;
    }
    return status;
  };
  assert(!encode(f,p));
  f.source = 1; f.next = 2; f.boot = 0x01020304; f.sequence = 0x7e7d; f.turn = UINT32_MAX;
  for (unsigned type = 1; type <= unsigned(Message::STATE_SNAPSHOT); ++type) {
    f.type = Message(type);
    for (unsigned n = 0; n <= maxPayload; ++n) {
      f.length = n;
      memset(f.payload,n%2 ? 0x7e : 0x7d,n);
      assert(encode(f,p) && p.size <= maxWire && receive() == Decode::READY);
      assert(result.type == f.type && result.sequence == f.sequence && result.boot == f.boot);
      assert(result.turn == f.turn && result.length == n && !memcmp(f.payload,result.payload,n));
    }
  }
  p.bytes[3] ^= 4;
  assert(receive() == Decode::CRC);
  p.bytes[3] ^= 4;
  d.feed(0x7e,result);
  d.feed(0x7d,result);
  assert(d.feed(0x7e,result) == Decode::FORMAT);
  for (int i = 0; i < maxRaw; ++i) d.feed(0,result);
  assert(d.feed(0,result) == Decode::FORMAT && receive() == Decode::READY);
  f.length = maxPayload+1;
  assert(!encode(f,p));
  assert(newer(0,UINT32_MAX) && !newer(UINT32_MAX,0) && !newer(10,10));
  puts("frame ok");
}
