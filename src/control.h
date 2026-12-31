#pragma once
#include "reef_core/motion_planner.h"
#include <stddef.h>
#include <stdint.h>

namespace rs {
constexpr int PulseMin = 500, PulseMax = 2500;
constexpr int N = 38; // 10 global settings and two 14-value profiles
enum Global {
  Schedule,
  Day,
  Night,
  Selected,
  Low,
  Center,
  High,
  Reverse,
  Restart,
  Detach
};
enum Field { Left, Right, Speed, Accel, WaitL, WaitR, Park, Target, Points };
enum Mode { Off, Auto, Paused, Manual, Feed };
struct Config {
  int32_t v[N] = {0};
  int32_t *profile(int i) { return v + 10 + 14 * i; }
  const int32_t *profile(int i) const { return v + 10 + 14 * i; }
  bool valid() const;
  bool parse(const char *csv);
  int index(int minute) const;
  int pwm(float degrees) const;
  ReefZoneConfig zones(int index) const;
};
Config defaults();
uint32_t crc(const void *, size_t);
struct Record {
  uint32_t magic, seq;
  Config config;
  uint32_t check;
  bool valid() const;
  void seal(uint32_t generation);
};

class Control {
public:
  Config cfg;
  ReefMotionPlanner plan{};
  Mode mode = Off;
  int active = 0, minute = -1;
  float x = 0, target = 0;
  uint32_t feedAt = 0, feedMs = 300000;
  bool parked = false;
  void begin(const Config &, uint32_t);
  bool accepts(const Config &) const;
  void apply(const Config &, uint32_t);
  bool action(const char *, float, uint32_t, uint32_t feedSeconds = 300);
  float speed() const;
  const char *motion() const;
  void tick(uint32_t, int);
  bool output() const;
  uint32_t remaining(uint32_t) const;
  void json(char *, size_t, uint32_t) const;

private:
  bool waitForTime = false;
  uint32_t last = 0, frozen = 0;
  bool entering = false, suspended = false;
  float velocity = 0;
  void start(uint32_t);
  void unfreeze(uint32_t);
  void move(float, uint32_t);
};
} // namespace rs
