//******************************************************************************
//  @file touch_input.cpp
//
//  @details Host test: screen touch buttons through TouchMerge into the real
//           PanelCtrl, against a fake machine that records what is sent
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

#include "TouchInput.h"
#include "PanelCtrl.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static int failures = 0;

// *****************************************************************************
// ***   Global: Check   *******************************************************
// *****************************************************************************
static void Check(bool ok, const char* what, int line)
{
  if(!ok)
  {
    printf("FAIL line %d: %s\n", line, what);
    failures++;
  }
}
#define CHECK(x) Check((x), #x, __LINE__)

// *****************************************************************************
// ***   FakeMachine - IDLE, in control, every line answered ok   ************
// *****************************************************************************
class FakeMachine : public IPanelMachine
{
  public:
    State state = ST_IDLE;
    bool control = true;
    bool estop_pin = false;
    uint32_t status_cnt = 0u;
    uint32_t jogs = 0u;
    uint32_t cycle_starts = 0u;
    uint32_t resets = 0u;
    std::vector<uint8_t> rt;

    // Number of times a real-time byte was sent
    uint32_t Count(uint8_t cmd) const
    {
      uint32_t n = 0u;
      for(uint8_t c : rt) if(c == cmd) n++;
      return n;
    }
    void Clear() {jogs = 0u; cycle_starts = 0u; resets = 0u; rt.clear();}

    State GetState() override {return state;}
    bool IsInControl() override {return control;}
    uint32_t GetErrorCode() override {return 0u;}
    bool IsProgramRunning() override {return false;}
    bool IsPinActive(char pin) override {return (pin == 'E') && estop_pin;}
    bool AreSignalsKnown() override {return true;}
    bool HasSignal(char) override {return false;}
    int32_t GetFeedOverride() override {return 100;}
    int32_t GetRapidOverride() override {return 100;}
    int32_t GetSpindleOverride() override {return 100;}
    bool IsCoolantFlood() override {return false;}
    uint32_t GetStatusCount() override {return status_cnt;}
    uint32_t GetOverrideCount() override {return status_cnt;}
    uint32_t GetAxisCount() override {return 3u;}
    char GetAxisLetter(uint8_t axis) override {return "XYZ"[axis % 3u];}
    int32_t GetAxisScaler(uint8_t) override {return 1000;}
    uint32_t GetAxisMaxFeedX100(uint8_t) override {return 500000u;}
    uint32_t FeedToUnitsX100(uint8_t, uint32_t mm_per_min) override {return mm_per_min * 100u;}
    bool IsHomingEnabled() override {return false;}
    bool IsSingleAxisHoming() override {return false;}
    Homed GetHomed(uint8_t) override {return HOMED_UNKNOWN;}
    bool IsSpindleRunning() override {return false;}
    uint32_t GetSpindleRpm() override {return 0u;}
    bool IsSpindleRpmMeasured() override {return false;}
    int32_t GetAuxOutputCount() override {return 4;}
    void SetPolling(bool) override {}
    void GainControl() override {}
    void Realtime(uint8_t cmd) override {rt.push_back(cmd);}
    void Reset() override {resets++;}
    void CycleStart() override {cycle_starts++;}
    bool SendLine(const char*) override {return true;}
    bool Jog(uint8_t, int32_t, uint32_t) override {jogs++; return true;}
    bool JogToMachineZero(uint8_t, uint32_t) override {return true;}
    LineResult GetLineResult() override {return LINE_OK;}
};

// *****************************************************************************
// ***   Rig - panel snapshot, touch, merge, PanelCtrl, 10 ms per step   ******
// *****************************************************************************
struct Rig
{
  PanelLinkCore::Snapshot snap = {};
  TouchInput touch;
  TouchMerge merge;
  PanelCtrl ctrl;
  FakeMachine m;
  uint32_t now = 0u;
  bool fresh = true;
  TouchMerge::Direct last_direct = {false, false};
  uint32_t direct_resets = 0u;
  uint32_t direct_holds = 0u;

  Rig(uint8_t mode)
  {
    ctrl.Init();
    PanelCtrl::Config c;
    c.enabled = true;
    ctrl.SetConfig(c);
    snap.up = true;
    snap.seen = true;
    snap.generation = 1u;
    panel_status_t st = {};
    st.sel[PANEL_SEL_AXIS] = 1u;
    st.sel[PANEL_SEL_MODE] = mode;
    st.sel[PANEL_SEL_FEED] = 10u;
    st.sel[PANEL_SEL_RAPID_STEP] = 3u;
    st.sel[PANEL_SEL_SPINDLE] = 11u;
    snap.latest = st;
    snap.confirmed = st;
    Run(20u);
    m.Clear();
  }

  // Steps of 10 ms. The panel frame is the same every step.
  void Run(uint32_t steps)
  {
    for(uint32_t i = 0u; i < steps; i++)
    {
      now += PanelCtrl::PERIOD_MS;
      snap.status_frames++;
      m.status_cnt++;
      PanelLinkCore::Snapshot s = snap;
      bool usable = s.up;
      last_direct = merge.Apply(s, touch.Get(), fresh, usable);
      if(last_direct.reset) direct_resets++;
      if(last_direct.hold) direct_holds++;
      ctrl.Run(s, m, now);
    }
  }

  // A panel button press in both views
  void PanelPress(uint32_t btn)
  {
    snap.latest.press_cnt[btn]++;
    snap.confirmed.press_cnt[btn]++;
  }
};

// *****************************************************************************
// ***   Global: TestJogHold - moves while held, stops on release   *********
// *****************************************************************************
static void TestJogHold(void)
{
  Rig r(PanelCtrl::MODE_JOG);
  r.touch.Press(PANEL_BTN_JOG_PLUS);
  r.touch.SetHeld(PANEL_BTN_JOG_PLUS, true);
  r.Run(30u);
  CHECK(r.m.jogs > 0u);
  r.touch.SetHeld(PANEL_BTN_JOG_PLUS, false);
  r.Run(2u);
  CHECK(r.m.Count(IPanelMachine::CMD_JOG_CANCEL) > 0u);
  uint32_t jogs = r.m.jogs;
  r.Run(50u);
  CHECK(r.m.jogs == jogs);
}

// *****************************************************************************
// ***   Global: TestJogStale - a screen that stops reporting stops the jog   *
// *****************************************************************************
static void TestJogStale(void)
{
  Rig r(PanelCtrl::MODE_JOG);
  r.touch.Press(PANEL_BTN_JOG_MINUS);
  r.touch.SetHeld(PANEL_BTN_JOG_MINUS, true);
  r.Run(30u);
  CHECK(r.m.jogs > 0u);
  // Still "held" in the last state, but no longer fresh
  r.fresh = false;
  r.Run(2u);
  CHECK(r.m.Count(IPanelMachine::CMD_JOG_CANCEL) > 0u);
  uint32_t jogs = r.m.jogs;
  r.Run(50u);
  CHECK(r.m.jogs == jogs);
  // Fresh again, still held: no new press, no new jog
  r.fresh = true;
  r.Run(50u);
  CHECK(r.m.jogs == jogs);
}

// *****************************************************************************
// ***   Global: TestNoPressNoJog - a level alone starts nothing   ***********
// *****************************************************************************
static void TestNoPressNoJog(void)
{
  Rig r(PanelCtrl::MODE_JOG);
  r.touch.SetHeld(PANEL_BTN_JOG_PLUS, true);
  r.Run(50u);
  CHECK(r.m.jogs == 0u);
}

// *****************************************************************************
// ***   Global: TestJogWrongMode - touch jog only in Jog mode   ************
// *****************************************************************************
static void TestJogWrongMode(void)
{
  Rig r(PanelCtrl::MODE_CANCEL);
  r.touch.Press(PANEL_BTN_JOG_PLUS);
  r.touch.SetHeld(PANEL_BTN_JOG_PLUS, true);
  r.Run(50u);
  CHECK(r.m.jogs == 0u);
}

// *****************************************************************************
// ***   Global: TestEstop - panel E-stop blocks touch starts   *************
// *****************************************************************************
static void TestEstop(void)
{
  Rig r(PanelCtrl::MODE_JOG);
  r.snap.latest.buttons = (uint16_t)(1u << PANEL_BTN_ESTOP);
  r.snap.confirmed.buttons = r.snap.latest.buttons;
  r.touch.Press(PANEL_BTN_JOG_PLUS);
  r.touch.SetHeld(PANEL_BTN_JOG_PLUS, true);
  r.touch.Press(PANEL_BTN_CYCLE_START);
  r.Run(50u);
  CHECK(r.m.jogs == 0u);
  CHECK(r.m.cycle_starts == 0u);
  // The stops still work
  r.touch.Press(PANEL_BTN_FEED_HOLD);
  r.touch.Press(PANEL_BTN_RESET);
  r.Run(2u);
  CHECK(r.m.Count(IPanelMachine::CMD_FEED_HOLD) == 1u);
  CHECK(r.m.resets == 1u);
  // Touch never writes the E-stop bit
  r.touch.Press(PANEL_BTN_ESTOP);
  r.touch.SetHeld(PANEL_BTN_ESTOP, true);
  CHECK((r.touch.Get().held & (1u << PANEL_BTN_ESTOP)) == 0u);
  CHECK(r.touch.Get().press_cnt[PANEL_BTN_ESTOP] == 0u);
}

// *****************************************************************************
// ***   Global: TestLinkDown - stops direct, starts dropped   ***************
// *****************************************************************************
static void TestLinkDown(void)
{
  Rig r(PanelCtrl::MODE_JOG);
  r.snap.up = false;
  r.Run(5u);
  r.m.Clear();
  r.touch.Press(PANEL_BTN_JOG_PLUS);
  r.touch.SetHeld(PANEL_BTN_JOG_PLUS, true);
  r.touch.Press(PANEL_BTN_CYCLE_START);
  r.touch.Press(PANEL_BTN_COOLANT);
  r.touch.Press(PANEL_BTN_FEED_HOLD);
  r.Run(1u);
  CHECK(r.direct_holds == 1u);
  CHECK(r.direct_resets == 0u);
  r.touch.Press(PANEL_BTN_RESET);
  r.Run(1u);
  CHECK(r.direct_resets == 1u);
  CHECK(r.merge.GetDropped() == 3u);
  CHECK(r.merge.GetToggled() == 0u);
  // The link comes back: nothing pressed meanwhile acts later
  r.snap.up = true;
  r.snap.generation++;
  r.Run(50u);
  CHECK(r.m.jogs == 0u);
  CHECK(r.m.cycle_starts == 0u);
  CHECK(r.m.Count(IPanelMachine::CMD_COOLANT_FLOOD_TOGGLE) == 0u);
  CHECK(r.m.resets == 0u);
  CHECK(r.m.Count(IPanelMachine::CMD_FEED_HOLD) == 0u);
}

// *****************************************************************************
// ***   Global: TestCycleStart - one press, one start   ********************
// *****************************************************************************
static void TestCycleStart(void)
{
  Rig r(PanelCtrl::MODE_CANCEL);
  r.touch.Press(PANEL_BTN_CYCLE_START);
  r.Run(5u);
  CHECK(r.m.cycle_starts == 1u);
  r.Run(50u);
  CHECK(r.m.cycle_starts == 1u);
}

// *****************************************************************************
// ***   Global: TestStopWins - a start with a stop in one cycle is dropped   *
// *****************************************************************************
static void TestStopWins(void)
{
  {
    Rig r(PanelCtrl::MODE_CANCEL);
    r.touch.Press(PANEL_BTN_CYCLE_START);
    r.touch.Press(PANEL_BTN_FEED_HOLD);
    r.Run(10u);
    CHECK(r.m.cycle_starts == 0u);
    CHECK(r.m.Count(IPanelMachine::CMD_FEED_HOLD) == 1u);
    CHECK(r.merge.GetDropped() == 1u);
  }
  {
    // Panel Feed Hold and touch Cycle Start in one cycle
    Rig r(PanelCtrl::MODE_CANCEL);
    r.PanelPress(PANEL_BTN_FEED_HOLD);
    r.touch.Press(PANEL_BTN_CYCLE_START);
    r.Run(10u);
    CHECK(r.m.cycle_starts == 0u);
    CHECK(r.m.Count(IPanelMachine::CMD_FEED_HOLD) == 1u);
  }
  {
    // A held touch jog stops at a Feed Hold and needs a new press
    Rig r(PanelCtrl::MODE_JOG);
    r.touch.Press(PANEL_BTN_JOG_PLUS);
    r.touch.SetHeld(PANEL_BTN_JOG_PLUS, true);
    r.Run(30u);
    CHECK(r.m.jogs > 0u);
    r.touch.Press(PANEL_BTN_FEED_HOLD);
    r.Run(2u);
    CHECK(r.m.Count(IPanelMachine::CMD_FEED_HOLD) == 1u);
    uint32_t jogs = r.m.jogs;
    r.Run(100u);
    CHECK(r.m.jogs == jogs);
    // New press: jogs again
    r.touch.Press(PANEL_BTN_JOG_PLUS);
    r.Run(30u);
    CHECK(r.m.jogs > jogs);
  }
}

// *****************************************************************************
// ***   Global: TestCoolantTap - a tap flips the switch   *******************
// *****************************************************************************
static void TestCoolantTap(void)
{
  Rig r(PanelCtrl::MODE_CANCEL);
  r.touch.Press(PANEL_BTN_COOLANT);
  r.Run(5u);
  CHECK(r.m.Count(IPanelMachine::CMD_COOLANT_FLOOD_TOGGLE) == 1u);
  CHECK(r.merge.GetToggled() == (uint16_t)(1u << PANEL_BTN_COOLANT));
  // Two taps: no change
  r.touch.Press(PANEL_BTN_COOLANT);
  r.touch.Press(PANEL_BTN_COOLANT);
  r.Run(1u);
  CHECK(r.merge.GetToggled() == (uint16_t)(1u << PANEL_BTN_COOLANT));
}

// *****************************************************************************
// ***   Global: TestOptStopStaircase - panel switch and touch both flip   ***
// *****************************************************************************
static void TestOptStopStaircase(void)
{
  Rig r(PanelCtrl::MODE_CANCEL);
  PanelLinkCore::Snapshot s = r.snap;
  TouchInput::State t = r.touch.Get();
  TouchMerge merge;
  // Switch off, no tap: off
  (void)merge.Apply(s, t, true, true);
  CHECK((s.confirmed.buttons & (1u << PANEL_BTN_OPT_STOP)) == 0u);
  // Tap: on
  r.touch.Press(PANEL_BTN_OPT_STOP);
  s = r.snap;
  (void)merge.Apply(s, r.touch.Get(), true, true);
  CHECK((s.confirmed.buttons & (1u << PANEL_BTN_OPT_STOP)) != 0u);
  // Panel switch on as well: off again
  r.snap.latest.buttons = (uint16_t)(1u << PANEL_BTN_OPT_STOP);
  r.snap.confirmed.buttons = r.snap.latest.buttons;
  s = r.snap;
  (void)merge.Apply(s, r.touch.Get(), true, true);
  CHECK((s.confirmed.buttons & (1u << PANEL_BTN_OPT_STOP)) == 0u);
}

// *****************************************************************************
// ***   Global: TestEarlyPress - presses before the first Apply() do nothing *
// *****************************************************************************
static void TestEarlyPress(void)
{
  TouchInput touch;
  TouchMerge merge;
  touch.Press(PANEL_BTN_CYCLE_START);
  touch.Press(PANEL_BTN_FEED_HOLD);
  touch.Press(PANEL_BTN_COOLANT);
  PanelLinkCore::Snapshot s = {};
  s.up = true;
  TouchMerge::Direct d = merge.Apply(s, touch.Get(), true, true);
  CHECK(s.confirmed.press_cnt[PANEL_BTN_CYCLE_START] == 0u);
  CHECK(s.latest.press_cnt[PANEL_BTN_FEED_HOLD] == 0u);
  CHECK(merge.GetToggled() == 0u);
  CHECK(!d.reset && !d.hold);
  // Later presses do
  touch.Press(PANEL_BTN_CYCLE_START);
  s = PanelLinkCore::Snapshot{};
  s.up = true;
  (void)merge.Apply(s, touch.Get(), true, true);
  CHECK(s.confirmed.press_cnt[PANEL_BTN_CYCLE_START] == 1u);
}

// *****************************************************************************
// ***   Global: TestRandom - no touch jog unless pressed, held, fresh, UP   **
// *****************************************************************************
static void TestRandom(uint32_t seed)
{
  srand(seed);
  Rig r(PanelCtrl::MODE_JOG);
  // Cycles since the conditions for a touch jog last held(press, held, fresh,
  // UP, no stop); a jog line may only be sent within a few cycles of that
  uint32_t since_ok = 1000u;
  bool armed = false;
  for(uint32_t i = 0u; i < 20000u; i++)
  {
    int e = rand() % 100;
    if(e < 5) {r.touch.Press(PANEL_BTN_JOG_PLUS); r.touch.SetHeld(PANEL_BTN_JOG_PLUS, true);}
    else if(e < 10) r.touch.SetHeld(PANEL_BTN_JOG_PLUS, false);
    else if(e < 12) r.fresh = !r.fresh;
    else if(e < 13) {r.snap.up = !r.snap.up; if(r.snap.up) r.snap.generation++;}
    else if(e < 14) r.touch.Press(PANEL_BTN_FEED_HOLD);
    else
    {
      ; // Nothing changes
    }
    bool held = (r.touch.Get().held & (1u << PANEL_BTN_JOG_PLUS)) != 0u;
    // A stop, a release, a stale state or the link down disarms; only a new
    // press with all of them good arms
    if(!held || !r.fresh || !r.snap.up || (e == 13)) armed = false;
    if(held && r.fresh && r.snap.up && (e < 5)) armed = true;
    since_ok = armed ? 0u : since_ok + 1u;
    uint32_t jogs = r.m.jogs;
    r.Run(1u);
    if(r.m.jogs != jogs)
    {
      // Only while armed
      if(since_ok != 0u)
      {
        printf("FAIL random seed %u step %u: jog without a held fresh touch\n", seed, i);
        failures++;
        return;
      }
    }
  }
}

// *****************************************************************************
// ***   Global: main   ********************************************************
// *****************************************************************************
int main(int argc, char** argv)
{
  TestJogHold();
  TestJogStale();
  TestNoPressNoJog();
  TestJogWrongMode();
  TestEstop();
  TestLinkDown();
  TestCycleStart();
  TestStopWins();
  TestCoolantTap();
  TestOptStopStaircase();
  TestEarlyPress();
  uint32_t seed = (argc > 1) ? (uint32_t)strtoul(argv[1], nullptr, 10) : 1u;
  for(uint32_t i = 0u; i < 5u; i++)
  {
    TestRandom(seed + i);
  }
  if(failures != 0)
  {
    printf("touch input tests: %d FAILED\n", failures);
    return 1;
  }
  printf("PendantHMI touch input tests passed\n");
  return 0;
}
