//******************************************************************************
//  @file TouchInput.h
//
//  @details Touch buttons of the screen, merged into the panel inputs, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The screen's machine buttons do what the panel buttons do(approved by the
//  owner's team 2026-12-28). They are added into the panel snapshot before
//  PanelCtrl runs, so every PanelCtrl rule applies to them unchanged: mode and
//  axis selectors, control, E-stop and input fault, the controller state.
//
//  Rules(the approved list):
//   - E-stop: no touch button. Bit B0 is never touched here.
//   - Reset(B1), Feed Hold(B8): always work. Link UP: through PanelCtrl, as
//     a panel press. Link not UP(or panel disabled): Apply() returns them
//     and the caller sends them to the controller itself.
//   - Every other button: only while the link is UP(the E-stop state is
//     known). Pressed while it isn't: dropped, never kept for later.
//   - Stop wins: in a cycle with a Reset or Feed Hold press(touch or panel)
//     the touch start presses and taps are dropped, and the held levels count
//     as released, so a held touch jog needs a new press.
//   - Momentary buttons(Rapid, Jog +/-, Cycle Start, Tool Declamp, Lube):
//     a press advances the press counter, the level is held while the finger
//     is down. Touch jog moves only while held(PanelCtrl's jog latch).
//   - Cycle Start: the screen asks to confirm, then calls Press().
//   - Switches(Opt Stop B2, Block Delete B3, Coolant B9): a tap flips the
//     switch, like a second switch on a staircase light: the target is the
//     panel switch level XOR the touch flips.
//   - Stale touch state(not refreshed within STALE_MS, e.g. the screen task
//     hangs): all touch levels count as released.
//
//  TouchInput::State is written by the screen task and copied to the panel
//  task(PanelTask::SetTouch()); TouchMerge is used by the panel task only. No
//  RTOS here: host-tested with the real PanelCtrl(test/host/touch_input.cpp).
//
//******************************************************************************

#ifndef TouchInput_h
#define TouchInput_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include "PanelLinkCore.h"

// *****************************************************************************
// ***   TouchInput Class - the screen side   **********************************
// *****************************************************************************
class TouchInput
{
  public:
    // A touch state older than this counts as released
    static constexpr uint32_t STALE_MS = 150u;
    // Buttons the screen has: all but E-stop
    static constexpr uint16_t TOUCH_MASK = (uint16_t)(((1u << PANEL_BTN_COUNT) - 1u) & ~(1u << PANEL_BTN_ESTOP));
    // Toggle switches: a tap flips them
    static constexpr uint16_t TOGGLE_MASK = (uint16_t)((1u << PANEL_BTN_OPT_STOP) | (1u << PANEL_BTN_BLOCK_DELETE) |
                                                       (1u << PANEL_BTN_COOLANT));
    // Stopping buttons: work also while the link is down
    static constexpr uint16_t STOP_MASK = (uint16_t)((1u << PANEL_BTN_RESET) | (1u << PANEL_BTN_FEED_HOLD));
    // Buttons with a held level(push buttons that aren't stops)
    static constexpr uint16_t HOLD_MASK = (uint16_t)(TOUCH_MASK & ~TOGGLE_MASK & ~STOP_MASK);

    // What the screen reports
    struct State
    {
      uint16_t held;                       // HOLD_MASK buttons held now
      uint8_t press_cnt[PANEL_BTN_COUNT];  // presses or taps, wrapping
    };

    // *************************************************************************
    // ***   Public: Press - one press or tap of a touch button   **************
    // *************************************************************************
    void Press(uint32_t btn);

    // *************************************************************************
    // ***   Public: SetHeld - finger down(true) or up on a hold button   ******
    // *************************************************************************
    void SetHeld(uint32_t btn, bool held);

    // *************************************************************************
    // ***   Public: ReleaseAll - no finger on any button   ********************
    // *************************************************************************
    inline void ReleaseAll(void) {state.held = 0u;}

    // *************************************************************************
    // ***   Public: Get - the state to pass to the panel task   ***************
    // *************************************************************************
    inline const State& Get(void) const {return state;}

  private:
    State state = {};
};

// *****************************************************************************
// ***   TouchMerge Class - the panel task side   ******************************
// *****************************************************************************
class TouchMerge
{
  public:
    // Stopping commands the caller sends itself(link not UP)
    struct Direct
    {
      bool reset;
      bool hold;
    };

    // *************************************************************************
    // ***   Public: Apply - touch into the snapshot, before PanelCtrl   *******
    // *************************************************************************
    // s: the panel snapshot, changed in place(only while usable). t: newest
    // touch state, fresh if it came within STALE_MS. usable: link UP and panel
    // enabled(PanelCtrl acts on the snapshot). Call once per PanelCtrl run.
    // The first call takes the touch counters as they are: earlier presses
    // do nothing.
    Direct Apply(PanelLinkCore::Snapshot& s, const TouchInput::State& t, bool fresh, bool usable);

    // *************************************************************************
    // ***   Public: GetDropped - touch presses dropped(link, stop wins)   *****
    // *************************************************************************
    inline uint32_t GetDropped(void) const {return dropped;}

    // *************************************************************************
    // ***   Public: GetToggled - switches flipped by touch(bits)   ************
    // *************************************************************************
    inline uint16_t GetToggled(void) const {return toggled;}

  private:
    // Touch counters consumed; false until the first Apply() took them
    uint8_t seen[PANEL_BTN_COUNT] = {0};
    bool have_seen = false;
    // Touch presses added to the panel counters so far
    uint8_t offset[PANEL_BTN_COUNT] = {0};
    // Switches flipped by touch taps
    uint16_t toggled = 0u;
    // Panel Reset/Feed Hold counters seen(newest frame), for "stop wins"
    uint8_t panel_seen_reset = 0u;
    uint8_t panel_seen_hold = 0u;
    uint32_t generation = 0u;
    bool have_generation = false;
    // uint32_t counter(read by the screen task without a lock)
    uint32_t dropped = 0u;
};

#endif
