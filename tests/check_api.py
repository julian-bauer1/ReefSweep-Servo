"""Decode native responses as typed snapshots and check cross-route consistency."""
import json
import sys

(device, day, zones, profiles, live, feed, paused, stop, manual,
 off, night, empty, maximum) = [json.loads(line) for line in sys.stdin]
assert device['api_version'] == 1 and device['motor_kind'] == 1
assert device['device_id'] == day['device_id'] == night['device_id']
caps = device['capabilities']
assert caps["wifi_onboarding"]
assert caps['live_position'] and caps['servo_profiles'] and not caps['profiles']
assert not caps['reference_required'] and not caps['smart_homing']
assert day['mode'] == 'STOPPED' and not day['armed']
assert zones['zones'] == dict(count=4, boundaries=[-12, 0, 25],
                              speeds=[3]*4, pauses=[1000, 3000, 120000])
assert zones['config'] == day['config']
assert profiles['profiles'][0]['stops'][0] == dict(slot=1,angle_deg=25,pause_ms=120000)
assert live['f']==1 and live['m']=='AUTO' and live['position_deg']==0
assert feed['feed_remaining_ms']==120000 and paused['m']==feed['mode']=='FEED_PAUSE'
assert stop['m']=='STOPPED' and stop['f']==1
assert manual['m']=='MANUAL' and manual['position_deg']==-32.5
assert off['m']=='STOPPED' and off['f']==0
assert day['profile_revision']==live['profile_revision']!=night['profile_revision']
assert night['active_profile']==2 and empty['zones']==dict(count=1,boundaries=[],speeds=[1],pauses=[])
assert all(len(p['stops'])==3 for p in maximum['profiles'])
print('PASS API v1 discovery payload, status/live, profiles, zone units and actions')
