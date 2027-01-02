#include "network.h"

int main() {
  Line line;
  line.expect(Dir::NEUTRAL,0);
  assert(!line.nodes[2].request(ab) && !line.nodes[0].request(ba));
  assert(line.nodes[0].request(ab));
  line.run(11000);
  line.expect(ab,1);
  line.move(0);
  line.move(1);
  line.expect(ab,1);
  assert(line.nodes[4].request(ba));
  line.run(2000);
  line.expect(Dir::DRAIN_A_TO_B,1);
  assert(line.nodes[2].allowsContinuation(ab,line.now));
  line.move(2);
  line.claims[0] = true;
  line.move(3);
  line.run(1800);
  line.expect(Dir::DRAIN_A_TO_B,1);
  line.claims[0] = false;
  line.run(11000);
  line.expect(ba,2);
  assert(line.nodes[0].request(ab));
  line.run(11000);
  line.expect(ab,3);
  line.start(2,2);
  line.run(3000);
  assert(!line.nodes[0].allowsDeparture(ab,line.now));
  Line simultaneous;
  assert(simultaneous.nodes[0].request(ab) && simultaneous.nodes[4].request(ba));
  simultaneous.run(3000);
  simultaneous.expect(Dir::NEUTRAL,0);
  simultaneous.nodes[0].cancel();
  simultaneous.run(11000);
  simultaneous.expect(ba,1);
  assert(!simultaneous.nodes[4].allowsDeparture(ba,simultaneous.now+2400));
  simultaneous.axle[2].partial = true;
  simultaneous.nodes[0].request(ab);
  simultaneous.run(3000);
  for (auto& m : simultaneous.nodes) assert(!m.allowsDeparture(ab,simultaneous.now));

  Line cancel;
  cancel.claims[1] = true;
  cancel.nodes[4].request(ba);
  cancel.run(2000);
  cancel.expect(Dir::CHANGE_PENDING,0);
  cancel.nodes[4].cancel();
  cancel.run(2000);
  cancel.expect(Dir::FAULT,0);

  for (auto phase : {Message::DIRECTION_PREPARE, Message::DIRECTION_ACK,
                     Message::DIRECTION_COMMIT, Message::DIRECTION_STATUS}) {
    Line interrupted;
    interrupted.nodes[0].request(ab);
    bool hit = false;
    for (int t = 0; t < 11000; ++t) {
      interrupted.run(1);
      const auto& f = interrupted.wire.history.back();
      if (!interrupted.wire.sender || f.type != phase ||
          (phase == Message::DIRECTION_STATUS && !get32(f.payload+6))) continue;
      interrupted.wire.drop = true;
      hit = true;
      break;
    }
    assert(hit);
    interrupted.run(4000);
    for (auto& m : interrupted.nodes) {
      assert(m.state() == Dir::FAULT);
      assert(!m.allowsDeparture(ab,interrupted.now));
    }
  }

  Line timeout;
  timeout.nodes[0].request(ab);
  timeout.run(11000);
  timeout.expect(ab,1);
  // Regular heartbeats cannot substitute for application status.
  for (int t = 0; t < 3000; ++t) {
    ++timeout.now;
    timeout.wire.tick();
    for (int i = 0; i < 5; ++i) {
      Frame f;
      if (i == 4) {
        timeout.bus[i].poll(timeout.wire.ports[i],timeout.now);
        timeout.bus[i].take(f,timeout.now);
      } else timeout.nodes[i].poll(timeout.bus[i],timeout.wire.ports[i],timeout.axle[i],
                                   false,timeout.now,f);
    }
  }
  assert(timeout.nodes[0].state() == Dir::FAULT);
  Network<6> desk;
  OperatorRequest r;
  r.line = 9;
  r.station = 10;
  r.end = 1;
  r.action = OperatorAction::REQUEST_A_TO_B;
  r.source = 6;
  r.destination = 1;
  Frame message;
  assert(packRequest(r,message) && desk.bus[5].queue(message,desk.now));
  desk.run(15000);
  desk.expect(ab,1);
  puts("direction ok");
}
