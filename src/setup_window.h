#pragma once
#include <stdint.h>

namespace rs {
// One opportunity per boot. A later network outage must never reopen the AP.
class SetupWindow {
public:
  enum Event { None, Open, Close };
  void begin(uint32_t now, bool saved) {
    phase = Waiting;
    since = now;
    delayMs = saved ? 30000U : 0U;
  }
  Event update(uint32_t now, bool online) {
    if (phase == Waiting) {
      if (online)
        phase = Finished;
      else if (now - since >= delayMs) {
        since = now;
        phase = Provisioning;
        return Open;
      }
    } else if (phase == Provisioning || phase == Joined) {
      if (phase == Provisioning && online) {
        phase = Joined;
        joined = now;
      }
      if (now - since >= 600000U ||
          (phase == Joined && now - joined >= 15000U)) {
        phase = Finished;
        return Close;
      }
    }
    return None;
  }
  bool acceptsCredentials(uint32_t now) const {
    return phase == Provisioning && now - since < 600000U;
  }

private:
  enum Phase { Waiting, Provisioning, Joined, Finished };
  Phase phase = Finished;
  uint32_t since = 0, joined = 0, delayMs = 0;
};
} // namespace rs
