# PendantHMI

ESP32-S3 firmware of the 7" pendant: ELECROW CrowPanel 7.0" HMI (DIS08070H, ESP32-S3-WROOM-1-N4R8).
It replaces the SmartPendant board (STM32F411 + 3.5" screen); the operator panel stays the PanelMCU
BlackPill, read over I2C (pin map P5).

**Status: panel logic and grblHAL link (bench).** This version reads the operator panel over I2C and
runs the 3.5" pendant's panel logic on it (PanelCtrl through its machine adapter to GrblComm), in a
task of its own. It shows the state on the 7" display (a bench screen with a touch test) and on the
USB serial port. The first operator screen (Machine: positions, state, touch buttons for the panel
functions) is in. The pendant logic (GrblComm, FramedUart, Little-C, NVM, PanelLinkCore, PanelCtrl)
is compiled in unchanged; the settings are stored in ESP32 flash. **Nothing is sent to the grblHAL
controller until the owner sends `g` in the serial monitor**; before that the panel inputs and the
touch buttons do nothing. Program sender and the other operator screens follow phase by phase, as
in the ESP32 spec document.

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

Three screens; the buttons at the top right switch between them (Machine: SETUP, TEST; the others:
MACHINE).

**Machine** (shown at start):
- header: controller state (grey `OFF` until `g`, green Idle, blue Run/Jog/Home, orange
  Hold/Door/Tool, red Alarm) and the panel link (`E-STOP` in red while the panel E-stop is pressed);
- left: the axis positions as the controller reports them, units and control, the overrides, the
  panel Mode and Axis selectors, and the panel message;
- right: touch buttons. They do what the panel buttons do, with every panel rule (approved
  2026-12-28; `src/Port/TouchInput.h`):

| Button | Touch |
|---|---|
| E-STOP | **none**: physical only |
| FEED HOLD, RESET | always (once `g` started the link), also while the panel link is down |
| CYCLE START | asks "Start the cycle?"; YES starts. The question closes after 10 s. |
| JOG -, JOG + | Mode selector on Jog, axis from the Axis selector; moves **only while held** |
| RAPID | held with a jog button: rapid jog, as on the panel |
| LUBE, TOOL DECL | held, with the panel's limits (Lube idle only, Declamp in Jog mode with the spindle stopped) |
| COOLANT, OPT STOP, BLOCK DEL | a tap flips the switch; the button shows the controller's ON/OFF |

  - Everything but FEED HOLD and RESET is greyed out while the panel link isn't UP: the screen
    can't know the E-stop then.
  - Stop wins: a start pressed in the same 10 ms as a stop (touch or panel) is dropped, and a held
    touch jog needs a new press after a stop.
  - A switch has two places, like a staircase light: the panel switch and the touch tap each flip
    it.
  - If the screen task doesn't report the touch for 150 ms, held buttons count as released (the
    jog stops; holding on doesn't restart it, press again).

**Settings** (SETUP): the settings of the 3.5" pendant's General tab that the ESP32 uses, same names
and limits. Tap a row: MPG request, baud rate, transport, Operator panel and Panel takes control go
to the next value; the others open a number keyboard (a value out of range is refused, the limits
are shown). Baud rate and transport apply when the link starts (`(reboot)` while the stored value
differs from the running one); frame attempts and the ack timeout apply at once; the panel settings
within a second. Each change is one flash write. Use **Transport: Framed** for the controller's
framed plugin (the same as `f` in the serial monitor).

**Panel test**: a bench screen, not the operator UI: link state box (green OK, orange input fault, red lost, grey no
panel), the 12 buttons (green = active, B0 E-stop red = active), the five selector positions (`--` =
invalid), the handwheel count and the link counters. Touch anywhere: a blue dot follows the finger and
the coordinates are shown. While the link is down no input is shown as active.

If the screen stays dark, the serial monitor still works: it prints `Display: on` or the reason the
display did not start. After `Display: on` it prints `LVGL memory: ... used`; above about 85 % the
screens need a bigger `LV_MEM_SIZE` (`include/lv_conf.h`, 128 kB).

## What the serial monitor shows

At start the PSRAM size, the PCA9557 start sequence result, an I2C scan (expected: `0x18` PCA9557,
`0x42` operator panel, `0x5D` GT911 touch) and the settings and grblHAL link state
(`settings: OK, transport: plain, grbl: link off (send g)`). Then once a second:

```
PANEL OK   frames 1234 | btn B11..B0 000000000001 | axis 1 mode 3 feed 5 step 2 spindle 9 | mpg 120 | flags 0x00 | lost 0 crc 0 rd_err 0 | touches 3 last 412,240 | grbl: link off (send g) | -
```

- `PANEL OK` / `PANEL LOST`: link state (same rules as the 3.5" pendant).
- `btn`: B11 on the left, B0 (E-stop, 1 = active) on the right.
- `--` for a selector: invalid position (between positions, or the MCP23017 not readable).
- `flags`: 0x01 starting, 0x02 input fault.
- `touches`: touches since start and the last touch point.
- Then the grblHAL state (`grbl: link off (send g)` until started, then GrblComm's state name) and
  the panel message (`-` if none).
- `tdrop`: touch presses dropped (link down, or a stop in the same cycle); `tstale`: panel cycles
  with a held touch button whose state came late (the screen was busy).

Commands (one letter, no Enter needed):

| Send | Does |
|---|---|
| `s` | scan the I2C bus again |
| `g` | start the grblHAL link (UART1, below). Once per boot. |
| `f` | store transport **framed** (the controller has the framed transport plugin) |
| `p` | store transport plain (the default) |

`f`/`p` apply at the next `g`; once the link runs, after a reboot. They are stored in flash.

## Code layout

| Folder | What | Warnings |
|---|---|---|
| `src/` | ESP32 code: board, screens (`Ui/`), panel I2C reader, `Port/` (IUart on the ESP32 UART driver, settings and grblHAL link start, panel task, machine adapter, touch buttons) | `-Wall -Wextra -Wshadow -Werror` |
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
- **MPG_EN pin**: the board has none to spare; the pin write does nothing
  (`lib/DevCore/Platform.h`). Control goes by the software command (0x8B): the default `TX_CONTROL`
  (pin and command) and "command" both send it.
- **Panel task** (`src/Port/PanelTask.*`): SmartPendant's PanelLink task with I2C in place of the
  UART. Every 5 ms the panel read, every 10 ms PanelCtrl, every second the panel settings. PanelCtrl
  runs only once the grblHAL link is started. No screen claims the handwheel yet.
- **Machine adapter** (`src/Port/PanelMachine.*`): SmartPendant's `PanelMachine` without its screen
  parts: no Program Sender yet (never "program running"), Cycle Start is the real-time cycle start.
- **I2C bus**: the panel task (core 0) and the touch reads (core 1) share Wire. Wire's own lock
  covers a transfer, not the reads after it, so every user holds `Crowpanel7::BusLock()` for a whole
  transaction.
- **[SMARTPENDANT:BOOTLOADER]** host command: restarts the ESP32 (there is no bootloader to enter).

## grblHAL link: Option B

Decided 2026-12-28 (Option A, the UART connector, would take the USB serial monitor). From the V3.0
schematic (`Eagle_SCH&PCB/V3.0` in Elecrow's repository), UART1, 115200 baud, 3.3 V:

| ESP32 board | Net | Controller (T41U5XBE, MPG/DRO serial) |
|---|---|---|
| IO38: GPIO_D connector J7 pin 1 | IO38_D | TX |
| IO18: a pad of R12 | IO18_I2S_LRCLK | RX |
| GND: J7 pin 4 | GND | GND |

- IO38 is the only free GPIO. **R57 (10K, marked NC) must not be fitted**: it would join IO38 to the
  touch INT line. Check on the board before wiring.
- IO18 drives the speaker amplifier's LRCLK through R12 (0R). Nothing is removed: R12 is a 0 ohm
  link, so both its pads are IO18 and the wire goes on either (pin 2 is the IO18 side, should R12
  ever be taken off). The amplifier only sees the UART signal (no sound is used).
- IO43/IO44 (UART connector) stay the USB-C CH340 port: the serial monitor keeps working.

Pins: `src/Port/MachineLink.h`.

## Tests

`test/host/run.sh` (Linux/WSL), under ASan/UBSan:
- the touch buttons: `TouchMerge` into the real `PanelCtrl` against a fake machine (hold to jog, a
  late screen, link down, E-stop, stop wins, staircase switches, presses before the start, and a
  random run that checks no jog line goes out without a fresh held press);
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
