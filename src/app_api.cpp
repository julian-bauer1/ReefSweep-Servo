#include "app_api.h"
#include "version.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace rs {
namespace {
// Fixed capacity, no heap allocations for the frequently polled live snapshot.
struct Writer {
  char *dst;
  size_t left;
  void add(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
    if (!left)
      return;
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(dst, left, fmt, args);
    va_end(args);
    if (n < 0 || size_t(n) >= left) {
      left = 0;
      return;
    }
    dst += n;
    left -= n;
  }
};
const char *boolean(bool b) { return b ? "true" : "false"; }
const char *modeName(Mode m) {
  switch (m) {
  case Auto:
    return "AUTO";
  case Manual:
    return "MANUAL";
  case Feed:
    return "FEED_PAUSE";
  case Off:
  case Paused:
    return "STOPPED";
  }
  return "STOPPED";
}
void motionConfig(Writer &w, const int32_t *p) {
  w.add(
      R"("config":{"left_deg":%d,"right_deg":%d,"speed_deg_s":%.1f,"accel_deg_s2":%d,"left_pause_ms":%d,"right_pause_ms":%d})",
      int(p[Left]), int(p[Right]), p[Speed] / 10.0, int(p[Accel]),
      int(p[WaitL]) * 1000, int(p[WaitR]) * 1000);
}
void profiles(Writer &w, const Control &c) {
  const auto v = c.cfg.v;
  w.add(
      R"(,"schedule":{"enabled":%s,"day_start_minute":%d,"night_start_minute":%d,"fallback_profile":%d},"profiles":[)",
      boolean(v[Schedule]), int(v[Day]), int(v[Night]), int(v[Selected]) + 1);
  for (int i = 0; i < 2; ++i) {
    auto p = c.cfg.profile(i);
    w.add(R"(%s{"id":%d,"name":"%s",)", i ? "," : "", i + 1,
          i ? "Nacht" : "Tag");
    motionConfig(w, p);
    w.add(R"(,"park":%s,"park_deg":%d,"stops":[)", boolean(p[Park]),
          int(p[Target]));
    bool first = true;
    for (int j = Points; j < 14; j += 2)
      if (p[j + 1]) {
        w.add(R"(%s{"slot":%d,"angle_deg":%d,"pause_ms":%d})", first ? "" : ",",
              1 + (j - Points) / 2, int(p[j]), int(p[j + 1]) * 1000);
        first = false;
      }
    w.add("]}");
  }
  w.add("]");
}
// Only simple decimal input. The Flutter slider sends two decimal places.
bool angleValue(const char *s, float &angle) {
  if (!s)
    return false;
  bool neg = *s == '-';
  if (neg)
    ++s;
  if (*s < '0' || *s > '9')
    return false;
  int n = 0;
  while (*s >= '0' && *s <= '9') {
    n = n * 10 + (*s++ - '0');
    if (n > 90)
      return false;
  }
  n *= 100;
  if (*s == '.') {
    ++s;
    if (*s < '0' || *s > '9')
      return false;
    n += 10 * (*s++ - '0');
    if (*s >= '0' && *s <= '9')
      n += *s++ - '0';
  }
  if (*s || n > 9000)
    return false;
  angle = (neg ? -n : n) / 100.f;
  return true;
}
} // namespace
bool appRead(Endpoint endpoint, const Control &c, const SystemInfo &sys,
             char *dest, size_t cap) {
  Writer w{dest, cap};
  if (!isfinite(c.x) || c.active < 0 || c.active > 1)
    return false;
  const auto p = c.cfg.profile(c.active);
  // A profile switch must invalidate zones even when the flash record is
  // unchanged.
  unsigned long rev = crc(&c.cfg, sizeof(c.cfg)) ^ uint32_t(c.active);
  const char *mode = modeName(c.mode);
  if (endpoint == Endpoint::Device) {
    w.add(
        R"({"ok":true,"api_version":1,"api_minor":0,"device_id":"%s","hostname":"%s","device_name":"ReefSweep Servo %s","firmware":"%s","board":"d1_mini","motor_kind":1,"motor_min_deg":-90,"motor_max_deg":90,)",
        sys.host, sys.host,
        strrchr(sys.host, '-') ? strrchr(sys.host, '-') + 1 : sys.host,
        RS_VERSION);
    // The legacy Flutter editor requires four profiles with a shared zone plan.
    w.add(
        R"("capabilities":{"live_position":true,"manual":true,"can_hold":true,"position_feedback":false,"reference_required":false,"calibration":false,"smart_homing":false,"service_parameters":false,"developer_mode":false,"tmc2209_diagnostics":false,"wifi_onboarding":false,"zones_max":4,"zones_write":false,"profiles":false,"schedule":false,"shared_zone_plan":false,"servo_profiles":true,"profiles_max":2,"stops_max":3,"servo_schedule":true,"servo_pulse_calibration_web":true}})");
    return w.left != 0;
  }
  w.add(R"({"ok":true,"active_profile":%d,"profile_revision":%lu)",
        c.active + 1, rev);
  if (endpoint == Endpoint::Live) {
    w.add(R"(,"position_deg":%.3f,"m":"%s","f":%d,"d":-1)", double(c.x), mode,
          int(c.output()));
  } else if (endpoint == Endpoint::Profiles) {
    profiles(w, c);
  } else {
    auto z = c.cfg.zones(c.active);
    w.add(R"(,"safety_min_deg":-90,"safety_max_deg":90,)");
    motionConfig(w, p);
    if (endpoint == Endpoint::Status) {
      int index = 0;
      while (index + 1 < z.count && c.x > z.boundary_deg[index])
        ++index;
      w.add(
          R"(,"device_id":"%s","firmware":"%s","mode":"%s","motion_state":"%s","position_deg":%.3f,"velocity_deg_s":%.3f,"armed":%s,"sta_connected":%s,"motor_fault":false,"motor_feedback_available":false,"motor_referenced":false,"zone_index":%d,"zone_count":%d,"free_heap":%u,"feed_remaining_ms":%lu,"hold_remaining_ms":%lu,"parked":%s,"auto_start":%s,"time_valid":%s,"local_minute":%d)",
          sys.host, RS_VERSION, mode, c.motion(), double(c.x),
          double(c.speed()), boolean(c.output()), boolean(sys.connected), index,
          int(z.count), sys.freeHeap,
          (unsigned long)(c.mode == Feed ? c.remaining(sys.now) : 0),
          (unsigned long)(c.mode == Auto ? c.remaining(sys.now) : 0),
          boolean(c.mode == Auto && c.parked && c.x == c.target),
          boolean(c.cfg.v[Restart]), boolean(c.minute >= 0), c.minute);
    } else if (endpoint == Endpoint::Zones) {
      w.add(R"(,"zones":{"count":%d,"boundaries":[)", int(z.count));
      for (int j = 0; j + 1 < z.count; j++)
        w.add("%s%d", j ? "," : "", int(z.boundary_deg[j]));
      w.add(R"(],"speeds":[)");
      for (int j = 0; j < z.count; j++)
        w.add("%s%.1f", j ? "," : "", double(z.speed_deg_s[j]));
      w.add(R"(],"pauses":[)");
      for (int j = 0; j + 1 < z.count; j++)
        w.add("%s%lu", j ? "," : "", (unsigned long)z.boundary_pause_ms[j]);
      w.add("]}");
    } else
      return false;
  }
  w.add("}");
  return w.left != 0;
}
const char *appAction(Control &c, uint32_t now, const char *cmd,
                      const char *angle, const char *seconds) {
  if (!cmd)
    return "cmd required";
  float target = 0;
  unsigned duration = 300;
  if (!strcmp(cmd, "manual")) {
    if (seconds || !angleValue(angle, target))
      return "angle must be -90..90";
  } else if (!strcmp(cmd, "feed")) {
    if (angle || !seconds)
      return "seconds required";
    duration = 0;
    while (*seconds) {
      if (*seconds < '0' || *seconds > '9')
        return "invalid seconds";
      duration = duration * 10 + (*seconds++ - '0');
      if (duration > 1800)
        return "max 1800 seconds";
    }
    if (!duration || c.mode != Auto)
      return "feed needs AUTO and 1..1800 seconds";
  } else {
    if (angle || seconds)
      return "unexpected argument";
    if (!strcmp(cmd, "stop")) {
      // Off may still have automatic restart pending the first NTP sync.
      if (c.mode == Off) {
        c.action("off", 0, now);
        return nullptr;
      }
      if (c.mode == Paused)
        return nullptr;
      cmd = "pause";
    } else if (strcmp(cmd, "start") && strcmp(cmd, "off"))
      return "unknown action";
  }
  return c.action(cmd, target, now, duration) ? nullptr : "action unavailable";
}
} // namespace rs
