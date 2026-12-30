# PendantHMI

ESP32-S3 firmware of the 7" pendant: ELECROW CrowPanel 7.0" HMI (DIS08070H, ESP32-S3-WROOM-1-N4R8).
It replaces the SmartPendant board (STM32F411 + 3.5" screen); the operator panel stays the PanelMCU
BlackPill, read over I2C (pin map P5).

**Status: panel logic and grblHAL link (bench).** This version reads the operator panel over I2C and
runs the 3.5" pendant's panel logic on it (PanelCtrl through its machine adapter to GrblComm), in a
task of its own. It shows the state on the 7" display (a bench screen with a touch test) and on the
USB serial port. The operator UI is being ported from the 3.5" pendant, every screen with all its
functions plus I/O status pages (owner, 2026-12-31; plan and progress: "Screens port" below). Phases 0
to 3 are in: the frame (page header, status box, soft buttons, message box, value box, menu), the 7
pendant buttons P1-P7 working as the 3.5" buttons, the MPG page (jog with the panel handwheel,
positions, spindle), the GCODE SENDER page (programs from the SD card), the OVERRIDE page and the
POWER FEED page; the other pages are
stand-ins until their phase. The pendant logic (GrblComm, FramedUart, Little-C, NVM, PanelLinkCore, PanelCtrl)
is compiled in unchanged; the settings are stored in ESP32 flash. **Nothing is sent to the grblHAL
controller until the owner sends `g` in the serial monitor**; before that the panel inputs do nothing.
Panel protocol VER 2 (19 buttons, with the pendant buttons P1-P7): needs PanelMCU 0.2. The SD card is
read only: listed with `d`, programs loaded by the GCODE SENDER page. What this version can't do: `../SmartPendant/docs/LIMITATIONS.md` section 4a.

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

From nothing to a flashed board (details and the panel firmware: `../SmartPendant/docs/BUILD_FLASH.md`
sections 2.1, 7 and 8):

1. Clone the three repositories side by side: `SmartPendant/`, `PanelMCU/`, `PendantHMI/`.
2. Install PlatformIO (VS Code extension, or `pip install platformio` in a venv; `tools/build.sh`
   expects `/opt/pio`, set `PIO` for another path). The first build downloads espressif32 9.0.0 and
   LVGL 9.1.0 (`platformio.ini` pins the versions).
3. Build and check:

```
tools/build.sh                           # or: pio run. "warnings in src/: 0" is required
test/host/run.sh                         # host tests (Linux/WSL, needs ../PanelMCU)
../SmartPendant/tools/check_shared.sh    # lib/PendantLogic identical to SmartPendant
```

4. Flash over the board's USB-C port: `pio run -t upload`, or merge the three images into one file
   and write it at 0x0 (BUILD_FLASH.md section 2.1 and 7).
5. Serial monitor at 115200 baud (`pio device monitor`), press RESET: the lines of "What the serial
   monitor shows" below.
6. Flash the panel BlackPill with PanelMCU 0.2, pin map P5 (`-DPANEL_PINMAP_P5=ON`), and wire it as
   below.

## What the display shows

**Operator UI** (shown at start, `src/Ui/Frame.*`), the layout of the 3.5" pendant on 800 x 480:
- **header**: the page name between `<` and `>`. `<`/`>` (or Side Left Up P3 / Side Right Up P5)
  move one page, no wrap; a tap on the name opens the list of pages. Pages: MPG, OVERRIDE, POWER
  FEED, ROTARY TABLE (not on a lathe), GCODE SENDER, GCODE GENERATOR, PROBE (mill only), SETTINGS,
  then I/O. Until the controller reports its mode of operation, ROTARY TABLE is shown and PROBE is not
  (as on the 3.5" pendant).
- **status box**: the controller state (`OFF` until `g`), its status or the panel message (`grblHAL
  link off (send g)` until `g`), the panel link or mode on the top line (yellow; green while UP with
  real inputs), the controller's pins (red), and the **MPG** button (USR, P7).
- **soft buttons** (Face Left P1, Face Right P2, or touch): the page's, else Run/Hold and
  Stop/Reset/Unlock; a middle button (touch only, as on the 3.5") where a page has one. Since phase 1
  Run/Hold, Stop/Reset/Unlock and MPG (take/release control) send their commands, as on the 3.5"
  pendant; before `g` they do nothing.
- **MPG** page (`src/Ui/MpgPage.*`, the 3.5" jog screen): a row per axis with its position and `<0>`
  (zero). The first tap on a position picks the axis (green border); a tap on the picked one opens the
  value box to set its position. On a lathe the X name is the Radius/Diameter button. Four scale
  buttons: the MPG feeds of the settings (metric, imperial or rotary), 1/10/100/1000 rpm with the
  spindle picked. Spindle: a tap picks it (and resets a speed override that isn't 100 %), then the
  knob changes the speed (sent at once while it runs); CW/CCW and START/STOP. Home in the middle when
  the controller has homing enabled. `<0>`, X mode and the spindle buttons only while in control and
  Idle or Jog. **The handwheel jogs the picked axis only with the panel Mode selector on MPG** (the
  panel passes the clicks to the page after its own MPG has stopped); with no axis picked, or in any
  other panel mode, the wheel moves nothing from this page. Knob clicks never jog. Each page shown
  starts with no axis picked.
- **GCODE SENDER** page (`src/Ui/SenderPage.*`, the 3.5" Program Sender; streaming and loading in
  `src/Logic/ProgramStream.*`, host-tested): **Open** (middle) lists the program files of the SD
  card's root folder (`.nc*`, `.gc*`, `.tap`, 32 at most, `-- Too many files! --` past that); Select
  loads the file. A program up to 256 kB is kept in memory (blue selector, the knob moves the
  selection); a bigger one is checked first (`CHECKING PROGRAM`: a line over 80 characters refuses
  it) and streamed from the card (red selector). Program line numbers are removed; each line is sent
  with its position as `N`, one line at a time, the next only after `ok`, between `;$PROGRAM=START`
  and `;$PROGRAM=END`. **Run** only from the first line, in control, Idle, with the controller's
  status OK; otherwise the frame's Run/Hold. While it runs: the selector follows the line the
  controller reports executing (filled) or, without line numbers in `$10`, the line sent next
  (frame); the knob changes the FEED or SPEED override (tap to choose, green); F and M toggle flood
  and mist; Open and the page change are off. Any answer but `ok`, a read error or a long line stops
  it with `PROGRAM STOPPED` (no end marker). A manual tool change (M6) is acknowledged once, nothing
  is sent in Tool. **Stop** stops streaming, then the frame's Stop/Reset/Unlock. Leaving the page
  stops streaming. The panel's Cycle Start on this page in Idle is Run, elsewhere the real-time cycle
  start (as on the 3.5").
- **OVERRIDE** page (`src/Ui/OverridePage.*`, the 3.5" Override Control; knob steps in
  `src/Logic/OverrideKnob.*`, host-tested): the axis positions; FEED and SPEED show the controller's
  overrides, tap one to choose it (green; none at first), then the knob changes it: one real-time
  step per period, coarse (10 %) while more than 10 clicks are left, then fine (1 %). **100%** resets
  that override; FLOOD and MIST toggle the coolant (green text when on). Before the link runs
  (`g`) nothing is sent and knob clicks are dropped. The soft buttons are the frame's Run/Hold and
  Stop/Reset/Unlock.
- **POWER FEED** page (`src/Ui/PowerFeedPage.*`, the 3.5" Delay Control; logic in
  `src/Logic/PowerFeed.*`, host-tested): a row per axis with the target (tap to choose it: green;
  yellow while it differs from the position, otherwise red), the position and the difference; on a
  lathe X shows Radius or Diameter. The scale buttons (0.001/0.01/0.1 mm or 0.0001/0.001/0.01 inch)
  set how much a knob click changes the chosen target; FEED (tap it: green) is changed by the knob,
  1 to 10000 in the report feed units, 300 at start. In Idle: **Go!** sends one absolute jog of X, Y
  and Z to their targets at that feed, **Current** sets the chosen target to the axis position;
  otherwise the frame's Run/Hold and Stop/Reset/Unlock. Targets are set to the positions at start,
  after the controller settings change and when a jog ends (Jog to Idle). Before the link runs
  nothing is sent.
- after an NVM error at start: the NVM ERROR message on the SETTINGS page, as on the 3.5" pendant.
- each page not ported yet shows its name, its phase, the last pendant button event and the knob
  count. The **I/O** page also has a bench menu: message box test, value box tests (number, list),
  and the bench screens below (Machine, Panel test, link Settings).

The bench screens (from the I/O page menu): Machine (SETUP, PAGES back to the operator UI), Settings
and Panel test (MACHINE).

**Machine**:
- header: controller state (grey `OFF` until `g`, green Idle, blue Run/Jog/Home, orange
  Hold/Door/Tool, red Alarm) and the panel link (`E-STOP` in red while the panel E-stop is pressed);
- left: the axis positions as the controller reports them, units and control, the overrides, the
  panel Mode and Axis selectors, and the panel message;
- right: one indicator per panel button (FEED HOLD, RESET, CYCLE START, JOG -, JOG +, RAPID,
  COOLANT, OPT STOP, BLOCK DEL, LUBE, TOOL DECL), lit while the panel button is pressed (newest
  frame, only while the panel link is UP). COOLANT, OPT STOP and BLOCK DEL show the controller's
  ON/OFF once its state is known. The indicators can't be tapped: the screen shows the state only,
  every machine input comes from the operator panel (owner's team, 2026-12-30).

**Settings** (SETUP): the settings of the 3.5" pendant's General tab that the ESP32 uses, same names
and limits. Tap a row: MPG request, baud rate, transport, Operator panel and Panel takes control go
to the next value; the others open a number keyboard (a value out of range is refused, the limits
are shown). Baud rate and transport apply when the link starts (`(reboot)` while the stored value
differs from the running one); frame attempts and the ack timeout apply at once; the panel settings
within a second. Each change is one flash write. Use **Transport: Framed** for the controller's
framed plugin (the same as `f` in the serial monitor).

**Panel test**: a bench screen, not the operator UI: link state box (green OK, orange input fault, red lost, grey no
panel), the 19 buttons (green = active, B0 E-stop red = active; the third row B12-B18 is the pendant buttons P1-P7), the five selector positions (`--` =
invalid), the handwheel count and the link counters. Touch anywhere: a blue dot follows the finger and
the coordinates are shown. While the link is down no input is shown as active.

If the screen stays dark, the serial monitor still works: it prints `Display: on` or the reason the
display did not start. After `Display: on` it prints `LVGL memory: ... used`; above about 85 % the
screens need a bigger `LV_MEM_SIZE` (`include/lv_conf.h`, 128 kB).

## Screens port

Owner, 2026-12-31: every screen of the 3.5" pendant with all its functions, plus one or two pages for
the state of the inputs and outputs; the 7 pendant buttons do what they do on the 3.5" pendant. Plan
agreed 2026-12-31, one phase at a time (each: 0 warnings, host tests, TEST_PLAN steps, a new image):

| Phase | What | State |
|---|---|---|
| 0 | Frame: page header, status box, soft buttons, message box, value box, menu; pendant buttons P1-P7; handwheel as the UI knob | **done** |
| 1 | MPG page (DirectControl): jog/DRO, the screen's wheel claim; frame commands on | **done** |
| 2 | GCODE SENDER (Program Sender) with the SD card; the panel's Cycle Start and "program running" | **done** |
| 3 | OVERRIDE, POWER FEED | **done** |
| 4 | SETTINGS (General, MPG, Probe, Info) | |
| 5 | PROBE (its logic moved to a host-tested class first) | |
| 6 | GCODE GENERATOR (scripts in /Scripts) | |
| 7 | ROTARY TABLE (mill) | |
| 8 | I/O pages: panel inputs B0-B18, selectors, handwheel, the controller's `Pn:` signals; outputs (spindle, coolant, Lube/Declamp, state). The bench Machine and Panel test screens merge into them | |

Pendant buttons (owner and sir, 2026-12-31; `src/Ui/Keys.h`):

| Panel | BlackPill | 3.5" button | Does |
|---|---|---|---|
| P1 | PA7 | Face Left | left soft button (Run/Hold, Ok, Select, Continue) |
| P2 | PB0 | Face Right | right soft button (Stop/Reset/Unlock, Cancel) |
| P3 | PB1 | Side Left Up | previous page |
| P4 | PA15 | Side Left Down | previous tab (Probe, Settings) |
| P5 | PB4 | Side Right Up | next page |
| P6 | PB5 | Side Right Down | next tab (Probe, Settings) |
| P7 | PA9 | USR | MPG button: take/release control |

How the buttons are read (`Keys`): a press is a press counter that advanced in the confirmed view
(two frames agree), a release is the level low there; several presses between two reads give a press
and a release each, at most 4. While the panel link is not UP, or the panel still settles after a
reset, no button event is given and a held button is released without action; after that the
counters are taken as they are (a held button needs a new press). An input fault (the missing
MCP23017) does not stop the buttons: they are BlackPill pins, and Face Right is a stop; PanelCtrl
still blocks panel motion on a fault. Events go to the newest
handler that registered for the button, as the 3.5" InputDrv does (a message or value box takes all
buttons, a menu takes Face Left/Right). The knob is PanelCtrl's knob count (whole detents, only with
the panel UP and a valid Mode selector other than MPG, and only after `g`); knob clicks never move
the machine. Touch does what the buttons do; on the 7" a tap on a menu row also selects it (the
3.5" rows can't be touched). The value box is the 3.5" one: scale 1/10/100, - and +, knob, Ok/Cancel
(no number keyboard).

## What the serial monitor shows

At start the PSRAM size, the PCA9557 start sequence result, an I2C scan (expected: `0x18` PCA9557,
`0x42` operator panel, `0x5D` GT911 touch), the SD card (`SD: SDHC, 15193 MB, 2 MB used` or
`SD: no card(or not readable)`) and the settings and grblHAL link state
(`settings: OK, transport: plain, grbl: link off (send g)`). Then once a second:

```
PANEL OK   frames 1234 | btn B11..B0 000000000001 P7..P1 0000000 | axis 1 mode 3 feed 5 step 2 spindle 9 | mpg 120 | flags 0x00 | lost 0 crc 0 rd_err 0 | touches 3 last 412,240 | grbl: link off (send g) | -
```

- `PANEL OK` / `PANEL LOST`: link state (same rules as the 3.5" pendant).
- `btn`: B11 on the left, B0 (E-stop, 1 = active) on the right; then the pendant buttons P7 ... P1.
- `--` for a selector: invalid position (between positions, or the MCP23017 not readable).
- `flags`: 0x01 starting, 0x02 input fault.
- `touches`: touches since start and the last touch point.
- Then the grblHAL state (`grbl: link off (send g)` until started, then GrblComm's state name) and
  the panel message (`-` if none).

Commands (one letter, no Enter needed):

| Send | Does |
|---|---|
| `s` | scan the I2C bus again |
| `g` | start the grblHAL link (UART1, below). Once per boot. |
| `f` | store transport **framed** (the controller has the framed transport plugin) |
| `p` | store transport plain (the default) |
| `d` | SD card: type and size, then the root folder and `/Scripts` (at most 40 entries each). Mounts the card again if it was put in after start. |

`f`/`p` apply at the next `g`; once the link runs, after a reboot. They are stored in flash.

## Code layout

| Folder | What | Warnings |
|---|---|---|
| `src/` | ESP32 code: board (`Board/`: display, touch, expander, SD card), operator UI and screens (`Ui/`: Frame, pages, Keys/Input, MsgBox, ValueBox, MenuList, bench screens), screen logic moved out for host tests (`Logic/`: MpgJog, ProgramStream, TextLines, OverrideKnob, PowerFeed), panel I2C reader, `Port/` (IUart on the ESP32 UART driver, settings and grblHAL link start, panel task, machine adapter, SD program file) | `-Wall -Wextra -Wshadow -Werror` |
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
  runs only once the grblHAL link is started. It publishes PanelCtrl's knob count (`GetKnob()`) and
  wheel motion (`GetWheel()`) for the UI, and passes the MPG page's wheel claim (`ClaimWheel()`) to
  PanelCtrl, as SmartPendant's PanelLink does with InputDrv's.
- **Machine adapter** (`src/Port/PanelMachine.*`): SmartPendant's `PanelMachine`. "Program
  running" is the GCODE SENDER page's (an atomic it sets before Run, so the panel sends no line once
  a program may start); Cycle Start is a request the frame carries out in the loop task within one
  UI period (100 ms): Run on the GCODE SENDER page in Idle, otherwise the real-time cycle start.
- **I2C bus**: the panel task (core 0) and the touch reads (core 1) share Wire. Wire's own lock
  covers a transfer, not the reads after it, so every user holds `Crowpanel7::BusLock()` for a whole
  transaction.
- **[SMARTPENDANT:BOOTLOADER]** host command: restarts the ESP32 (there is no bootloader to enter).

## SD card

The card is mounted at start, listed with `d`, mounted again by Open on the GCODE SENDER page (a card
put in later is found), and read by it (`src/Port/SdProgramFile.*`: files of the root folder).
**Read only**: nothing writes, formats or deletes on the card. Pins from the V3.0 schematic (part SD1,
SPI mode, `src/Board/SdCard.h`):

| Signal | ESP32 | Net |
|---|---|---|
| CS | IO10 | IO10_TF_CS (10K pull-up R67) |
| MOSI | IO11 | IO11_TF_SPI_MOSI/TP_DIN (10K pull-up R23) |
| SCLK | IO12 | IO12_TF_CLK/TP_CLK |
| MISO | IO13 | IO13_TF_SPI_MISO/TP_OUT (10K pull-up R24) |

FSPI host, 4 MHz (the SD library's default). Use a FAT32-formatted card.

## grblHAL link: Option B

Decided 2026-12-28 (Option A, the UART connector, would take the USB serial monitor). From the V3.0
schematic (`Eagle_SCH&PCB/V3.0` in Elecrow's repository), UART1, 115200 baud, 3.3 V:

| ESP32 board | Net | Controller: Teensy 4.1 on the T41U5XBE, 3-pin "Serial" header |
|---|---|---|
| IO38 (RX): GPIO_D connector J7 pin 1 | IO38_D | Teensy pin 1 (TX) |
| IO18 (TX): a pad of R12 | IO18_I2S_LRCLK | Teensy pin 0 (RX) |
| GND: J7 pin 4 | GND | GND |

Controller pins from the owner's team (2026-12-30): pin 0 RX, pin 1 TX, GND. The Teensy 4.1 is
3.3 V, the same as the ESP32: no level shifter.

- IO38 is the only free GPIO. **R57 (10K, marked NC) must not be fitted**: it would join IO38 to the
  touch INT line. Check on the board before wiring.
- IO18 drives the speaker amplifier's LRCLK through R12 (0R). Nothing is removed: R12 is a 0 ohm
  link, so both its pads are IO18 and the wire goes on either (pin 2 is the IO18 side, should R12
  ever be taken off). The amplifier only sees the UART signal (no sound is used).
- IO43/IO44 (UART connector) stay the USB-C CH340 port: the serial monitor keeps working.

Pins: `src/Port/MachineLink.h`.

## Tests

`test/host/run.sh` (Linux/WSL), under ASan/UBSan:
- the panel reader against the panel's real sender and I2C queue (`../PanelMCU/App/link.c`,
  `i2c_queue.c`) through a simulated bus with cut-short and lost reads, a pulled wire and a stalled
  reader;
- the settings storage: the ESP32 `Eeprom24` over a simulated NVS (page boundaries, erased reads,
  errors), then the unchanged `NVM.cpp` over it (first start, changes surviving a restart, a failed
  write, power lost before the commit, a read error at start);
- the pendant buttons (`src/Ui/Keys.*`): the map, presses only from the confirmed view, quick and
  multiple clicks, the click limit, the counter wrap, the other panel buttons ignored, cancel on a
  lost link, a new link generation and a settling panel (not on an input fault), and a random test against
  a model of the buttons (seeds 1, 2, 3, 7, 42, 99);
- the handwheel jog of the MPG page (`src/Logic/MpgJog.*`, the 3.5" jog arithmetic): no axis or not
  passed - no jog, pending clicks dropped when the panel stops passing, the feed on a new direction
  and from the wheel speed, lathe X inverted, "Match machine speed limits" (allowance, its cap, the
  pending limit), 64-bit feed math, a failed jog dropping its clicks, one axis per tick, the click
  speed, and a random test (seeds 1, 2, 3, 7, 42, 99);
- the GCODE SENDER (`src/Logic/ProgramStream.*`, `TextLines.*`) against the real GrblComm, with
  SmartPendant's host stubs: SmartPendant's sender, line number and tool change scenarios (one line
  in flight, every answer, Run conditions, `N` words, the markers, the selection following `Ln:` or
  the line sent, a streamed program with read errors on either file position, M6), the loading
  (in memory, streamed, lines over 80 characters, read errors, a file gone), the file list, the
  knob (selection, overrides) and the text box rules.
- the OVERRIDE knob steps (`src/Logic/OverrideKnob.*`: coarse/fine thresholds, one step per period,
  both overrides, Clear) and POWER FEED (`src/Logic/PowerFeed.*`: Setup, knob and scale, target and
  feed limits, the Go jog text in mm, inch and with two axes, Current, not Idle or not in control,
  the end of a jog against Run or Hold to Idle) against the real GrblComm.

The shared logic is tested by SmartPendant's own host tests (`python3 Tests/host/run.py` there).

## Shared files

Every file in `lib/PendantLogic/` and the DevCore files listed above are copies of the SmartPendant
files of the same name; `../SmartPendant/tools/check_shared.sh` compares them (23 files). Change them
in SmartPendant first, run its host tests, then copy.
