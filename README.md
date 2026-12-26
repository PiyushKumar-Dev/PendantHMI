# PendantHMI

ESP32-S3 firmware of the 7" pendant: ELECROW CrowPanel 7.0" HMI (DIS08070H, ESP32-S3-WROOM-1-N4R8).
It replaces the SmartPendant board (STM32F411 + 3.5" screen); the operator panel stays the PanelMCU
BlackPill, read over I2C (pin map P5).

**Status: bring-up.** This version reads the operator panel over I2C and shows its state on the 7"
display (a bench screen with a touch test) and on the USB serial port. It does not talk to the grblHAL
controller. The machine logic (GrblComm, PanelCtrl, program sender) and the operator screens follow
phase by phase, as in the ESP32 spec document.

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

At start the PSRAM size, the PCA9557 start sequence result and an I2C scan (expected: `0x18` PCA9557,
`0x42` operator panel, `0x5D` GT911 touch). Then once a second:

```
PANEL OK   frames 1234 | btn B11..B0 000000000001 | axis 1 mode 3 feed 5 step 2 spindle 9 | mpg 120 | flags 0x00 | lost 0 crc 0 rd_err 0 | touches 3 last 412,240
```

- `PANEL OK` / `PANEL LOST`: link state (same rules as the 3.5" pendant).
- `btn`: B11 on the left, B0 (E-stop, 1 = active) on the right.
- `--` for a selector: invalid position (between positions, or the MCP23017 not readable).
- `flags`: 0x01 starting, 0x02 input fault.
- `touches`: touches since start and the last touch point.
- Send `s` to scan the bus again.

## Tests

`test/host/run.sh` (Linux/WSL) runs the reader against the panel's real sender and I2C queue
(`../PanelMCU/App/link.c`, `i2c_queue.c`) through a simulated bus with cut-short and lost reads, a
pulled wire and a stalled reader, under ASan/UBSan.

## Shared files

`src/PanelLink/PanelProtocol.h`, `PanelLinkCore.h` and `PanelLinkCore.cpp` are copies of the
SmartPendant files of the same name; `../SmartPendant/tools/check_shared.sh` compares them.
