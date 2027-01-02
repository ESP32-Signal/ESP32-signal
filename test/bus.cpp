#include "wire.h"
#include <cstdio>

using namespace rail;
struct Rig {
  Wire wire;
  BusManager nodes[4];
  Config cfg[4];
  bool active[4] = {true,true,true,true};
  std::vector<Frame> delivered[4];
  Millis now = UINT32_MAX-200;
  Rig() {
    for (int i = 0; i < 4; ++i) {
      Config& c = cfg[i];
      c.address = i+1;
      c.role = ModuleType(i);
      if (i == 1) c.adjacent[0].neighbor = 3;
      if (i == 2) c.adjacent[0].neighbor = 2;
      c.freshness = 600;
      c.peerCount = 4;
      for (int j = 0; j < 4; ++j) c.peers[j] = j+1;
      assert(nodes[i].begin(c,1,now,UINT32_MAX-2));
    }
  }
  void run(unsigned duration) {
    while (duration--) {
      ++now;
      wire.tick();
      for (int i = 0; i < 4; ++i) {
        if (!active[i]) { wire.ports[i].bytes.clear(); continue; }
        nodes[i].poll(wire.ports[i],now);
        Frame f;
        if (nodes[i].take(f,now)) delivered[i].push_back(f);
      }
    }
  }
  void idle() {
    for (unsigned i = 0; i < 100 && wire.sender; ++i) run(1);
    assert(!wire.sender);
  }
  void stable() {
    run(1200);
    assert(!wire.collisions);
    for (int i = 0; i < 4; ++i) if (active[i])
      for (int j = 0; j < 4; ++j) assert(nodes[i].online(j+1,now) == active[j]);
  }
};

void ring() {
  Rig r;
  r.stable();
  assert(r.wire.history.size() > 40);
  for (unsigned i = 0; i < r.wire.history.size(); ++i) {
    auto& f = r.wire.history[i];
    assert(f.source == i%4+1 && f.turn == i+1);
    assert(i == 0 ? f.type == Message::TOKEN : f.type != Message::TOKEN);
  }
  for (auto& n : r.nodes) assert(!n.stats().gaps && !n.stats().stale);
  r.idle();
  r.wire.duplicate = true;
  r.run(100);
  unsigned duplicates = 0;
  for (auto& n : r.nodes) duplicates += n.stats().duplicateTokens;
  assert(duplicates == 3);
  r.idle();
  r.wire.corrupt = true;
  r.stable();
  unsigned crc = 0;
  for (auto& n : r.nodes) crc += n.stats().crc;
  assert(crc == 3);
  r.idle();
  r.wire.drop = true;
  r.stable();
  unsigned recovery = 0;
  for (auto& n : r.nodes) recovery += n.stats().recovered;
  assert(recovery >= 3);
  r.idle();
  r.active[0] = false;
  r.stable();
  assert(r.nodes[2].stats().timeouts);
  r.active[0] = true;
  assert(r.nodes[0].begin(r.cfg[0],2,r.now));
  r.stable();
  assert(r.nodes[2].stats().restarts);
  r.idle();
  Packet replay;
  assert(encode(r.wire.history[1],replay));
  auto stale = r.nodes[2].stats().stale;
  r.wire.ports[2].inject(replay);
  r.run(1);
  assert(r.nodes[2].stats().stale == stale+1);
}

void requests() {
  Rig r;
  r.stable();
  Config& station = r.cfg[2];
  station.line = 10; station.station = 20; station.stationEnd = 30;
  station.routeCount = 1; station.routes[0].id = 50;
  OperatorRequest request{4,3,10,20,30,50,OperatorAction::REQUEST_ROUTE};
  Frame f;
  assert(packRequest(request,f));
  assert(r.nodes[3].queue(f,r.now) && !r.nodes[3].queue(f,r.now));
  r.run(250);
  assert(r.delivered[2].size() == 1 && r.delivered[1].empty());
  auto received = r.delivered[2].front();
  OperatorRequest parsed;
  assert(unpackRequest(received,station,4,parsed) && parsed.route == 50);
  assert(!unpackRequest(received,station,1,parsed));
  received.payload[16] = uint8_t(OperatorAction::RELEASE_ROUTE);
  assert(!unpackRequest(received,station,4,parsed));
  r.idle();
  Packet old;
  assert(encode(r.delivered[2].front(),old));
  r.wire.ports[2].inject(old);
  r.run(200);
  assert(r.delivered[2].size() == 1);
  Frame status;
  status.type = Message::POINT_STATUS;
  status.length = 3;
  status.payload[0] = 1;
  assert(r.nodes[2].queue(status,r.now));
  r.run(250);
  for (int i : {0,1,3}) assert(r.delivered[i].size() == 1);
}

void signalLifetime() {
  Rig r;
  r.stable();
  Frame signal;
  signal.type = Message::SIGNAL_COMMAND;
  signal.length = 18;
  signal.destination = 2;
  put16(signal.payload+8,1);
  put32(signal.payload+10,1);
  put16(signal.payload+14,500);
  signal.payload[16] = uint8_t(Aspect::FREI);
  signal.payload[17] = 3;
  assert(!r.nodes[3].queue(signal,r.now));
  assert(r.nodes[2].queue(signal,r.now));
  r.run(200);
  assert(r.delivered[1].size() == 1);
  auto remaining = get16(r.delivered[1].back().payload+14);
  assert(remaining && remaining < 500);
  put16(signal.payload+14,1);
  assert(r.nodes[2].queue(signal,r.now));
  r.run(200);
  assert(r.nodes[2].stats().expired && r.delivered[1].size() == 1);
  // A queued grant must not survive a missing token.
  r.idle();
  for (int attempt = 0; attempt < 4 && r.wire.history.back().source != 3; ++attempt) {
    r.run(6); r.idle();
  }
  assert(r.wire.history.back().source == 3);
  put16(signal.payload+14,500);
  assert(r.nodes[2].queue(signal,r.now));
  r.wire.drop = true;
  r.stable();
  assert(r.delivered[1].size() == 1);
}

void faults() {
  for (int missing = 0; missing < 4; ++missing) {
    Rig r;
    r.stable();
    r.idle();
    r.wire.omit = missing;
    r.stable();
    r.idle();
    r.active[missing] = false;
    r.stable();
    r.active[missing] = true;
    assert(r.nodes[missing].begin(r.cfg[missing],2,r.now));
    r.stable();
  }
  Rig cold;
  cold.active[0] = false;
  cold.stable();
  Rig r;
  r.stable();
  r.idle();
  for (int attempt = 0; attempt < 4 && r.wire.history.back().source != 2; ++attempt) {
    r.run(6); r.idle();
  }
  assert(r.wire.history.back().source == 2);
  // A structurally correct, in-order signal command echoes an old station sequence.
  auto last = r.wire.history.back();
  Frame command;
  command.type = Message::SIGNAL_COMMAND;
  command.source = last.next;
  command.destination = last.source;
  command.next = command.source%4+1;
  command.boot = 1;
  command.turn = last.turn+1;
  for (const auto& f : r.wire.history)
    if (f.source == command.source) command.sequence = f.sequence+1;
  command.length = 18;
  put32(command.payload,1);
  put32(command.payload+4,last.sequence-1);
  put16(command.payload+8,1);
  put32(command.payload+10,1);
  put16(command.payload+14,100);
  command.payload[16] = uint8_t(Aspect::FREI);
  command.payload[17] = 2;
  Packet p;
  assert(encode(command,p));
  int id = last.source-1;
  auto generation = r.nodes[id].generation();
  r.wire.ports[id].inject(p);
  r.run(1);
  assert(r.delivered[id].empty() && r.nodes[id].stats().rejected == 1);
  assert(r.nodes[id].generation() != generation);
  BusManager invalid;
  auto cfg = r.cfg[0];
  assert(!invalid.begin(cfg,0,0));
  cfg.peers[2] = cfg.peers[0];
  assert(!invalid.begin(cfg,1,0));
}

void tokenConflict() {
  Rig r;
  r.stable();
  r.idle();
  Frame previous = r.wire.history.back();
  Frame conflict = previous;
  conflict.type = Message::TOKEN;
  conflict.length = 0;
  ++conflict.turn;
  ++conflict.sequence;
  Packet packet;
  assert(encode(conflict,packet));
  int id = previous.next-1;
  auto before = r.nodes[id].stats().duplicateTokens;
  r.wire.ports[id].inject(packet);
  r.run(1);
  assert(r.nodes[id].stats().duplicateTokens == before+1);
  r.stable();
  assert(r.wire.history[previous.turn].source == previous.next);
}

int main() {
  tokenConflict();
  signalLifetime();
  faults();
  ring();
  requests();
  puts("bus ok");
}
