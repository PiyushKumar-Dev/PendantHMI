//******************************************************************************
//  @file TouchInput.cpp
//
//  @details Touch buttons of the screen, merged into the panel inputs, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "TouchInput.h"

// *****************************************************************************
// ***   Public: Press   *******************************************************
// *****************************************************************************
void TouchInput::Press(uint32_t btn)
{
  if((btn < PANEL_BTN_COUNT) && ((TOUCH_MASK & (1u << btn)) != 0u))
  {
    state.press_cnt[btn]++;
  }
}

// *****************************************************************************
// ***   Public: SetHeld   *****************************************************
// *****************************************************************************
void TouchInput::SetHeld(uint32_t btn, bool held)
{
  if((btn < PANEL_BTN_COUNT) && ((HOLD_MASK & (1u << btn)) != 0u))
  {
    if(held) state.held = (uint16_t)(state.held | (1u << btn));
    else state.held = (uint16_t)(state.held & ~(1u << btn));
  }
}

// *****************************************************************************
// ***   Public: Apply   *******************************************************
// *****************************************************************************
TouchMerge::Direct TouchMerge::Apply(PanelLinkCore::Snapshot& s, const TouchInput::State& t, bool fresh, bool usable)
{
  Direct direct = {false, false};
  // The first call only takes the counters: presses made before the panel
  // logic ran(link not started) never act
  if(!have_seen)
  {
    have_seen = true;
    for(uint32_t i = 0u; i < PANEL_BTN_COUNT; i++)
    {
      seen[i] = t.press_cnt[i];
    }
  }
  // New touch presses since the last call, every counter consumed once
  uint8_t delta[PANEL_BTN_COUNT];
  for(uint32_t i = 0u; i < PANEL_BTN_COUNT; i++)
  {
    delta[i] = panel_press_delta(t.press_cnt[i], seen[i]);
    seen[i] = t.press_cnt[i];
    if((TouchInput::TOUCH_MASK & (1u << i)) == 0u) delta[i] = 0u;
  }
  bool touch_stop = (delta[PANEL_BTN_RESET] != 0u) || (delta[PANEL_BTN_FEED_HOLD] != 0u);

  // Panel stop presses in the newest frame. A new link generation starts
  // over(PanelCtrl's baseline does the same).
  if((!have_generation) || (s.generation != generation))
  {
    have_generation = true;
    generation = s.generation;
    panel_seen_reset = s.latest.press_cnt[PANEL_BTN_RESET];
    panel_seen_hold = s.latest.press_cnt[PANEL_BTN_FEED_HOLD];
  }
  bool panel_stop = (panel_press_delta(s.latest.press_cnt[PANEL_BTN_RESET], panel_seen_reset) != 0u) ||
                    (panel_press_delta(s.latest.press_cnt[PANEL_BTN_FEED_HOLD], panel_seen_hold) != 0u);
  panel_seen_reset = s.latest.press_cnt[PANEL_BTN_RESET];
  panel_seen_hold = s.latest.press_cnt[PANEL_BTN_FEED_HOLD];

  if(!usable)
  {
    // PanelCtrl acts on nothing: the stops go out directly, the rest is dropped
    direct.reset = (delta[PANEL_BTN_RESET] != 0u);
    direct.hold = (delta[PANEL_BTN_FEED_HOLD] != 0u);
    for(uint32_t i = 0u; i < PANEL_BTN_COUNT; i++)
    {
      if(((TouchInput::STOP_MASK & (1u << i)) == 0u) && (delta[i] != 0u)) dropped++;
    }
  }
  else
  {
    bool stop = touch_stop || panel_stop;
    for(uint32_t i = 0u; i < PANEL_BTN_COUNT; i++)
    {
      uint16_t bit = (uint16_t)(1u << i);
      if(delta[i] == 0u)
      {
        ; // Nothing new
      }
      else if((TouchInput::STOP_MASK & bit) != 0u)
      {
        offset[i] = (uint8_t)(offset[i] + delta[i]);
      }
      else if(stop)
      {
        // Stop wins: a start in the same cycle as a stop is dropped
        dropped++;
      }
      else if((TouchInput::TOGGLE_MASK & bit) != 0u)
      {
        // An odd number of taps flips the switch
        if((delta[i] & 1u) != 0u) toggled = (uint16_t)(toggled ^ bit);
      }
      else
      {
        offset[i] = (uint8_t)(offset[i] + delta[i]);
      }
    }
    // Levels: only a fresh state, and none in a stop cycle. PanelCtrl's stop
    // clears its jog latch already; this keeps a held touch level from
    // counting in that cycle too.
    uint16_t held = (fresh && !stop) ? (uint16_t)(t.held & TouchInput::HOLD_MASK) : 0u;
    for(uint32_t i = 0u; i < PANEL_BTN_COUNT; i++)
    {
      s.latest.press_cnt[i] = (uint8_t)(s.latest.press_cnt[i] + offset[i]);
      s.confirmed.press_cnt[i] = (uint8_t)(s.confirmed.press_cnt[i] + offset[i]);
    }
    s.latest.buttons = (uint16_t)((s.latest.buttons | held) ^ toggled);
    s.confirmed.buttons = (uint16_t)((s.confirmed.buttons | held) ^ toggled);
  }
  return direct;
}
