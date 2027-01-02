#include "rs485_test.h"
#include "axle.h"
#include "device.h"
#include "matrix_test.h"
#include "dispatcher.h"
#include "point.h"
#include "profiles.h"
#include "gpio_report.h"
#include <string>
#include "signals.h"
#include "simulation.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace rail;
constexpr Sample on = Sample::ACTIVE, off = Sample::INACTIVE;
struct Passage {
  Millis now = UINT32_MAX-20;
  AxleCounter counter{12,5,100};
  void sample(int zone) { counter.poll(zone&1 ? on : off, zone&2 ? on : off, now); }
  void step(int zone) { ++now; sample(zone); now += 5; sample(zone); }
  void run(std::initializer_list<int> zones) { for (int zone : zones) step(zone); }
};

void axleTests() {
  Passage p;
  const auto& s = p.counter.snapshot();
  assert(!s.valid);
  p.step(0);
  assert(s.valid && !s.partial);
  p.sample(1);
  assert(s.partial);
  ++p.now; p.sample(0);
  p.run({1,3,2});
  assert(s.partial && !s.event);
  p.step(0);
  assert(!s.partial && s.event == 1 && s.towardB == 1);
  p.run({0,0,2,3,1,0,1,3,2,0});
  assert(s.towardA == 1 && s.towardB == 2 && s.event == 3);
  p.run({1,3,2,3,1,0,2,3,2,0});
  assert(s.valid && !s.partial && s.event == 3);
  p.run({1,3,1,3,2,0});
  assert(s.event == 4 && s.towardB == 3);
  p.step(1);
  p.now += 100; p.sample(1);
  assert(p.counter.fault() == AxleFault::TIMEOUT && !s.valid);
  p.step(0);
  assert(!s.valid && s.partial);
  Passage missing;
  missing.run({0,1,0});
  assert(missing.counter.fault() == AxleFault::INCOMPLETE);
  Passage jump, simultaneous, reboot, invalid;
  jump.run({0,1,2});
  simultaneous.run({0,3});
  reboot.run({1,0});
  invalid.counter.poll(Sample::UNKNOWN,off,1);
  assert(jump.counter.fault() == AxleFault::SEQUENCE);
  assert(simultaneous.counter.fault() == AxleFault::SEQUENCE);
  assert(reboot.counter.fault() == AxleFault::START_OCCUPIED);
  Passage duringStartup;
  duringStartup.sample(0);
  ++duringStartup.now;
  duringStartup.sample(2);
  duringStartup.run({0,1,3,2,0});
  assert(duringStartup.counter.fault() == AxleFault::START_OCCUPIED);
  assert(!duringStartup.counter.snapshot().valid && !duringStartup.counter.snapshot().event);
  assert(invalid.counter.fault() == AxleFault::INVALID_INPUT);
}

struct Monitor : RelayDriver {
  bool block = false, first = false, second = false, failFirst = false;
  bool setRelay(uint8_t n, bool value) override {
    assert(n == 1 || n == 2);
    if (failFirst && n == 1 && value) return false;
    (n == 1 ? first : second) = value;
    assert(block ? !(first && second) : (!second || first));
    return true;
  }
};

void signalTests() {
  Monitor r;
  Simulation m;
  MainSignal signal(r,m,HardwareProfile{});
  Millis start = UINT32_MAX-500;
  Permission good{true,start,5000};
  Bitmap blank;
  signal.poll(Aspect::FREI,1,{},start);
  assert(!r.first && !r.second);
  signal.poll(Aspect::FREI,1,good,start);
  assert(r.first && !r.second && m.image.rows[3] == 0xff);
  signal.poll(Aspect::FREI_REDUCED,2,good,start);
  assert(r.first && r.second && m.image.rows[2] == 0xe3);
  signal.poll(Aspect::SHUNTING,3,good,start);
  assert(!r.first && !r.second);
  Bitmap number = m.image;
  signal.poll(Aspect::SHUNTING,3,good,start+999);
  assert(!memcmp(&number,&m.image,8));
  signal.poll(Aspect::SHUNTING,3,good,start+1000);
  const uint8_t expected[] = {2,7,2,0,0,64,224,64};
  assert(!memcmp(expected,m.image.rows,8));
  signal.poll(Aspect::SHUNTING,3,good,start+2000);
  assert(!memcmp(&number,&m.image,8));
  signal.poll(Aspect::SHUNTING,3,good,start+5000);
  assert(signal.aspect() == Aspect::HALT && !memcmp(&blank,&m.image,8));
  signal.poll(Aspect::FREI,10,good,start);
  assert(!r.first);
  r.failFirst = true;
  signal.poll(Aspect::FREI_REDUCED,2,good,start);
  assert(signal.failed() && !r.second && !memcmp(&blank,&m.image,8));
  Bitmap corner;
  corner.rows[0] = 128;
  assert(orient(corner,1,false).rows[0] == 1);
  assert(orient(corner,2,true).rows[7] == 128);

  Monitor b;
  b.block = true;
  BlockSignals block(b,10);
  BlockRequest yes{good,good,false,SectionState::FREE}, no;
  block.poll(yes,no,start);
  assert(!block.active());
  block.poll(yes,no,start+10);
  assert(block.active() == 1);
  block.poll(no,yes,start+11);
  assert(!block.active());
  block.poll(no,yes,start+21);
  assert(block.active() == 2);
  block.poll(yes,yes,start+22);
  assert(!block.active());
  BlockRequest claimed{good,good,true,SectionState::FREE};
  block.poll(claimed,no,start+40);
  assert(!block.active());
  block.poll(yes,claimed,start+41);
  assert(!block.active());
  BlockRequest occupied{good,good,false,SectionState::OCCUPIED};
  block.poll(occupied,no,start+42);
  assert(!block.active());
  block.poll(yes,no,start+50);
  block.poll(yes,no,start+5000);
  assert(!b.first && !b.second);
}

void pointTests() {
  using P = PointPosition;
  Input s,d,f;
  DigitalDetector detector(f);
  assert(detector.read() == SectionState::UNKNOWN);
  f.value = Sample::FAULT;
  assert(detector.read() == SectionState::FAULT);
  Simulation sim;
  RelayPointDriver driver(sim);
  PointController point(3,driver,s,d,detector,100);
  Interlock clear{false,false,false}, locked{true,false,false};
  s.value = on; d.value = off;
  for (auto v : {off,Sample::UNKNOWN,Sample::FAULT}) {
    f.value = v;
    assert(!point.request(P::DIVERGING,1,clear));
  }
  f.value = on;
  assert(!point.request(P::DIVERGING,1,locked));
  assert(!point.request(P::DIVERGING,1,{false,true,false}));
  assert(!point.request(P::DIVERGING,1,{false,false,true}));
  assert(point.request(P::DIVERGING,1,clear) && sim.relay[6]);
  s.value = off;
  point.poll(2,clear);
  assert(point.position() == P::MOVING && !point.request(P::STRAIGHT,3,clear));
  d.value = on;
  point.poll(5,clear);
  f.value = off;
  point.poll(6,locked);
  assert(point.position() == P::DIVERGING);
  d.value = off;
  point.poll(7,locked);
  assert(point.fault() == PointFault::LOST_POSITION && sim.relay[6]);
  PointController timeout(1,sim,s,d,detector,100), bad(2,sim,s,d,detector,100);
  s.value = f.value = on;
  assert(timeout.request(P::DIVERGING,UINT32_MAX-30,clear));
  timeout.poll(69,clear);
  assert(timeout.fault() == PointFault::TIMEOUT);
  d.value = on;
  bad.poll(0,clear);
  assert(bad.fault() == PointFault::CONTACTS);
}

struct Pins final : Gpio {
  bool configured[40] = {}, level[40] = {};
  unsigned words = 0;
  uint32_t shift = 0;
  uint8_t registers[16] = {}, far[16] = {};
  Pull pulls[40] = {};
  void input(int pin, Pull pull) override {
    configured[pin] = true;
    pulls[pin] = pull;
    level[pin] = pull == Pull::UP;
  }
  bool read(int pin) const override { return level[pin]; }
  void output(int pin, bool high) override { configured[pin] = true; level[pin] = high; }
  void write(int pin, bool high) override {
    assert(configured[pin]);
    level[pin] = high;
    if (pin == 15 && high) shift = (shift << 1) | level[2];
    if (pin == 16 && high) {
      if (shift >> 24) far[shift >> 24] = shift >> 16;
      registers[(shift >> 8) & 255] = shift & 255;
      ++words;
    }
  }
};

void deviceTests() {
  Pins io;
  auto h = stationX8();
  const int relays[] = {32,33,25,26,27,14,12,13};
  for (int i = 0; i < 8; ++i) assert(h.relay[i].gpio == relays[i]);
  RelayBank bank(io,h);
  assert(bank.beginSignals() && !io.level[32] && !io.level[33]);
  assert(!bank.setRelay(5,true) && !bank.beginDrive(1,true,false));
  assert(!io.level[25] && !io.level[26] && !io.configured[27]);
  assert(bank.beginDrive(1,true,true) && io.level[27]);
  Pins benchPins;
  RelayBank bench(benchPins,h);
  assert(!bench.prepareBenchRelay(5) && bench.beginSignals());
  assert(!bench.prepareBenchRelay(0) && !bench.prepareBenchRelay(9));
  for (unsigned n = 1; n <= 8; ++n) {
    int gpio = relays[n-1];
    if (n > 2) assert(!benchPins.configured[gpio]);
    assert(bench.prepareBenchRelay(n) && !benchPins.level[gpio]);
    assert(bench.setRelay(n,true) && benchPins.level[gpio]);
    assert(bench.setRelay(n,false) && !benchPins.level[gpio]);
    assert(bench.prepareBenchRelay(n));
  }
  Pins inputs;
  for (const auto& pin : h.axle) {
    ContactInput contact(inputs,pin);
    if (pin.gpio >= 34) assert(!contact.begin(true));
    assert(contact.begin() && contact.read() == off);
    assert(inputs.configured[pin.gpio] && inputs.pulls[pin.gpio] == Pull::NONE);
    inputs.level[pin.gpio] = true;
    assert(contact.read() == on);
  }
  Max7219 matrix(io,h);
  assert(matrix.begin() && io.words == 14 && io.registers[10] == 4 && io.registers[12] == 1);
  h.entryBrightness = 7;
  Max7219 entryMatrix(io,h,SignalSide::ENTRY);
  assert(entryMatrix.begin() && io.far[10] == 7 && io.registers[10] == 4);
  MatrixTest pattern(entryMatrix,matrix);
  pattern.start(UINT32_MAX-999);
  const unsigned initialWords = io.words;
  pattern.poll(UINT32_MAX-990);
  assert(io.words == initialWords);
  pattern.poll(UINT32_MAX-989);
  assert(io.words == initialWords + 16);
  pattern.poll(999);
  assert(pattern.active() && io.far[2] == 0x7f && io.registers[2] == 0x7e);
  for (unsigned phase = 0; phase < 2; ++phase) {
    pattern.poll(1000 + phase*1000);
    for (unsigned row = 0; row < 8; ++row) {
      const unsigned expected = (row + phase) % 2 ? 0x55 : 0xaa;
      assert(io.far[row+1] == expected && io.registers[row+1] == expected);
    }
  }
  pattern.poll(3000);
  assert(!pattern.active());
  for (int row = 1; row <= 8; ++row) assert(!io.far[row] && !io.registers[row]);
  const unsigned darkWords = io.words;
  pattern.poll(3999);
  assert(io.words == darkWords);
  pattern.start(4000);
  pattern.stop();
  assert(!pattern.active() && !io.far[1] && !io.registers[1]);
  Pins entryPins;
  RelayBank entryBank(entryPins,blockX2());
  assert(entryBank.beginSignals());
  MainSignal entry(entryBank,entryMatrix,h,SignalSide::ENTRY);
  entry.poll(Aspect::FREI_REDUCED,1,{true,0,100},0);
  assert(entryPins.level[16] && entryPins.level[17] && !io.level[32] && !io.level[33]);
  assert(io.far[6] == 0x82 && !io.registers[6]);
  entry.poll(Aspect::HALT,0,{},1);
  assert(!entryPins.level[16] && !entryPins.level[17] && !io.far[6]);
  MainSignal signal(bank,matrix,h);
  signal.poll(Aspect::FREI_REDUCED,1,{true,0,100},0);
  assert(io.level[32] && io.level[33] && io.registers[6] == 0x82);
  signal.poll(Aspect::FREI_REDUCED,1,{},1);
  assert(!io.level[32] && !io.level[33]);
  for (int row = 1; row <= 8; ++row) assert(!io.registers[row]);
  for (int pin : {4,5,18,19,21,22,25,26,39}) assert(!io.configured[pin]);

  auto block = blockX2();
  assert(block.relay[0].gpio == 16 && block.relay[1].gpio == 17);
  assert(block.axle[0].gpio == 32 && block.axle[1].gpio == 33);
  Pins other;
  ContactInput b(other,block.axle[1]);
  ContactInput first(other,block.axle[0]);
  assert(first.begin() && b.begin());
  assert(other.pulls[32] == Pull::NONE && other.pulls[33] == Pull::NONE);
  AxleCounter counter(1,5,2000);
  Millis now = 0;
  for (int zone : {0,1,3,2,0}) {
    other.level[32] = zone & 1;
    other.level[33] = zone & 2;
    counter.poll(first.read(),b.read(),now);
    counter.poll(first.read(),b.read(),now+6);
    now += 10;
  }
  assert(counter.snapshot().valid && counter.snapshot().towardB == 1);
  assert(counter.fault() == AxleFault::NONE);
  block.relay[1].active = Level::LOW_ACTIVE;
  RelayBank inverted(other,block);
  assert(inverted.beginSignals() && other.level[17]);
  for (unsigned n = 3; n <= 8; ++n) assert(!inverted.prepareBenchRelay(n));
  assert(inverted.setRelay(2,true) && !other.level[17]);
}

void deskTests() {
  Config desk;
  desk.role = ModuleType::DISPATCHER;
  desk.station = desk.stationEnd = desk.line = desk.hardware.id = 1;
  desk.hardware.mode = Mode::SIMULATION;
  desk.peerCount = desk.address = 3;
  desk.controlledStation = desk.ends[0] = desk.peers[0] = 1;
  desk.ends[1] = desk.peers[1] = 2;
  desk.peers[2] = 3;
  desk.freshness = 500;
  OperatorRequest out;
  using A = OperatorAction;
  constexpr Mode sim = Mode::SIMULATION;
  assert(makeRequest(desk,sim,A::REQUEST_ROUTE,7,out));
  assert(out.source == 3 && out.destination == 1 && out.route == 7);
  assert(!makeRequest(desk,sim,A::RELEASE_ROUTE,0,out) && !out.destination);
  assert(makeRequest(desk,sim,A::REQUEST_B_TO_A,0,out));
  assert(!makeRequest(desk,Mode::DEVICE,A::REQUEST_B_TO_A,0,out));
  desk.controlledStation = 3;
  assert(validate(desk,sim) == Error::TOPOLOGY);
}

struct BootLog {
  std::string text;
  template<class... Args>
  void printf(const char* format, Args... args) {
    char line[128];
    std::snprintf(line,sizeof(line),format,args...);
    text += line;
  }
  bool has(const char* part) const { return text.find(part) != std::string::npos; }
};

void gpioReportTests() {
  BootLog x2, x8, bus;
  reportBenchPins(x2,blockX2(),true,true,false);
  assert(x2.has("K1=16 function=signal_A") && x2.has("AZ1 A=32 B=33 active=high pull=external_up_4k7"));
  assert(!x2.has("AZ2") && !x2.has("K3=") && x2.has("RX=25 TX=26 DE_RE=27 state=disabled"));
  auto h = stationX8();
  reportBenchPins(x8,h,true,true,true);
  assert(x8.has("K3=25 function=reserve state=reserved") && x8.has("K4=26 function=reserve state=reserved"));
  assert(x8.has("K5=27 function=point_1 state=reserved") && !x8.has("AZ2"));
  assert(x8.has("AZ1 A=35 B=36 active=high pull=external_up_4k7"));
  assert(x8.has("DIN=2 CLK=15 CS=16") && x8.has("SDA=21 SCL=22 state=reserved"));
  h.rx.gpio = 39;
  reportBusPins(bus,h,true);
  assert(bus.has("RX=39 TX=17 DE_RE=19 state=active"));
}

void rs485Tests() {
  struct Port : BusPort {
    bool blocked = false, reject = false;
    unsigned writes = 0;
    bool receive(uint8_t&) override { return false; }
    bool busy() const override { return blocked; }
    bool transmit(const Packet& p) override {
      assert(!blocked && p.size == 1 && p.bytes[0] == 0x55);
      ++writes;
      return !reject;
    }
  } port;
  Rs485Test test;
  test.poll(port,0);
  assert(!port.writes);
  const Millis start = UINT32_MAX-10;
  test.start(start);
  for (Millis i = 0; i <= 10000; ++i) test.poll(port,start+i);
  assert(!test.active() && !test.failed() && port.writes == 5000 && test.sent() == 5000);
  port.blocked = true;
  test.start(10000);
  test.poll(port,10000);
  assert(test.active() && !test.sent());
  port.blocked = false;
  test.poll(port,10001);
  test.stop();
  test.poll(port,10005);
  assert(!test.active() && port.writes == 5001);
  port.reject = true;
  test.start(10006);
  test.poll(port,10006);
  assert(!test.active() && test.failed() && !test.sent());
}

int main() {
  rs485Tests();
  gpioReportTests();
  axleTests();
  signalTests();
  pointTests();
  deviceTests();
  deskTests();
  puts("local ok");
}
