#!/bin/sh
# Test sul PC (Linux/macOS con g++, git e Python+Pillow). Non e' il vero ESP32: usa librerie finte (stubs/).
set -e
cd "$(dirname "$0")"
[ -d gfx ] || git clone --depth 1 https://github.com/adafruit/Adafruit-GFX-Library gfx
mkdir -p out
echo "== motore adattivo =="; g++ -std=c++17 -O2 -Wall -o /tmp/test_adaptive ../tests/test_adaptive.cpp && /tmp/test_adaptive
echo "== sensori (tempo al primo BPM) =="; g++ -std=c++17 -O2 -w -I sens -I stubs sens/test_sensor.cpp -o /tmp/test_sensor && /tmp/test_sensor
echo "== firmware + schermate =="
g++ -std=c++17 -O1 -w -DARDUINO=100 -I stubs -I gfx/src harness.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host1 && /tmp/host1
g++ -std=c++17 -O1 -w -DARDUINO=100 -I stubs -I gfx/src harness2.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host2 && /tmp/host2
g++ -std=c++17 -O1 -w -DARDUINO=100 -I stubs -I gfx/src harness3.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host3 && /tmp/host3
g++ -std=c++17 -O1 -w -DARDUINO=100 -I stubs -I gfx/src harness4.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host4 && /tmp/host4
g++ -std=c++17 -O1 -w -DARDUINO=100 -I stubs -I gfx/src harness5.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host5 && /tmp/host5
g++ -std=c++17 -O1 -w -DARDUINO=100 -I stubs -I gfx/src harness6.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host6 && /tmp/host6
g++ -std=c++17 -O1 -w -DARDUINO=100 -I stubs -I gfx/src harness7.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host7 && /tmp/host7
g++ -std=c++17 -O1 -w -DARDUINO=100 -I stubs -I gfx/src harness8.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host8 && /tmp/host8
g++ -std=c++17 -O1 -w -DARDUINO=100 -I stubs -I gfx/src harness9.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host9 && /tmp/host9
g++ -std=c++17 -O2 -w -DARDUINO=100 -I stubs -I gfx/src harness10.cpp gfx/src/Adafruit_GFX.cpp -o /tmp/host10 && /tmp/host10
python3 -c "
from PIL import Image
import glob
for f in sorted(glob.glob('out/*.ppm')): Image.open(f).save(f.replace('.ppm','.png'))
print('immagini in host_test/out/')"
