#!/bin/bash
# Build the ESP32 firmware with PlatformIO (inside WSL).
# PlatformIO is expected in /opt/pio (python venv); set PIO to use another.
# Usage: tools/build.sh      -> .pio/build/crowpanel7/firmware.bin
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PIO="${PIO:-/opt/pio/bin/pio}"
cd "$ROOT" || exit 1
"$PIO" run > .pio-build.log 2>&1; rc=$?
echo "== PendantHMI build: exit $rc =="
echo "warnings in src/: $(grep -E '^src/.*warning:' .pio-build.log | wc -l)"
grep -E "error|warning:" .pio-build.log | grep -v "^Compiling" | head -30
grep -E "^(RAM|Flash):" .pio-build.log
exit $rc
