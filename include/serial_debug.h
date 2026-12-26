#pragma once
#include <stdint.h>
#include <string.h>

namespace diagnostics {

// Keep the panel's two 32-bit input banks separate from console commands.
inline bool parseMasks(const char* line, uint32_t (&banks)[2]) {
  if (strlen(line) != 17 || line[8] != ' ') return false;
  uint32_t values[2] = {};
  for (unsigned i = 0; i < 17; ++i) {
    if (i == 8) continue;
    char c = line[i];
    unsigned digit;
    if (c >= '0' && c <= '9') digit = c-'0';
    else if (c >= 'a' && c <= 'f') digit = c-'a'+10;
    else if (c >= 'A' && c <= 'F') digit = c-'A'+10;
    else return false;
    values[i/9] = (values[i/9] << 4) | digit;
  }
  banks[0] = values[0];
  banks[1] = values[1];
  return true;
}

// Consume at most one line and 32 bytes per loop.
class Console {
  char line_[72] = {};
  unsigned used_ = 0;
  bool invalid_ = false, verbose_ = false, periodic_ = true;
  uint32_t last_ = 0;
 public:
  template<class Port, class Handler>
  void poll(Port& port, Handler handle) {
    for (unsigned i = 0; i < 32 && port.available(); ++i) {
      int c = port.read();
      if (c < 0) return;
      if (c == '\r' || c == '\n') {
        line_[used_] = 0;
        if (invalid_) port.println("error=invalid_line");
        else if (used_) handle(line_);
        used_ = 0;
        invalid_ = false;
        return;
      }
      // Never execute the prefix of a truncated command.
      if ((c < 32 && c != '\t') || c > 126 || used_ >= sizeof(line_)-1) invalid_ = true;
      else if (!invalid_) line_[used_++] = char(c);
    }
  }

  bool setLog(const char* level, uint32_t now) {
    if (!strcmp(level,"debug")) verbose_ = true;
    else if (!strcmp(level,"off")) verbose_ = false;
    else return false;
    periodic_ = verbose_;
    last_ = now;
    return true;
  }
  bool periodic() const { return periodic_; }
  bool verbose() const { return verbose_; }
  bool due(uint32_t now) {
    if (!verbose_ || now-last_ < 5000) return false;
    last_ = now;
    return true;
  }
};
}

#ifdef ARDUINO
#include <Arduino.h>
#include <esp_system.h>

namespace diagnostics {
inline void resetReason();
inline void beginSerial() {
  Serial.begin(115200);
  Serial.println("event=boot firmware=" RAIL_FIRMWARE);
  resetReason();
  Serial.println("gpio UART0 TX=1 RX=3 state=active");
}

inline void resetReason() {
  const auto reason = esp_reset_reason();
  const char* name = "unknown";
  switch (reason) {
    case ESP_RST_POWERON: name = "power_on"; break;
    case ESP_RST_EXT: name = "external"; break;
    case ESP_RST_SW: name = "software"; break;
    case ESP_RST_PANIC: name = "panic"; break;
    case ESP_RST_INT_WDT: name = "interrupt_watchdog"; break;
    case ESP_RST_TASK_WDT: name = "task_watchdog"; break;
    case ESP_RST_WDT: name = "watchdog"; break;
    case ESP_RST_DEEPSLEEP: name = "deep_sleep"; break;
    case ESP_RST_BROWNOUT: name = "brownout"; break;
    case ESP_RST_SDIO: name = "sdio"; break;
    default: break;
  }
  Serial.printf("event=reset reason=%s code=%d\n",name,int(reason));
}

inline void help(const char* commands) {
  Serial.printf("help status resetreason heap uptime log debug|off %s\n",commands);
}

inline void metrics() {
  Serial.printf("uptime_ms=%lu heap_free=%lu heap_min=%lu\n", (unsigned long)millis(),
                (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap());
}

using Handler = bool (*)(const char*);
inline void service(Console& console, const char* commands, Handler handle, Handler raw = nullptr) {
  console.poll(Serial,[&](char* text) {
    if (raw && raw(text)) return;
    char cmd[16] = {}, arg[16] = {}, extra[2] = {};
    int count = sscanf(text,"%15s %15s %1s",cmd,arg,extra);
    if (count <= 0) return;
    if (!strcmp(cmd,"log")) {
      if (count != 2 || !console.setLog(arg,millis())) Serial.println("usage: log debug|off");
      else Serial.println(console.verbose() ? "log=debug" : "log=off");
    } else if (count != 1) Serial.println("error=invalid_arguments");
    else if (!strcmp(cmd,"resetreason")) resetReason();
    else if (!strcmp(cmd,"heap") || !strcmp(cmd,"uptime")) metrics();
    else if (!strcmp(cmd,"help")) help(commands);
    else if (!handle(cmd)) Serial.println("Unknown command. Type help.");
  });
  if (Serial.availableForWrite() >= 80 && console.due(millis())) metrics();
}
}
#endif
