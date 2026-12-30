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
${CXX:-g++} -std=c++17 $SAN $WARN -I "$ROOT/src/PanelLink" -I "$ROOT/lib/PendantLogic" -I "$PM/App" \
  "$ROOT/lib/PendantLogic/PanelLinkCore.cpp" "$ROOT/src/PanelLink/PanelI2cReader.cpp" \
  "$ROOT/test/host/panel_i2c.cpp" "$OUT/link.o" "$OUT/i2c_queue.o" -o "$OUT/panel_i2c"
"$OUT/panel_i2c"


# Settings storage: the ESP32 Eeprom24(NVS) and the unchanged NVM.cpp over it.
# NVM.h gets its private members public, as in SmartPendant's NVM test.
NVS="$OUT/nvs"
mkdir -p "$NVS"
sed 's/private:/public:/' "$ROOT/lib/PendantLogic/NVM.h" > "$NVS/NVM.h"
# NVM.cpp next to that header, so both see the same class
cp "$ROOT/lib/PendantLogic/NVM.cpp" "$ROOT/lib/PendantLogic/Version.h" "$NVS/"
INC_NVS="-I $NVS -I $ROOT/test/host/stubs_nvs -I $ROOT/lib/DevCore -I $ROOT/lib/PendantLogic"
# NVM.cpp and Crc32.cpp: SmartPendant files, built with SmartPendant's flags
for f in "$NVS/NVM.cpp" "$ROOT/lib/DevCore/Math/Crc32.cpp"; do
  ${CXX:-g++} -std=c++17 $SAN $INC_NVS -c "$f" -o "$NVS/$(basename "$f" .cpp).o"
done
# Our code: strict
${CXX:-g++} -std=c++17 $SAN -Wall -Wextra -Wshadow -Werror -Wno-deprecated-copy $INC_NVS \
  "$ROOT/lib/DevCore/Libraries/Eeprom24.cpp" "$ROOT/test/host/eeprom_nvs.cpp" \
  "$NVS/NVM.o" "$NVS/Crc32.o" -o "$NVS/eeprom_nvs"
"$NVS/eeprom_nvs"


# Pendant buttons P1-P7 as the 3.5" pendant's button events(src/Ui/Keys),
# with a few seeds
${CXX:-g++} -std=c++17 $SAN $WARN -I "$ROOT/src/Ui" -I "$ROOT/lib/PendantLogic" \
  "$ROOT/src/Ui/Keys.cpp" "$ROOT/test/host/keys.cpp" -o "$OUT/keys"
for seed in 1 2 3 7 42 99; do "$OUT/keys" $seed; done


# Handwheel jog of the MPG page(src/Logic/MpgJog), the 3.5" DirectControlScr
# arithmetic, with a few seeds
${CXX:-g++} -std=c++17 $SAN $WARN -I "$ROOT/src/Logic" -I "$ROOT/lib/DevCore" \
  "$ROOT/src/Logic/MpgJog.cpp" "$ROOT/test/host/mpg_jog.cpp" -o "$OUT/mpg_jog"
for seed in 1 2 3 7 42 99; do "$OUT/mpg_jog" $seed; done
