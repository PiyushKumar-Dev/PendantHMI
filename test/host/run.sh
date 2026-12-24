#!/bin/bash
# Host tests of PendantHMI (Linux/WSL): the panel link reader against the
# panel's real sender and I2C queue (../PanelMCU/App), under ASan/UBSan,
# warnings as errors.
# PanelMCU is expected next to PendantHMI; set PANELMCU_DIR to use another.
set -eu
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
PM="$(cd "${PANELMCU_DIR:-$ROOT/../PanelMCU}" && pwd)"
OUT="$ROOT/build/host"
rm -rf "$OUT" && mkdir -p "$OUT"
SAN="-g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all"
WARN="-Wall -Wextra -Wshadow -Wconversion -Werror"
for f in link i2c_queue; do
  ${CC:-gcc} -std=c11 $SAN $WARN -Wsign-conversion -I "$PM/App" -c "$PM/App/$f.c" -o "$OUT/$f.o"
done
${CXX:-g++} -std=c++17 $SAN $WARN -I "$ROOT/src/PanelLink" -I "$PM/App" \
  "$ROOT/src/PanelLink/PanelLinkCore.cpp" "$ROOT/src/PanelLink/PanelI2cReader.cpp" \
  "$ROOT/test/host/panel_i2c.cpp" "$OUT/link.o" "$OUT/i2c_queue.o" -o "$OUT/panel_i2c"
"$OUT/panel_i2c"
