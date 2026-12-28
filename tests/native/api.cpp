#include "app_api.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace rs;
int main() {
  Control ctl;
  SystemInfo sys{"reefsweep-servo-a1b2c3", true, 23904, UINT32_MAX - 900};
  Config config = defaults();
  config.v[Schedule] = 1;
  auto p = config.profile(0);
  p[8] = 25;
  p[9] = 120;
  p[10] = -12;
  p[11] = 1;
  p[12] = 0;
  p[13] = 3;
  ctl.begin(config, sys.now);
  ctl.tick(sys.now, 570);
  auto dump = [&](Endpoint endpoint) {
    char json[AppBufferSize];
    assert(!appRead(endpoint, ctl, sys, json, 12));
    assert(appRead(endpoint, ctl, sys, json, sizeof(json)));
    puts(json);
  };
  auto action = [&](const char *name, const char *angle = nullptr,
                    const char *duration = nullptr) {
    return appAction(ctl, sys.now, name, angle, duration);
  };
  config.v[Restart] = 1;
  ctl.begin(config, sys.now);
  assert(!action("stop"));
  ctl.tick(sys.now, 570);
  assert(ctl.mode == Off);
  config.v[Restart] = 0;
  ctl.apply(config, sys.now);
  dump(Endpoint::Device);
  dump(Endpoint::Status);
  dump(Endpoint::Zones);
  dump(Endpoint::Profiles);
  assert(action("feed", nullptr, "120"));
  assert(!action("start"));
  dump(Endpoint::Live);
  assert(action("feed", nullptr, "1801"));
  assert(action("feed", nullptr, "0"));
  assert(action("feed", nullptr, "-3"));
  assert(action("feed", nullptr, "2.4"));
  assert(action("feed"));
  assert(!action("feed", nullptr, "120"));
  assert(
      action("feed", nullptr, "120")); // retransmission must not end the pause
  assert(ctl.remaining(sys.now) == 120000);
  dump(Endpoint::Status);
  dump(Endpoint::Live);
  ctl.tick(sys.now += 119999, 570);
  assert(ctl.remaining(sys.now) == 1);
  ctl.tick(++sys.now, 570);
  assert(ctl.mode == Auto);
  assert(!action("stop"));
  assert(!action("stop"));
  dump(Endpoint::Live);
  assert(!action("manual", "-32.50"));
  assert(ctl.target == -32.5f);
  const char *invalid[] = {"",    "nan",   "NaN",  "-inf",  "0x01",
                           "1e1", "90.01", "91",   "-90.1", "1.1x",
                           "5.",  "-",     "0.001"};
  for (auto s : invalid)
    assert(action("manual", s));
  assert(action("manual") && action("manual", "12", "1") && action("home"));
  assert(ctl.target == -32.5f);
  for (int i = 0; i < 200; i++)
    ctl.tick(sys.now += 20, 570);
  dump(Endpoint::Live);
  assert(!action("off"));
  dump(Endpoint::Live);
  ctl.tick(sys.now += 20, 1200);
  dump(Endpoint::Status);
  dump(Endpoint::Zones);
  assert(!action("start"));
  assert(ctl.action("feed", 0, sys.now));
  assert(ctl.remaining(sys.now) == 300000);
  assert(ctl.action("feed", 0, sys.now));
  assert(ctl.mode == Auto);
  assert(!action("manual", "90.00"));
  assert(!action("manual", "-90.00"));
  for (int k = 0; k < 2; k++) {
    auto pr = config.profile(k);
    pr[Left] = -90;
    pr[Right] = 90;
    pr[WaitL] = pr[WaitR] = 120;
    pr[Speed] = 300;
    pr[Accel] = 100;
    for (int j = 8; j < 14; j += 2) {
      pr[j] = -89 + j;
      pr[j + 1] = 120;
    }
  }
  assert(ctl.accepts(config));
  ctl.apply(config, sys.now);
  dump(Endpoint::Profiles);
}
