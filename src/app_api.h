#pragma once
#include "control.h"
namespace rs {
enum class Endpoint { Device, Status, Live, Zones, Profiles };
struct SystemInfo {
  const char *host;
  bool connected;
  unsigned freeHeap;
  uint32_t now;
};
constexpr size_t AppBufferSize = 1536;
bool appRead(Endpoint, const Control &, const SystemInfo &, char *, size_t);
// Return nullptr on success. Form fields are absent when their pointer is null.
const char *appAction(Control &, uint32_t, const char *cmd, const char *angle,
                      const char *seconds);
} // namespace rs
