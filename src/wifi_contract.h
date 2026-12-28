#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace rs {
inline const char *failure(unsigned reason, bool dhcp) {
  if (dhcp)
    return "dhcp_timeout";
  switch (reason) {
  case 201:
    return "ssid_not_found";
  case 202:
  case 23:
    return "auth_failed";
  case 15:
  case 204:
    return "handshake_timeout";
  case 200:
    return "beacon_timeout";
  case 203:
    return "association_failed";
  default:
    return "timeout";
  }
}
inline const char *flag(bool b) { return b ? "true" : "false"; }
// SSID is at most 32 bytes. Reject malformed UTF-8 rather than corrupting the
// entire scan.
inline bool quoteSSID(const char *s, char (&out)[193]) {
  char *p = out;
  unsigned left = 0, lo = 128, hi = 191;
  if (strlen(s) > 32)
    return false;
  while (*s) {
    unsigned char c = *s++;
    if (left) {
      if (c < lo || c > hi)
        return false;
      lo = 128;
      hi = 191;
      --left;
    } else if (c >= 128) {
      if (c < 194 || c > 244)
        return false;
      left = c < 224 ? 1 : c < 240 ? 2 : 3;
      if (c == 224)
        lo = 160;
      if (c == 237)
        hi = 159;
      if (c == 240)
        lo = 144;
      if (c == 244)
        hi = 143;
    }
    if (c < 32)
      p += sprintf(p, "\\u%04x", unsigned(c));
    else {
      if (c == '"' || c == '\\')
        *p++ = '\\';
      *p++ = c;
    }
  }
  *p = 0;
  return left == 0;
}
struct WifiSnapshot {
  const char *id, *apName, *ip, *ssid, *phase, *error;
  bool ap, via, online, pending;
  uint32_t remaining;
  unsigned reason;
  bool write(char *out, size_t cap) const {
    char name[193] = {};
    if (!quoteSSID(ssid, name))
      name[0] = 0;
    const int n = snprintf(
        out, cap,
        R"({"ok":true,"device_id":"%s","ap_ssid":"%s","ap_active":%s,"ap_ip":"192.168.4.1","via_ap":%s,"ap_remaining_ms":%lu,"ap_waiting_for_setup":%s,"sta_connected":%s,"sta_ip":"%s","wifi_ssid":"%s","sta_ssid":"%s","wifi_join_pending":%s,"wifi_join_phase":"%s","connection_state":"%s","wifi_join_error":"%s","reason":%u,"host":"%s.local"})",
        id, apName, flag(ap), flag(via), (unsigned long)remaining,
        flag(ap && !online), flag(online), ip, name, online ? name : "",
        flag(pending), phase, phase, error, reason, id);
    return n >= 0 && size_t(n) < cap;
  }
};
} // namespace rs
