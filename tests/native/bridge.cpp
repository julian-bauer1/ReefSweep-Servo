#include "control.h"
#include <iostream>
#include <string>
int main() {
  rs::Control ctl;
  ctl.begin(rs::defaults(), 0);
  std::string cmd, value;
  uint32_t now;
  int minute;
  while (std::cin >> now >> minute >> cmd >> value) {
    ctl.tick(now, minute);
    if (cmd == "config") {
      rs::Config cfg;
      if (!cfg.parse(value.c_str()) || !ctl.accepts(cfg)) {
        std::cout << "ERR" << std::endl;
        continue;
      }
      ctl.apply(cfg, now);
    } else if (cmd != "state" &&
               !ctl.action(cmd.c_str(), std::stoi(value), now)) {
      std::cout << "ERR" << std::endl;
      continue;
    }
    char out[640];
    ctl.json(out, sizeof out, now);
    std::cout << out << std::endl;
  }
}
