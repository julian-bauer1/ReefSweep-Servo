#include "control.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
namespace rs {
Config defaults() {
  Config c;
  const int32_t initial[N] = {0,   480, 1200, 0,  PulseMin, 1500, PulseMax, 0, 0,  0,
                              -60, 60,  30,   12, 2,    2,    0,    0, 0,  5,
                              0,   0,   0,    0,  -30,  30,   10,   6, 10, 10,
                              0,   0,   0,    0,  0,    0,    0,    0};
  memcpy(c.v, initial, sizeof(initial));
  return c;
}
static bool in(int x, int a, int b) { return x >= a && x <= b; }
bool Config::valid() const {
  if (!in(v[Schedule], 0, 1) || !in(v[Day], 0, 1439) ||
      !in(v[Night], 0, 1439) || v[Day] == v[Night] || !in(v[Selected], 0, 1) ||
      !in(v[Low], PulseMin, 1450) || !in(v[Center], 1100, 1900) ||
      !in(v[High], 1550, PulseMax) || v[Low] + 50 > v[Center] ||
      v[High] - 50 < v[Center])
    return false;
  for (int k = Reverse; k <= Detach; k++)
    if (!in(v[k], 0, 1))
      return false;
  for (int i = 0; i < 2; i++) {
    const auto p = profile(i);
    if (!in(p[Left], -90, 89) || !in(p[Right], p[Left] + 1, 90) ||
        !in(p[Speed], 2, 300) || !in(p[Accel], 1, 100) ||
        !in(p[WaitL], 0, 120) || !in(p[WaitR], 0, 120) || !in(p[Park], 0, i) ||
        !in(p[Target], -90, 90))
      return false;
    for (int j = Points; j < 14; j += 2) {
      if (!in(p[j + 1], 0, 120) || !in(p[j], -90, 90))
        return false;
      if (!p[j + 1])
        continue;
      if (!in(p[j], p[Left] + 1, p[Right] - 1))
        return false;
      for (int k = Points; k < j; k += 2)
        if (p[k + 1] && p[k] == p[j])
          return false;
    }
  }
  return true;
}
bool Config::parse(const char *s) {
  Config c;
  for (int i = 0; i < N; i++) {
    bool neg = *s == '-';
    if (neg)
      ++s;
    if (*s < '0' || *s > '9')
      return false;
    int num = 0;
    while (*s >= '0' && *s <= '9') {
      num = num * 10 + (*s++ - '0');
      if (num > 9999)
        return false;
    }
    if (*s++ != (i == N - 1 ? '\0' : ','))
      return false;
    c.v[i] = neg ? -num : num;
  }
  if (!c.valid())
    return false;
  *this = c;
  return true;
}
int Config::index(int t) const {
  if (!v[Schedule] || t < 0)
    return v[Selected];
  const int d = v[Day], n = v[Night];
  return (d < n ? (t >= d && t < n) : (t >= d || t < n)) ? 0 : 1;
}
// Adapted from ReefSweep servo_arduino.cpp. Envelope is enforced after trim.
int Config::pwm(float a) const {
  if (!isfinite(a) || fabsf(a) > 90)
    return -1;
  if (v[Reverse])
    a = -a;
  int us =
      lroundf(v[Center] + fabsf(a) / 90 * (v[a < 0 ? Low : High] - v[Center]));
  return in(us, PulseMin, PulseMax) ? us : -1;
}
uint32_t crc(const void *data, size_t size) {
  auto b = static_cast<const uint8_t *>(data);
  uint32_t n = ~0U;
  while (size--) {
    n ^= *b++;
    for (int i = 0; i < 8; i++)
      n = (n >> 1) ^ ((n & 1) ? 0xedb88320U : 0);
  }
  return ~n;
}
static constexpr uint32_t Magic = 0x52535301;
void Record::seal(uint32_t generation) {
  magic = Magic;
  seq = generation;
  check = crc(this, offsetof(Record, check));
}
bool Record::valid() const {
  return magic == Magic && check == crc(this, offsetof(Record, check)) &&
         config.valid();
}

void Control::begin(const Config &c, uint32_t now) {
  *this = Control();
  cfg = c.valid() ? c : defaults();
  active = cfg.index(-1);
  last = now;
  waitForTime = c.valid() && cfg.v[Restart] && cfg.v[Schedule];
  if (c.valid() && cfg.v[Restart] && !cfg.v[Schedule])
    start(now);
}
bool Control::accepts(const Config &c) const {
  return c.valid() && (mode == Off || memcmp(cfg.v + Low, c.v + Low,
                                             4 * sizeof(int32_t)) == 0);
}
void Control::apply(const Config &c, uint32_t now) {
  if (!accepts(c))
    return;
  waitForTime = waitForTime && c.v[Schedule] && c.v[Restart];
  int next = c.index(minute);
  bool changed = next != active || memcmp(cfg.profile(active), c.profile(next),
                                          14 * sizeof(int32_t));
  // Speed and acceleration changes must never reverse travel or cancel a stop.
  if (changed && next == active && (mode == Auto || suspended)) {
    const auto oldProfile = cfg.profile(active);
    const auto newProfile = c.profile(active);
    bool tuningOnly = true;
    for (int i = 0; i < 14; ++i)
      if (i != Speed && i != Accel && oldProfile[i] != newProfile[i])
        tuningOnly = false;
    if (tuningOnly) {
      plan.config.speed_deg_s = newProfile[Speed] / 10.f;
      plan.config.accel_deg_s2 = newProfile[Accel];
      for (int i = 0; i < plan.zones.count; ++i)
        plan.zones.speed_deg_s[i] = plan.config.speed_deg_s;
      changed = false;
    }
  }
  cfg = c;
  if (changed) {
    suspended = false;
    if (mode == Auto)
      start(now);
    if (mode == Off)
      active = next;
  }
}
// Shared by the controller and the app, including while the servo is off.
ReefZoneConfig Config::zones(int index) const {
  const auto p = profile(index);
  auto z = reef_zones_single(p[Speed] / 10.f);
  // Stable insertion keeps each duration with its angle, independent of UI
  // order.
  for (int i = Points; i < 14; i += 2)
    if (p[i + 1]) {
      int j = z.count - 1;
      while (j > 0 && z.boundary_deg[j - 1] > p[i]) {
        z.boundary_deg[j] = z.boundary_deg[j - 1];
        z.boundary_pause_ms[j] = z.boundary_pause_ms[j - 1];
        --j;
      }
      z.boundary_deg[j] = p[i];
      z.boundary_pause_ms[j] = p[i + 1] * 1000;
      z.speed_deg_s[z.count++] = p[Speed] / 10.f;
    }
  return z;
}
float Control::speed() const {
  if (mode == Manual || (mode == Auto && (parked || entering)))
    return velocity;
  return mode == Auto ? plan.velocity_deg_s : 0.f;
}
const char *Control::motion() const {
  if (mode == Manual || (mode == Auto && (parked || entering)))
    return x == target ? "STOPPED"
                       : (x < target ? "MOVING_RIGHT" : "MOVING_LEFT");
  return mode == Auto ? reef_motion_state_name(plan.state) : "STOPPED";
}
void Control::start(uint32_t now) {
  active = cfg.index(minute);
  mode = Auto;
  last = now;
  velocity = 0;
  suspended = false;
  const auto p = cfg.profile(active);
  parked = p[Park];
  target = p[Target];
  auto c = reef_motion_default_config();
  c.left_deg = p[Left];
  c.right_deg = p[Right];
  c.speed_deg_s = p[Speed] / 10.f;
  c.accel_deg_s2 = p[Accel];
  c.dwell_ms = p[WaitR] * 1000;
  auto z = cfg.zones(active);
  entering = !parked && (x < c.left_deg || x > c.right_deg);
  if (entering)
    target = x < c.left_deg ? c.left_deg : c.right_deg;
  if (!reef_motion_configure(&plan, &c) ||
      !reef_motion_set_zones_stopped(&plan, &z) ||
      !reef_motion_start(&plan, x, now))
    mode = Off;
}
void Control::unfreeze(uint32_t now) {
  if (!suspended || active != cfg.index(minute)) {
    start(now);
    return;
  }
  plan.previous_tick_ms = last = now;
  plan.hold_start_ms += now - frozen;
  plan.velocity_deg_s = velocity = 0;
  suspended = false;
  mode = Auto;
}
bool Control::action(const char *cmd, float arg, uint32_t now,
                     uint32_t feedSeconds) {
  if (!strcmp(cmd, "off")) {
    waitForTime = false;
    mode = Off;
    parked = suspended = false;
    active = cfg.index(minute);
    return true;
  }
  if (!strcmp(cmd, "start")) {
    waitForTime = false;
    if (mode == Paused)
      unfreeze(now);
    else if (mode != Auto)
      start(now);
    return true;
  }
  if (!strcmp(cmd, "pause") &&
      (mode == Auto || mode == Manual || mode == Feed)) {
    if (mode == Auto) {
      frozen = now;
      suspended = true;
    }
    mode = Paused;
    return true;
  }
  if (!strcmp(cmd, "manual") && isfinite(arg) && arg >= -90 && arg <= 90) {
    waitForTime = false;
    if (mode != Manual) {
      last = now;
      velocity = 0;
    }
    mode = Manual;
    target = arg;
    parked = suspended = false;
    return true;
  }
  if (!strcmp(cmd, "feed") && (mode == Auto || mode == Feed)) {
    if (mode == Feed)
      unfreeze(now);
    else {
      if (!feedSeconds || feedSeconds > 1800U)
        return false;
      feedMs = feedSeconds * 1000U;
      mode = Feed;
      feedAt = frozen = now;
      suspended = true;
    }
    return true;
  }
  return false;
}
void Control::move(float to, uint32_t elapsed) {
  float dt = fminf(elapsed, 100) / 1000.f;
  const auto p = cfg.profile(active);
  float a = p[Accel], d = to - x;
  if (d == 0) {
    velocity = 0;
    return;
  }
  float speed = mode == Manual ? 12.f : p[Speed] / 10.f;
  float desired = copysignf(fminf(speed, sqrtf(2 * a * fabsf(d))), d);
  if (velocity * d < 0)
    velocity = 0;
  velocity += fmaxf(-a * dt, fminf(desired - velocity, a * dt));
  if (fabsf(velocity * dt) >= fabsf(d)) {
    x = to;
    velocity = 0;
  } else
    x += velocity * dt;
}
void Control::tick(uint32_t now, int t) {
  uint32_t elapsed = now - last;
  last = now;
  if (t >= 0 && t < 1440)
    minute = t;
  if (waitForTime && minute >= 0) {
    waitForTime = false;
    start(now);
    elapsed = 0;
  }
  if (mode == Feed && now - feedAt >= feedMs) {
    unfreeze(now);
    elapsed = 0;
  }
  if (mode == Off) {
    active = cfg.index(minute);
    return;
  }
  if (mode == Manual) {
    move(target, elapsed);
    return;
  }
  if (mode != Auto)
    return;
  if (active != cfg.index(minute)) {
    start(now);
    elapsed = 0;
  }
  if (parked || entering) {
    move(target, elapsed);
    if (entering && x == target)
      start(now);
    return;
  }
  bool left = plan.state == REEF_MOTION_MOVING_LEFT ||
              plan.state == REEF_MOTION_HOLDING_LEFT;
  plan.config.dwell_ms = cfg.profile(active)[left ? WaitL : WaitR] * 1000;
  reef_motion_tick(&plan, now);
  x = plan.commanded_deg;
}
bool Control::output() const {
  return mode != Off &&
         !(cfg.v[Detach] && (mode == Paused || mode == Feed ||
                             (mode == Auto && parked && x == target)));
}
uint32_t Control::remaining(uint32_t now) const {
  if (mode == Feed)
    return now - feedAt < feedMs ? feedMs - (now - feedAt) : 0;
  if (mode != Auto || parked || entering)
    return 0;
  auto s = plan.state;
  uint32_t duration =
      s == REEF_MOTION_HOLDING_ZONE
          ? plan.zone_hold_duration_ms
          : (s == REEF_MOTION_HOLDING_LEFT || s == REEF_MOTION_HOLDING_RIGHT
                 ? plan.config.dwell_ms
                 : 0);
  uint32_t passed = now - plan.hold_start_ms;
  return duration > passed ? duration - passed : 0;
}
void Control::json(char *buf, size_t len, uint32_t now) const {
  char values[256];
  size_t n = 0;
  for (int i = 0; i < N; i++)
    n += snprintf(values + n, sizeof(values) - n, "%s%d", i ? "," : "",
                  int(cfg.v[i]));
  snprintf(
      buf, len,
      R"({"v":[%s],"id":%lu,"mode":%d,"active":%d,"minute":%d,"pos":%.2f,"target":%.1f,"park":%d,"remaining":%lu,"pwm":%d})",
      values, (unsigned long)crc(&cfg, sizeof(cfg)), int(mode), active, minute,
      double(x), double(target), int(mode == Auto && parked),
      (unsigned long)remaining(now), output() ? cfg.pwm(x) : 0);
}
} // namespace rs
