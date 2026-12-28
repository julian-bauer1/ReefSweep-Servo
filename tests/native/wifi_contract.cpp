#include "wifi_contract.h"
#include <cassert>
int main() {
  using namespace rs;
  assert(!strcmp(failure(201, false), "ssid_not_found"));
  assert(!strcmp(failure(202, false), "auth_failed"));
  assert(!strcmp(failure(204, false), "handshake_timeout"));
  assert(!strcmp(failure(201, true), "dhcp_timeout"));
  assert(!strcmp(failure(8, false), "timeout"));
  char out[1024], name[193];
  assert(!quoteSSID("\xc0\x80", name));
  assert(!quoteSSID("\xed\xa0\x80", name));
  assert(quoteSSID("Riff \"Ä\" & +\\", name));
  assert(!strcmp(name, "Riff \\\"Ä\\\" & +\\\\"));
  WifiSnapshot s{"reefsweep-servo-a1b2c3",
                 "ReefSweep-Servo-a1b2c3",
                 "0.0.0.0",
                 "Riff \"Ä\" & +\\",
                 "connecting",
                 "",
                 true,
                 true,
                 false,
                 true,
                 300000,
                 0};
  assert(!s.write(out, 4));
  assert(s.write(out, sizeof(out)));
  puts(out);
  s.pending = false;
  s.phase = "failed";
  s.error = "ssid_not_found";
  s.reason = 201;
  assert(s.write(out, sizeof(out)));
  puts(out);
  s.phase = "connected";
  s.error = "";
  s.reason = 0;
  s.online = true;
  s.ip = "192.168.10.45";
  assert(s.write(out, sizeof(out)));
  puts(out);
  s.via = false;
  assert(s.write(out, sizeof(out)));
  puts(out);
}
