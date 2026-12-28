#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
flags=(-Ilib/reef_core/src -Isrc -Wall -Wextra -Werror -pedantic -O2)
cc -std=c11 "${flags[@]}" -c lib/reef_core/src/reef_core/motion_planner.c -o build/core.o
cc -std=c11 "${flags[@]}" tests/native/test_motion_stress.c build/core.o -lm -o build/stress
build/stress
for test in suite bridge; do
 c++ -std=c++17 "${flags[@]}" src/control.cpp tests/native/$test.cpp build/core.o -o build/$test
done
build/suite
node --check web/app.js
c++ -std=c++17 "${flags[@]}" src/control.cpp src/app_api.cpp tests/native/api.cpp build/core.o -o build/api
build/api >build/api.jsonl
python3 tests/check_api.py <build/api.jsonl
c++ -std=c++17 "${flags[@]}" tests/native/setup_window.cpp -o build/setup_window
build/setup_window
c++ -std=c++17 "${flags[@]}" tests/native/wifi_contract.cpp -o build/wifi_contract
build/wifi_contract >build/wifi.jsonl
python3 - <<'PY'
import json
a,b,c,d=map(json.loads,open('build/wifi.jsonl'))
assert a['wifi_join_pending'] and a['ap_ssid'].startswith('ReefSweep-')
assert b['reason']==201 and b['wifi_join_error']=='ssid_not_found'
assert c['via_ap'] and not d['via_ap'] and c['sta_ip']==d['sta_ip']
assert c['sta_ssid']==d['wifi_ssid']==a['wifi_ssid']
print("PASS Wi-Fi JSON, escaping, join errors and handover")
PY
