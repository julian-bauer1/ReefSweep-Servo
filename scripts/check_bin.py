"""Verify that the actual D1 firmware contains the current offline Web UI."""
from pathlib import Path
import hashlib
import re
import zlib

image = Path(".pio/build/d1_mini/firmware.bin").read_bytes()
assert image[0] == 0xE9
header = Path("include/assets.h").read_text()
for symbol, file in (("Page", "index.html"), ("SetupPage", "setup.html"), ("Style", "style.css"),
                     ("Script", "app.js"), ("Logo", "logo.png")):
    literal = header.split(symbol + "[] PROGMEM = {")[1].split("};")[0]
    packed = bytes(map(int, re.findall(r"\d+", literal)))
    assert packed in image, file
    unpacked = zlib.decompress(packed, 31) if symbol != "Logo" else packed
    assert unpacked == Path("web", file).read_bytes(), file
    print("PASS", file, len(unpacked), "->", len(packed))
print("firmware.bin", len(image), hashlib.sha256(image).hexdigest())
