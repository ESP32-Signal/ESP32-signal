#pragma once
#include <stdint.h>
#include <string.h>

namespace diagnostics {

// Consume at most one line and 32 bytes per loop.
class Console {
  char line_[72] = {};
  unsigned used_ = 0;
  bool invalid_ = false, verbose_ = false;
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
    last_ = now;
    return true;
  }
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
inline void beginSerial() {
  Serial.begin(115200);
  Serial.println("event=boot firmware=" RAIL_FIRMWARE);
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

inline void help() {
  Serial.println("help status resetreason heap uptime gpio axle signals points routes bus log debug|off");
}

inline void metrics() {
  Serial.printf("uptime_ms=%lu heap_free=%lu heap_min=%lu\n", (unsigned long)millis(),
                (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap());
}

inline bool command(Console& console, const char* cmd, const char* arg, int count) {
  if (!strcmp(cmd,"log")) {
    if (count != 2 || !console.setLog(arg,millis())) Serial.println("usage: log debug|off");
    else Serial.println(console.verbose() ? "log=debug" : "log=off");
  } else if (!strcmp(cmd,"resetreason")) resetReason();
  else if (!strcmp(cmd,"heap") || !strcmp(cmd,"uptime")) metrics();
  else return false;
  return true;
}
}
#endif
