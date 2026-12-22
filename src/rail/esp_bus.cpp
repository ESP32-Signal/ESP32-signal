#ifdef ARDUINO
#include "esp_bus.h"
#include <Preferences.h>
#include <driver/uart.h>

namespace rail {
namespace {
constexpr uart_port_t port = UART_NUM_2;
}
uint32_t nextBootId() {
  Preferences store;
  if (!store.begin("rail-bus",false)) return 0;
  uint32_t prior = store.isKey("boot") ? store.getUInt("boot",UINT32_MAX) : 0;
  uint32_t next = prior+1;
  bool ok = next && store.putUInt("boot",next) == sizeof(next) && store.getUInt("boot",0) == next;
  store.end();
  return ok ? next : 0;
}

bool EspBusPort::begin(const HardwareProfile& h, uint32_t baud) {
  if (ready_ || h.mode != Mode::DEVICE || baud < 1200 || baud > 1000000 ||
      !usablePin(h.rx,Startup::UNSET) || !usablePin(h.tx,Startup::INACTIVE) ||
      !usablePin(h.enable,Startup::INACTIVE) || h.enable.active != Level::HIGH_ACTIVE ||
      h.rx.active != Level::HIGH_ACTIVE || h.tx.active != Level::HIGH_ACTIVE ||
      h.rx.gpio == h.tx.gpio || h.rx.gpio == h.enable.gpio || h.tx.gpio == h.enable.gpio)
    return false;
  uart_config_t cfg = {};
  cfg.baud_rate = baud;
  cfg.data_bits = UART_DATA_8_BITS;
  cfg.parity = UART_PARITY_DISABLE;
  cfg.stop_bits = UART_STOP_BITS_1;
  cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  cfg.source_clk = UART_SCLK_APB;
  if (uart_driver_install(port,1024,512,0,nullptr,0) != ESP_OK) return false;
  ready_ = uart_param_config(port,&cfg) == ESP_OK &&
           uart_set_pin(port,h.tx.gpio,h.rx.gpio,h.enable.gpio,UART_PIN_NO_CHANGE) == ESP_OK &&
           uart_set_mode(port,UART_MODE_RS485_HALF_DUPLEX) == ESP_OK &&
           uart_set_rx_timeout(port,2) == ESP_OK;
  if (!ready_) uart_driver_delete(port);
  return ready_;
}

bool EspBusPort::receive(uint8_t& byte) {
  return ready_ && uart_read_bytes(port,&byte,1,0) == 1;
}

bool EspBusPort::busy() const {
  return !ready_ || uart_wait_tx_done(port,0) != ESP_OK;
}

bool EspBusPort::transmit(const Packet& p) {
  return p.size && p.size <= maxWire && !busy() && uart_write_bytes(port,p.bytes,p.size) == p.size;
}
}
#endif
