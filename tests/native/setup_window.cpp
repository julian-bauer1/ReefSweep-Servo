#include "setup_window.h"
#include <cassert>
#include <cstdio>

int main() {
  using W = rs::SetupWindow;
  W w;
  const uint32_t t = UINT32_MAX - 9000U;
  w.begin(t, false);
  assert(w.update(t, false) == W::Open);
  assert(w.acceptsCredentials(t + 599999U));
  assert(!w.acceptsCredentials(t + 600000U));
  assert(w.update(t + 600000U, false) == W::Close);
  assert(w.update(t + 600001U, false) == W::None);
  assert(!w.acceptsCredentials(t + 1));
  w.begin(t, true);
  assert(w.update(t + 29999U, false) == W::None);
  assert(!w.acceptsCredentials(t + 29999U));
  assert(w.update(t + 30000U, true) == W::None);
  assert(w.update(t + 90000U, false) == W::None);
  w.begin(t, true);
  assert(w.update(t + 30000U, false) == W::Open);
  assert(w.acceptsCredentials(t + 30000U));
  assert(w.update(t + 40000U, true) == W::None);
  assert(!w.acceptsCredentials(t + 40000U));
  assert(w.update(t + 99999U, false) == W::None);
  assert(w.update(t + 100000U, false) == W::Close);
  assert(w.update(t + 100001U, true) == W::None);
  w.begin(t, false);
  assert(w.update(t, false) == W::Open);
  assert(w.update(t + 599900U, true) == W::None);
  assert(w.update(t + 600000U, true) == W::Close);
  puts("PASS setup window: initial, stored, timeout, success, disconnect, "
       "rollover");
}
