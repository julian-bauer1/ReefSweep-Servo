#include "control.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
using namespace rs;
int main() {
  Config d = defaults();
  assert(d.valid());
  assert(d.pwm(-90) == 500 && d.pwm(90) == 2500);
  assert(d.pwm(-45) == 1000 && d.pwm(45) == 2000);
  d.v[Reverse] = 1;
  assert(d.pwm(-90) == 2500 && d.pwm(90) == 500);
  d.v[Reverse] = 0;
  d.v[Low] = 499;
  assert(!d.valid() && d.pwm(-90) == -1);
  d.v[Low] = 1000;
  d.v[High] = 2501;
  assert(!d.valid() && d.pwm(90) == -1);
  d.v[High] = 2000;
  assert(d.valid());
  assert(d.pwm(-90) == 1000 && d.pwm(90) == 2000 && d.pwm(0) == 1500 &&
         d.pwm(91) == -1 && d.pwm(NAN) == -1);
  d.v[Reverse] = 1;
  assert(d.pwm(90) == 1000);
  d.v[Reverse] = 0;
  std::string csv;
  for (int i = 0; i < N; i++) {
    if (i)
      csv += ",";
    csv += std::to_string(d.v[i]);
  }
  Config copy;
  assert(copy.parse(csv.c_str()));
  for (auto s : {"", ",", "10,", "-", "999999999999", "1.1"})
    assert(!copy.parse(s));
  assert(!copy.parse((csv + ",0").c_str()) && !memcmp(&copy, &d, sizeof(d)));
  Record r{};
  r.config = d;
  r.seal(5);
  assert(r.valid());
  for (unsigned i = 0; i < sizeof r; i++) {
    Record bad = r;
    reinterpret_cast<unsigned char *>(&bad)[i] ^= 1;
    assert(!bad.valid());
  }
  auto p = d.profile(0);
  p[8] = 30;
  p[9] = 3;
  p[10] = -25;
  p[11] = 7;
  p[12] = 0;
  p[13] = 5;
  p[4] = 1;
  p[5] = 2;
  p[2] = 180;
  assert(d.valid());
  for (int bad : {-25, 0, -60, 60, 90}) {
    p[8] = bad;
    assert(!d.valid());
  }
  p[8] = 30;
  p[9] = 121;
  assert(!d.valid());
  p[9] = 3;
  Control ctl;
  uint32_t t = UINT32_MAX - 4000;
  ctl.begin(d, t);
  assert(!ctl.output());
  assert(ctl.action("start", 0, t));
  int hit = 0, angles[] = {30, 60, 30, 0, -25, -60, -25, 0},
      seconds[] = {3, 2, 3, 5, 7, 1, 7, 5};
  for (int i = 0; i < 6000 && hit < 8; i++) {
    float prev = ctl.x;
    t += 20;
    ctl.tick(t, 500);
    assert(fabsf(prev - ctl.x) < 0.37f);
    auto pause = ctl.remaining(t);
    if (pause) {
      assert(ctl.x == angles[hit] && pause == uint32_t(seconds[hit] * 1000));
      if (hit == 2) {
        ctl.action("pause", 0, t);
        ctl.tick(t += 9999, 500);
        ctl.action("start", 0, t);
        assert(ctl.remaining(t) == pause);
      }
      ctl.tick(t += pause - 1, 500);
      assert(ctl.remaining(t) == 1);
      ctl.tick(++t, 500);
      assert(!ctl.remaining(t));
      hit++;
    }
  }
  assert(hit == 8);
  while (ctl.plan.state != REEF_MOTION_MOVING_LEFT)
    ctl.tick(t += 20, 500);
  ctl.tick(t += 40, 500);
  float prev = ctl.x;
  d.profile(0)[Speed] = 50;
  ctl.apply(d, t);
  ctl.tick(t += 20, 500);
  assert(ctl.x < prev);
  while (ctl.remaining(t) == 0)
    ctl.tick(t += 20, 500);
  uint32_t held = ctl.remaining(t);
  d.profile(0)[Speed] = 180;
  ctl.apply(d, t);
  assert(ctl.remaining(t) == held);
  puts("PASS live speed change preserves direction and remaining hold");
  puts("PASS three unsorted stops, both directions, distinct dwell times, "
       "pause, rollover");
  d.v[Schedule] = 1;
  for (int j = 0; j < 1440; j++)
    assert(d.index(j) == (j < 480 || j >= 1200));
  d.v[Day] = 1200;
  d.v[Night] = 480;
  for (int j = 0; j < 1440; j++)
    assert(d.index(j) == (j >= 480 && j < 1200));
  d.v[Day] = 480;
  d.v[Night] = 1200;
  d.v[Restart] = 1;
  d.v[Detach] = 1;
  ctl.begin(d, t);
  ctl.tick(t += 20, -1);
  assert(!ctl.output());
  ctl.tick(t += 20, 530);
  assert(ctl.output() && ctl.active == 0);
  assert(ctl.action("feed", 0, t));
  assert(!ctl.output());
  ctl.tick(t += 299999, 1200);
  assert(ctl.mode == Feed && ctl.remaining(t) == 1);
  ctl.tick(++t, 1200);
  assert(ctl.mode == Auto && ctl.active == 1);
  assert(!ctl.action("manual", -91, t));
  assert(ctl.action("manual", 80, t));
  for (int i = 0; i < 500; i++)
    ctl.tick(t += 20, 500);
  assert(ctl.x == 80 && ctl.mode == Manual);
  ctl.action("start", 0, t);
  assert(ctl.x == 80);
  for (int i = 0; i < 100; i++) {
    float x = ctl.x;
    ctl.tick(t += 20, 500);
    assert(fabsf(x - ctl.x) < 0.37f);
  }
  assert(ctl.x < 80);
  ctl.action("pause", 0, t);
  ctl.tick(t += 20, 1200);
  assert(ctl.mode == Paused && !ctl.output());
  d.profile(1)[Park] = 1;
  d.profile(1)[Target] = -15;
  ctl.apply(d, t);
  assert(ctl.mode == Paused);
  ctl.action("start", 0, t);
  for (int i = 0; i < 6000; i++)
    ctl.tick(t += 20, 1200);
  assert(ctl.x == -15 && !ctl.output());
  d.v[Low] = 1050;
  assert(!ctl.accepts(d));
  ctl.action("off", 0, t);
  assert(ctl.accepts(d));
  ctl.tick(t += 20, 480);
  assert(ctl.mode == Off);
  ctl.begin(d, t);
  ctl.action("off", 0, t);
  ctl.tick(t += 20, 480);
  assert(ctl.mode == Off);
  puts("PASS validation, CRC, PWM, schedule, manual, feed, parking and boot");
  for (int count = 0; count <= 3; count++) {
    d = defaults();
    p = d.profile(0);
    p[2] = 300;
    p[0] = -2;
    p[1] = 2;
    p[4] = p[5] = 0;
    for (int j = 0; j < 3; j++) {
      p[8 + j * 2] = j - 1;
      p[9 + j * 2] = j < count ? 1 : 0;
    }
    ctl.begin(d, t);
    ctl.action("start", 0, t);
    int seen = 0;
    for (int j = 0; j < 3000; j++) {
      ctl.tick(t += 20, 60);
      if (ctl.remaining(t) == 1000)
        seen++;
      assert(ctl.x >= -2 && ctl.x <= 2);
    }
    assert(count ? seen > 5 : seen == 0);
  }
  puts("PASS 0..3 stops, one degree spacing, 30 deg/s");
}
