//******************************************************************************
//  @file Keys.h
//
//  @details The 7 pendant buttons P1-P7 of the operator panel as the 3.5"
//           pendant's buttons, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The 3.5" pendant(SmartPendant InputDrv) has seven buttons on its own
//  board. On the 7" system they are on the BlackPill of the operator panel,
//  sent as panel buttons P1-P7(PANEL_BTN_P1..P7, protocol VER 2). The map,
//  owner and sir 2026-12-31:
//
//   panel  BlackPill pin  3.5" button       does on the 3.5" pendant
//   P1     PA7            Face Left         left soft button(Run/Hold, Ok,
//                                           Select, Continue)
//   P2     PB0            Face Right        right soft button(Stop/Reset/
//                                           Unlock, Cancel)
//   P3     PB1            Side Left Up      header: previous page
//   P4     PA15           Side Left Down    tabs: previous(Probe, Settings)
//   P5     PB4            Side Right Up     header: next page
//   P6     PB5            Side Right Down   tabs: next(Probe, Settings)
//   P7     PA9            USR               MPG button: take/release control
//
//  Update() turns the panel state into the events InputDrv gives on the 3.5"
//  pendant: a press(state true) and a release(state false) per button. The
//  3.5" objects act on the release(soft buttons, header, message and value
//  boxes) or on the press(USR, menu colour, rotary table centre); the
//  Ui/Frame dispatches the events as InputDrv does.
//
//  Where the events come from, as PanelCtrl does for a starting action:
//   - a press is a press counter that advanced in the `confirmed` view(two
//     frames agree), so a held level or one corrupted frame is no press;
//   - a release is the button's level low in the `confirmed` view after a
//     press; a press counted with the level already low(pressed and released
//     between two reads) gives the press and the release at once;
//   - more than one press between two reads gives a press and a release for
//     each, at most MAX_CLICKS(a counter that jumps further is not believed).
//  Fail closed: while the link is not UP, or the panel reports its inputs
//  still settling(STARTUP), no event is given, and a button held at that
//  moment is cancelled(a `cancel` event: the screen shows it released,
//  nothing acts on it). After that, and after every LOST -> UP, the counters
//  are taken as they are(a baseline): a button held then needs a new press.
//  An input fault does not stop the buttons: P1-P7 are BlackPill pins, the
//  fault is mostly the MCP23017's(missing expander: the fault stays on), the
//  3.5" buttons and the touch screen have no such gate, and Face Right is a
//  stop. PanelCtrl blocks the panel's own motion on a fault, as before.
//
//  No LVGL and no RTOS: host-tested by test/host/keys.cpp.
//
//******************************************************************************

#ifndef Keys_h
#define Keys_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include "PanelLinkCore.h"

// *****************************************************************************
// ***   Keys Class   **********************************************************
// *****************************************************************************
class Keys
{
  public:
    // The 3.5" pendant's buttons, in InputDrv::ButtonType order
    enum Key : uint8_t
    {
      KEY_LEFT = 0u,    // Face Left(P1)
      KEY_RIGHT,        // Face Right(P2)
      KEY_LEFT_UP,      // Side Left Up(P3)
      KEY_LEFT_DOWN,    // Side Left Down(P4)
      KEY_RIGHT_UP,     // Side Right Up(P5)
      KEY_RIGHT_DOWN,   // Side Right Down(P6)
      KEY_USR,          // USR(P7)
      KEY_MAX
    };

    // Masks, as InputDrv::BTNM_*
    static constexpr uint32_t KM_LEFT = (1u << KEY_LEFT);
    static constexpr uint32_t KM_RIGHT = (1u << KEY_RIGHT);
    static constexpr uint32_t KM_LEFT_UP = (1u << KEY_LEFT_UP);
    static constexpr uint32_t KM_LEFT_DOWN = (1u << KEY_LEFT_DOWN);
    static constexpr uint32_t KM_RIGHT_UP = (1u << KEY_RIGHT_UP);
    static constexpr uint32_t KM_RIGHT_DOWN = (1u << KEY_RIGHT_DOWN);
    static constexpr uint32_t KM_USR = (1u << KEY_USR);
    static constexpr uint32_t KM_ALL = (1u << KEY_MAX) - 1u;

    // Presses believed between two reads, per button
    static constexpr uint32_t MAX_CLICKS = 4u;
    // Most events one Update() gives: a release of a held button, then a
    // press and a release per click, for every button
    static constexpr uint32_t MAX_EVENTS = KEY_MAX * (1u + 2u * MAX_CLICKS);

    // One event, as InputDrv::ButtonCallbackData
    struct Event
    {
      uint8_t key;    // Key
      bool state;     // true: pressed, false: released
      bool cancel;    // released by a lost link: show, don't act
    };

    // *************************************************************************
    // ***   Public: PanelBit - the panel button of a key   ********************
    // *************************************************************************
    static uint32_t PanelBit(uint32_t key);

    // *************************************************************************
    // ***   Public: Name - the 3.5" name of a key, "?" if none   **************
    // *************************************************************************
    static const char* Name(uint32_t key);

    // *************************************************************************
    // ***   Public: Reset - forget everything, a baseline comes next   ********
    // *************************************************************************
    void Reset(void);

    // *************************************************************************
    // ***   Public: Update - events from a new panel state   ******************
    // *************************************************************************
    // Writes at most max events to out, returns how many.
    uint32_t Update(const PanelLinkCore::Snapshot& s, Event* out, uint32_t max);

    // *************************************************************************
    // ***   Public: IsHeld - the key is pressed(a press event was given)   ****
    // *************************************************************************
    bool IsHeld(uint32_t key) const;

  private:
    // Press counters as last seen, confirmed view
    uint8_t seen[KEY_MAX] = {0u};
    // A press event was given and no release yet
    bool held[KEY_MAX] = {false};
    // The counters were taken: events can be given
    bool based = false;
    // Link generation of the baseline
    uint32_t generation = 0u;

    // *************************************************************************
    // ***   Private: Add - one event, if there is room   **********************
    // *************************************************************************
    static void Add(Event* out, uint32_t max, uint32_t& n, uint32_t key, bool state, bool cancel);
};

#endif
