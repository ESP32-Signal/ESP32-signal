#pragma once
#include "panel.h"
#include <initializer_list>
#include <string.h>

namespace rail {
// Fill a fresh, statically allocated plan. Bank 2 starts at channel 33.
inline void examplePanel(PanelPlan& p) {
  using K = Key;
  using F = Field;
  using C = Color;
  strcpy(p.name,"Bahnhof A");
  p.inputs = p.outputs = 2;
  p.debounce = 10;
  p.overlap = 20;
  p.stuck = 2000;
  auto add = [&](K key, Id id) {
    auto i = p.buttons++;
    p.button[i] = {uint8_t(i+1),key,id};
  };
  add(K::START,2); add(K::LINE,9); add(K::DESTINATION,1); add(K::POINT,1);
  add(K::WGT,0); add(K::WSpT,0); add(K::WESpT,0); add(K::HaGT,0);
  add(K::SIGNAL,1); add(K::FRT,0); add(K::RWT,0); add(K::LT,0); add(K::StQT,0);
  add(K::SHUNT,1); add(K::DESTINATION,4); add(K::SIGNAL,2);
  p.button[p.buttons++] = {33,K::WGT,0};
  p.path[p.paths++] = {1,2,2};
  p.path[p.paths++] = {1,3,1};
  p.path[p.paths++] = {14,15,4};
  p.lamp[p.lamps++] = {1,F::SIGNAL,1,C::GREEN};
  p.lamp[p.lamps++] = {2,F::SIGNAL,1,C::WHITE};
  p.lamp[p.lamps++] = {3,F::SIGNAL,2,C::GREEN};
  p.lamp[p.lamps++] = {4,F::LOCKED,1,C::YELLOW};
  p.lamp[p.lamps++] = {5,F::LINK,0,C::YELLOW};
  p.lamp[p.lamps++] = {6,F::BUZZER,0,C::WHITE};
  p.lamp[p.lamps++] = {7,F::LAMP_TEST,0,C::WHITE};
  p.lamp[p.lamps++] = {33,F::STRAIGHT,1,C::WHITE};
  add(K::SHUNT,2); add(K::DESTINATION,3);
  p.path[p.paths++] = {18,19,3};
  auto lamp = [&](F field, Id id, C color) {
    uint8_t output = uint8_t(p.lamps+26);
    p.lamp[p.lamps++] = {output,field,id,color};
  };
  lamp(F::DIVERGING,1,C::WHITE);
  for (auto field : {F::STRAIGHT,F::DIVERGING}) {
    lamp(field,1,C::RED);
    lamp(field,1,C::YELLOW);
  }
  for (Id id : {1,2}) {
    lamp(F::SIGNAL,id,C::RED);
    lamp(F::SIGNAL,id,C::YELLOW);
    lamp(F::SIGNAL_FAULT,id,C::YELLOW);
  }
  lamp(F::SIGNAL,2,C::WHITE);
  for (Id section : {1,12}) {
    lamp(F::SECTION,section,C::WHITE);
    lamp(F::SECTION,section,C::RED);
    lamp(F::SECTION,section,C::YELLOW);
  }
  lamp(F::TO_A,9,C::WHITE);
  lamp(F::TO_B,9,C::WHITE);
  lamp(F::BLOCK,9,C::RED);
  lamp(F::BLOCK,9,C::YELLOW);
  lamp(F::FAULT,0,C::YELLOW);
  lamp(F::STUCK,0,C::YELLOW);
  lamp(F::IO_FAULT,0,C::YELLOW);
}
}
