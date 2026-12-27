# PendantHMI

ESP32-S3 firmware of the 7" pendant: ELECROW CrowPanel 7.0" HMI (DIS08070H, ESP32-S3-WROOM-1-N4R8).
It replaces the SmartPendant board (STM32F411 + 3.5" screen); the operator panel stays the PanelMCU
BlackPill, read over I2C (pin map P5).

**Status: bring-up and logic port.** This version reads the operator panel over I2C and shows its
state on the 7" display (a bench screen with a touch test) and on the USB serial port. The pendant
logic (GrblComm, FramedUart, Little-C, NVM, PanelLinkCore, PanelCtrl) is compiled in unchanged; the
settings are stored in ESP32 flash, and the GrblComm task runs, but **the grblHAL UART has no pins
yet** (open item below), so nothing is sent to the controller. The panel logic (PanelCtrl with its
machine adapter), program sender and the operator screens follow phase by phase, as in the ESP32 spec
document.

Board revision: **V3.0** (owner's board). Display, touch and expander values come from Elecrow's V3.0
example (github.com/Elecrow-RD/CrowPanel-7.0-HMI-ESP32-Display-800x480, `example/V3.0/Arduino`), see
`src/Board/Crowpanel7.*`. Build: espressif32 9.0.0 (Arduino core 4.0), LVGL 9.1.0. The display runs
on ESP-IDF's RGB driver (esp_lcd) with the example's pins and timing, a 10-line bounce buffer and a
15 MHz pixel clock (Elecrow README value): with the example's LovyanGFX at 24 MHz the picture drifted
and wrapped on the bench, the frame buffer in PSRAM being read too slowly. The GT911 touch is read by our own
read-only code with the example's register reads and coordinate result; the example's TAMC_GT911
library writes the touch configuration with an uninitialised checksum, so it is not used.

Related repositories, expected side by side:
- `../SmartPendant`: the pendant firmware this one is ported from, and all docs (`docs/PROTOCOL.md`
  section 8 for the I2C transport, `docs/PINMAP.md` section 4 for the wiring, `docs/TEST_PLAN.md`
  section 8 for the bench test).
- `../PanelMCU`: the operator panel firmware (build it with `-DPANEL_PINMAP_P5=ON`).

## Wiring (bench)

| ESP32 board | Panel BlackPill |
|---|---|
| I2C header SCL (IO20) | PB10 |
| I2C header SDA (IO19) | PB3 |
| GND | GND |

Short wires (under about 30 cm). The ESP32 board has the I2C pull-ups (the bus is shared with its
touch controller). Confirm IO19/IO20 on the schematic of the board revision.

## Build

PlatformIO with the Arduino framework (VS Code PlatformIO extension, or the CLI):

```
pio run                  # .pio/build/crowpanel7/firmware.bin
pio run -t upload        # flash over the USB-C port
pio device monitor       # serial monitor, 115200 baud
```

In WSL: `tools/build.sh` (PlatformIO in `/opt/pio`).

## What the display shows

A bench screen, not the operator UI: link state box (green OK, orange input fault, red lost, grey no
panel), the 12 buttons (green = active, B0 E-stop red = active), the five selector positions (`--` =
invalid), the handwheel count and the link counters. Touch anywhere: a blue dot follows the finger and
the coordinates are shown. While the link is down no input is shown as active.

If the screen stays dark, the serial monitor still works: it prints `Display: on` or the reason the
display did not start.

## What the serial monitor shows

At start the PSRAM size, the PCA9557 start sequence result, an I2C scan (expected: `0x18` PCA9557,
`0x42` operator panel, `0x5D` GT911 touch) and the settings and grblHAL link state
(`settings: OK, grbl: no UART pins`). Then once a second:

```
PANEL OK   frames 1234 | btn B11..B0 000000000001 | axis 1 mode 3 feed 5 step 2 spindle 9 | mpg 120 | flags 0x00 | lost 0 crc 0 rd_err 0 | touches 3 last 412,240
```

- `PANEL OK` / `PANEL LOST`: link state (same rules as the 3.5" pendant).
- `btn`: B11 on the left, B0 (E-stop, 1 = active) on the right.
- `--` for a selector: invalid position (between positions, or the MCP23017 not readable).
- `flags`: 0x01 starting, 0x02 input fault.
- `touches`: touches since start and the last touch point.
- Send `s` to scan the bus again.

## Code layout

| Folder | What | Warnings |
|---|---|---|
| `src/` | ESP32 code: board, bench screen, panel I2C reader, `Port/` (IUart on the ESP32 UART driver, start of settings and GrblComm) | `-Wall -Wextra -Wshadow -Werror` |
| `lib/PendantLogic/` | SmartPendant `Application/` files, **byte for byte** | as SmartPendant (no `-Werror`) |
| `lib/DevCore/` | SmartPendant `DevCore/` files byte for byte (AppTask, Result, IUart, Decimal32, Crc32), the FreeRTOS wrapper ported to ESP-IDF, and ESP32 versions of `DevCfg*.h`, `Platform.*`, `Libraries/Eeprom24.*` | as SmartPendant |

`src/` includes the SmartPendant headers only through `src/Port/PendantLogic.h`, which turns off the
warnings those headers don't meet.

ESP32 port notes:
- **Tasks**: DevCore's `AppTask` unchanged on ESP-IDF's FreeRTOS. Stack sizes are in bytes
  (`lib/DevCore/DevCfgUsr.h`). All AppTask tasks run on core 0; the Arduino loop (LVGL, the screen)
  on core 1, so drawing never delays the machine link. No DevCore watchdog task: ESP-IDF's task
  watchdog.
- **Settings**: SmartPendant's `NVM.cpp` unchanged, over an emulated 24xx256 EEPROM in NVS
  (`lib/DevCore/Libraries/Eeprom24.*`): one blob per written page, 12 bytes each; 37 settings take 74
  blobs. The setting IDs and defaults are SmartPendant's. First start: "Some parameters set to
  default" (serial: `settings: defaults written`), then `settings: OK`.
- **MPG_EN pin**: GrblComm's "pin" control modes need a pin the board doesn't have yet; the write does
  nothing (`lib/DevCore/Platform.h`). Use the software command mode (`TX_CONTROL`).
- **[SMARTPENDANT:BOOTLOADER]** host command: restarts the ESP32 (there is no bootloader to enter).

## Open item: grblHAL UART pins

From the V3.0 schematic (`Eagle_SCH&PCB/V3.0` in Elecrow's repository): the only free GPIO is IO38
(GPIO_D connector); IO43/IO44 (UART connector) are also the USB-C CH340 port (470 ohm series
resistors). Options: A) the UART connector (no soldering; boot text reaches the controller, no serial
monitor while connected); B) IO38 (RX) + IO18 (TX, wire to the IO18 side of R12, speaker unused; check
R57 is not fitted, it links IO38 to the touch INT line). Set `MachineLink::GRBL_TX_PIN/GRBL_RX_PIN`
once decided; until then the UART is never started.

## Tests

`test/host/run.sh` (Linux/WSL), under ASan/UBSan:
- the panel reader against the panel's real sender and I2C queue (`../PanelMCU/App/link.c`,
  `i2c_queue.c`) through a simulated bus with cut-short and lost reads, a pulled wire and a stalled
  reader;
- the settings storage: the ESP32 `Eeprom24` over a simulated NVS (page boundaries, erased reads,
  errors), then the unchanged `NVM.cpp` over it (first start, changes surviving a restart, a failed
  write, power lost before the commit, a read error at start).

The shared logic is tested by SmartPendant's own host tests (`python3 Tests/host/run.py` there).

## Shared files

Every file in `lib/PendantLogic/` and the DevCore files listed above are copies of the SmartPendant
files of the same name; `../SmartPendant/tools/check_shared.sh` compares them (23 files). Change them
in SmartPendant first, run its host tests, then copy.
