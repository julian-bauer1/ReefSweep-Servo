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
          (phase == Joined && now - joined >= 60000U)) {
        phase = Finished;
        return Close;
      }
    }
    return None;
  }
  uint32_t remaining(uint32_t now) const {
    if (phase != Provisioning && phase != Joined)
      return 0;
    uint32_t left = now - since >= 600000U ? 0 : 600000U - (now - since);
    if (phase == Joined) {
      uint32_t after = now - joined >= 60000U ? 0 : 60000U - (now - joined);
      if (after < left)
        left = after;
    }
    return left;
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
