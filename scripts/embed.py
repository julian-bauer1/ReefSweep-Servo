from pathlib import Path
import gzip

root = Path.cwd()
lines = ['#pragma once','#include <Arduino.h>']
for name, path in [('Page','index.html'),('SetupPage','setup.html'),('Style','style.css'),('Script','app.js'),('Logo','logo.png')]:
    raw = (root/'web'/path).read_bytes()
    data = gzip.compress(raw, 9, mtime=0) if name!='Logo' else raw
    lines.append('static const uint8_t '+name+'[] PROGMEM = {')
    for i in range(0,len(data),32):
        lines.append(','.join(map(str,data[i:i+32]))+',')
    lines.append('};')
dest = root/'include/assets.h'
out = '\n'.join(lines)+'\n'
if not dest.exists() or dest.read_text()!=out:
    dest.write_text(out)
