#include "panel.h"

namespace rail {
namespace {
using K = Key;
using A = PanelAction;
using C = CommandResult;
bool pressed(const uint32_t* input, unsigned pin) {
  return input[(pin-1)/32] & (uint32_t(1) << ((pin-1)%32));
}
}

Chord PanelKeys::scan(const PanelPlan& plan, const uint32_t* input, Millis now, bool enabled) {
  Chord result;
  if (!started_) {
    started_ = true;
    released_ = now;
  }
  unsigned count = 0, rawCount = 0;
  uint8_t a = 0, b = 0;
  stuck_ = false;
  for (unsigned i = 0; i < plan.buttons; ++i) {
    auto& k = keys_[i];
    bool raw = pressed(input,plan.button[i].input);
    rawCount += raw;
    if (raw && !enabled && plan.button[i].key < K::StQT) blocked_ = true;
    if (k.raw != raw) {
      k.raw = raw;
      k.changed = now;
    }
    if (raw != k.stable && elapsed(now,k.changed,plan.debounce)) {
      k.stable = raw;
      k.since = now;
    }
    if (k.stable) {
      if (!count++) a = i+1;
      else b = i+1;
      if (elapsed(now,k.since,plan.stuck)) stuck_ = true;
    }
  }
  if (rawCount) released_ = now;
  if (count > 2 || rawCount > 2 || stuck_) blocked_ = true;
  if (!count && !rawCount && elapsed(now,released_,plan.debounce)) {
    blocked_ = test_ = false;
    first_ = second_ = 0;
    return result;
  }
  if (test_ && (!a || plan.button[a-1].key != K::LT || count != 1 || stuck_)) test_ = false;
  if (blocked_ || !count || rawCount != count) return result;
  const Button& key = plan.button[a-1];
  bool single = key.key == K::LT || key.key == K::StQT;
  if (!enabled && !single) {
    blocked_ = true;
    return result;
  }
  if (a != first_ || b != second_) {
    if (second_ || (first_ && first_ != a && first_ != b)) blocked_ = true;
    first_ = a;
    second_ = b;
    together_ = now;
    return result;
  }
  if (!elapsed(now,together_,plan.overlap) || (count == 1 && !single)) return result;
  blocked_ = true;
  if (!pressed(input,key.input) || (b && !pressed(input,plan.button[b-1].input))) return result;
  if (count == 2 && (single || plan.button[b-1].key >= K::StQT)) return result;
  test_ = key.key == K::LT;
  result.first = &key;
  if (b) result.second = &plan.button[b-1];
  return result;
}

PanelError ControlPanel::begin(uint32_t boot) {
  if (running_ || !boot) return PanelError::CONFIG;
  auto error = validatePanel(direction_.config(),station_,plan_);
  if (error != PanelError::OK) return error;
  boot_ = boot;
  generation_ = direction_.generation();
  direction_.stationReports(this);
  running_ = true;
  return PanelError::OK;
}

void ControlPanel::invalidate() {
  diag_.synced = false;
  pending_ = waiting_ = false;
  results_ = 0;
  state_ = PanelState{};
}

void ControlPanel::action(Chord keys, Millis now) {
  auto a = keys.first, b = keys.second;
  if (!a) return;
  if (!b) {
    if (a->key == K::StQT && alarm_) diag_.acknowledged = true;
    return;
  }
  if (!diag_.synced || diag_.ioFault() || diag_.testing || pending_ || cmd_.number == UINT32_MAX)
    return;
  A action = A::ROUTE;
  Id object = 0;
  if (b->key >= K::WGT) { auto t = a; a = b; b = t; }
  if (a->key == K::WGT && b->key == K::POINT) action = A::TOGGLE;
  else if (a->key == K::WSpT && b->key == K::POINT) action = A::LOCK;
  else if (a->key == K::WESpT && b->key == K::POINT) action = A::UNLOCK;
  else if (a->key == K::HaGT && b->key == K::SIGNAL) action = A::STOP;
  else if (a->key == K::RWT && b->key == K::LINE)
    action = station_.address == station_.ends[0] ? A::TO_B : A::TO_A;
  else if (a->key == K::FRT && (b->key == K::START || b->key == K::SHUNT)) {
    for (unsigned i = 0; i < plan_.paths; ++i)
      if (plan_.path[i].route == state_.route && plan_.path[i].start == b->input) object = state_.route;
    if (!object) return;
    action = A::CANCEL;
  } else {
    for (unsigned i = 0; i < plan_.paths; ++i) {
      const auto& p = plan_.path[i];
      if ((a->input == p.start && b->input == p.destination) ||
          (b->input == p.start && a->input == p.destination)) object = p.route;
    }
    if (!object) return;
  }
  if (waiting_ && action != A::STOP && action != A::CANCEL) return;
  cmd_.object = object ? object : b->object;
  cmd_.action = action;
  ++cmd_.number;
  cmd_.ticket = state_.ticket;
  cmd_.stationBoot = stationBoot_;
  issued_ = now;
  results_ = 0;
  pending_ = waiting_ = true;
}

bool ControlPanel::prepare(Frame& f, Millis now, uint32_t generation) {
  if (!pending_) return false;
  pending_ = false;
  if (generation != generation_ || !diag_.synced || diag_.ioFault() || diag_.testing ||
      diag_.stuck || elapsed(now,seen_,station_.freshness) ||
      elapsed(now,issued_,station_.freshness)) {
    waiting_ = false;
    return false;
  }
  return encodePanelCommand(direction_.config(),cmd_,f);
}

void ControlPanel::render(Millis now) {
  bool alarm = panelAlarm(state_,station_,diag_);
  if (!alarm || !alarm_) diag_.acknowledged = false;
  alarm_ = alarm;
  uint32_t output[maxBanks] = {};
  for (unsigned i = 0; i < plan_.lamps; ++i) {
    const auto& l = plan_.lamp[i];
    if (illuminated(l,station_,state_,diag_,(now/plan_.blink)%2 == 0))
      output[(l.output-1)/32] |= uint32_t(1) << ((l.output-1)%32);
  }
  diag_.outputs = 0;
  for (unsigned i = 0; i < plan_.outputs; ++i)
    if (!io_.writeBank(i,output[i])) diag_.outputs |= 1u << i;
}

bool ControlPanel::poll(BusManager& bus, BusPort& port, Millis now, Frame& other) {
  if (!running_) return false;
  uint32_t input[maxBanks] = {};
  diag_.inputs = 0;
  for (unsigned i = 0; i < plan_.inputs; ++i)
    if (!io_.readBank(i,input[i])) diag_.inputs |= 1u << i;
  if (diag_.ioFault() || (diag_.synced && elapsed(now,seen_,station_.freshness))) invalidate();
  auto keys = keys_.scan(plan_,input,now,diag_.synced && !diag_.ioFault());
  diag_.stuck = keys_.stuck();
  diag_.testing = keys_.testing();
  AxleSnapshot desk;
  desk.boot = boot_;
  bool pass = direction_.poll(bus,port,desk,false,now,other);
  if (generation_ != direction_.generation()) {
    generation_ = direction_.generation();
    invalidate();
  }
  if (pass && other.type == Message::STATE_SNAPSHOT &&
      other.source == direction_.config().controlledStation) {
    pass = false;
    PanelState next;
    if (diag_.ioFault() || !decodePanelState(direction_.config(),other,next)) invalidate();
    else {
      bool known = !next.route && next.signal[0] == Aspect::HALT && next.signal[1] == Aspect::HALT;
      for (unsigned i = 0; i < station_.routeCount; ++i) {
        const auto& route = station_.routes[i];
        if (route.id != next.route) continue;
        unsigned side = route.type == RouteType::ENTRY || route.type == RouteType::SHUNTING_ENTRY;
        Aspect expected = next.state == RouteState::CLEARED ? route.aspect : Aspect::HALT;
        known = next.signal[side] == expected && next.signal[1-side] == Aspect::HALT;
      }
      if (!known) invalidate();
      else {
        if (stationBoot_ != other.boot) invalidate();
        stationBoot_ = other.boot;
        seen_ = now;
        state_ = next;
        diag_.synced = true;
        if (waiting_ && next.recipient == direction_.config().address &&
            next.panelBoot == boot_ && next.number == cmd_.number) {
          results_ = next.results;
          waiting_ = !(results_ & (resultBit(C::REJECTED)|resultBit(C::DONE)|resultBit(C::FAILED)));
          issued_ = now;
        }
      }
    }
  }
  if (waiting_ && elapsed(now,issued_,station_.freshness*(station_.panelCount+1u))) invalidate();
  render(now);
  if (diag_.ioFault()) invalidate();
  action(keys,now);
  return pass;
}
}
