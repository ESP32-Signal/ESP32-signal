#include "serial_debug.h"
#include <cassert>
#include <string>
#include <cstdio>

struct Port {
  std::string input;
  unsigned errors = 0;
  bool available() const { return !input.empty(); }
  int read() {
    int c = input.front();
    input.erase(0,1);
    return c;
  }
  void println(const char*) { ++errors; }
};

int main() {
  diagnostics::Console console;
  Port port;
  std::string seen;
  auto poll = [&]() { console.poll(port,[&](char* line) { seen += line; seen += '|'; }); };
  port.input = "sta";
  poll();
  assert(seen.empty());
  port.input = "tus\r\nhelp\n";
  while (port.available()) poll();
  assert(seen == "status|help|");
  port.input = "clear a" + std::string(80,' ') + "\n";
  port.input += std::string("rad a\0\n",7) + "heap\r";
  auto size = port.input.size();
  poll();
  assert(port.input.size() == size-32);
  while (port.available()) poll();
  assert(port.errors == 2 && seen == "status|help|heap|");
  assert(!console.due(5000) && !console.setLog("invalid",0));
  assert(console.setLog("debug",UINT32_MAX-99));
  assert(!console.due(4899) && console.due(4900) && !console.due(4901));
  assert(console.setLog("off",5000) && !console.due(10000));
  puts("console ok");
}
