#pragma once
#include "rail_config.h"

namespace rail {
template<class Port>
void reportBusPins(Port& out, const HardwareProfile& h, bool enabled) {
  out.printf("gpio RS485 RX=%d TX=%d DE_RE=%d state=%s\n",
             h.rx.gpio,h.tx.gpio,h.enable.gpio,enabled ? "active" : "disabled");
}

template<class Port>
void reportBenchPins(Port& out, const HardwareProfile& h, bool relayReady,
                     bool inputsReady, bool matrixReady) {
  const char* const station[] = {"exit_red_green","exit_yellow","entry_red_green",
                                "entry_yellow","point_1","point_2","point_3","reserve"};
  const char* const block[] = {"signal_A","signal_B"};
  for (unsigned i = 0; i < (h.dualSignal ? 8u : 2u); ++i) {
    const char* state = i >= 4 ? "reserved" : relayReady ? "active" : "disabled";
    out.printf("gpio K%u=%d function=%s state=%s\n",i+1,h.relay[i].gpio,
               h.dualSignal ? station[i] : block[i],state);
  }
  for (unsigned i = 0; i < (h.dualSignal ? 2u : 1u); ++i) {
    const auto* pins = i ? h.entryAxle : h.axle;
    const bool high = pins[0].active == Level::HIGH_ACTIVE;
    out.printf("gpio AZ%u A=%d B=%d active=%s pull=external_up_4k7 state=%s\n",i+1,
               pins[0].gpio,pins[1].gpio,high ? "high" : "low",
               inputsReady ? "active" : "disabled");
  }
  if (h.dualSignal) {
    out.printf("gpio MAX7219 DIN=%d CLK=%d CS=%d state=%s\n",
               h.data.gpio,h.clock.gpio,h.select.gpio,matrixReady ? "active" : "disabled");
    out.printf("gpio MCP23017 SDA=%d SCL=%d state=reserved\n",h.sda.gpio,h.scl.gpio);
  }
  reportBusPins(out,h,false);
}
}
