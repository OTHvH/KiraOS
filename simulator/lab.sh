#!/bin/sh
# Sets up the places where the scripts of the whole-phone simulator and of the tests look:
#   /tmp/fw   the phone's software, unpacked from YOUR OWN backup     /tmp/b   the simulator
#   /tmp/v6   sources, card and what was built                        /tmp/bt  the internet parts
# Usage: simulator/lab.sh backup.bin       then: cd /tmp/b && python3 ram.py 95 ram.snap
# Needs arm-none-eabi-gcc and: pip install unicorn capstone pillow numpy
set -e
[ -f "$1" ] || { echo "Give me a full 4 MB backup of your own phone. It is not in this repository."; exit 1; }
R=$(cd "$(dirname "$0")/.." && pwd)
python3 "$R/tools/firmware-reading/unpack.py" "$1" /tmp/fw
mkdir -p /tmp/b /tmp/v6/out /tmp/bt/web/out /tmp/bt/run
for f in "$R"/simulator/*.py "$R"/simulator/*.sh "$R"/tools/firmware-reading/*.py; do ln -sf "$f" /tmp/b/; done
ln -sfn "$R/phone/system" /tmp/v6/sys
ln -sfn "$R/phone/start" /tmp/v6/start
ln -sfn "$R/phone/apps" /tmp/v6/apps
ln -sfn "$R/card" /tmp/v6/card
ln -sfn "$R/internet/pc" /tmp/bt/web/pc
ln -sfn "$R/internet/tests/site" /tmp/bt/web/site
ln -sfn "$R/phone/internet/road" /tmp/bt/web/road
ln -sfn "$R/internet/tests/tests-whole-phone" /tmp/bt/win
ln -sf "$R"/internet/tests/*.py /tmp/bt/web/
O=/tmp/v6/out sh "$R/phone/system/build.sh" > /dev/null
OUT=/tmp/v6/out sh "$R/phone/start/build.sh"
for d in . film road; do O=/tmp/bt/web/out CARD=/tmp/bt/web/out sh "$R/phone/internet/$d/build.sh" > /dev/null; done
echo "Ready."
