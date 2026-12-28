# CLAUDE.md

ESP32-S3 firmware of the 7" pendant (ELECROW CrowPanel DIS08070H). See README.md first.

## Commands (WSL, distro Ubuntu-CNC)
- Build: `tools/build.sh` (PlatformIO in /opt/pio). Warnings in `src/` are errors.
- Host tests: `test/host/run.sh` (needs ../PanelMCU).
- Shared files: `../SmartPendant/tools/check_shared.sh`.

## Rules
- grblHAL firmware is never modified. This firmware sends nothing to the controller unless the
  current phase says so; never send anything to a real controller from a tool.
- Never flash a board and never run anything that moves a machine. Bench and machine steps go into
  ../SmartPendant/docs/TEST_PLAN.md for the owner.
- Nothing is safety-rated. Never let an invalid selector, stale frame or lost link produce motion.
- Every pin number comes from the board schematic or datasheet, never from memory; mark unconfirmed ones.
- `lib/PendantLogic/*` and the DevCore files named in README "Code layout" are byte-for-byte copies of
  SmartPendant files: edit SmartPendant first, run its host tests, copy, run check_shared.sh. ESP32
  differences go in `lib/DevCore` (DevCfg*.h, Platform.*, Eeprom24.*, FreeRtosWrapper) or `src/Port`.
- Stack sizes of AppTask tasks are in bytes (ESP-IDF), not words.
- grblHAL UART: Option B (README), IO18 TX / IO38 RX. The link starts only on the owner's `g`
  command (`MachineLink::StartGrbl()`): never start it from boot code or a timer, and never let the
  panel logic run before it. Board I2C users hold `Crowpanel7::BusLock()` for the whole transaction.
- Touch machine buttons go only through `TouchInput`/`TouchMerge` into PanelCtrl's snapshot (rules in
  `src/Port/TouchInput.h`): never call GrblComm or PanelMachine from a screen for motion, and never
  add a touch E-stop. After a change there run `test/host/run.sh` and break a rule on purpose once.
- Code style as in ../SmartPendant/CLAUDE.md: `// ***` banner before every function, `u` suffixes,
  uint32_t statistics counters, `new(std::nothrow)`.
- No Claude co-author line in commits. Push only when the owner asks.
