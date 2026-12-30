//******************************************************************************
//  @file Keys.cpp
//
//  @details The 7 pendant buttons P1-P7 of the operator panel as the 3.5"
//           pendant's buttons, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Keys.h"

// The map(header comment): key -> panel button
static const uint8_t KEY_BIT[Keys::KEY_MAX] =
{
  PANEL_BTN_P1, PANEL_BTN_P2, PANEL_BTN_P3, PANEL_BTN_P4, PANEL_BTN_P5, PANEL_BTN_P6, PANEL_BTN_P7
};
static const char* const KEY_NAME[Keys::KEY_MAX] =
{
  "Face Left", "Face Right", "Side Left Up", "Side Left Down", "Side Right Up", "Side Right Down", "USR"
};

// *****************************************************************************
// ***   Public: PanelBit   ****************************************************
// *****************************************************************************
uint32_t Keys::PanelBit(uint32_t key)
{
  return (key < KEY_MAX) ? (uint32_t)KEY_BIT[key] : (uint32_t)PANEL_BTN_COUNT;
}

// *****************************************************************************
// ***   Public: Name   ********************************************************
// *****************************************************************************
const char* Keys::Name(uint32_t key)
{
  return (key < KEY_MAX) ? KEY_NAME[key] : "?";
}

// *****************************************************************************
// ***   Public: Reset   *******************************************************
// *****************************************************************************
void Keys::Reset(void)
{
  for(uint32_t i = 0u; i < KEY_MAX; i++)
  {
    seen[i] = 0u;
    held[i] = false;
  }
  based = false;
  generation = 0u;
}

// *****************************************************************************
// ***   Public: IsHeld   ******************************************************
// *****************************************************************************
bool Keys::IsHeld(uint32_t key) const
{
  return (key < KEY_MAX) ? held[key] : false;
}

// *****************************************************************************
// ***   Private: Add   ********************************************************
// *****************************************************************************
void Keys::Add(Event* out, uint32_t max, uint32_t& n, uint32_t key, bool state, bool cancel)
{
  if((out != nullptr) && (n < max))
  {
    out[n].key = (uint8_t)key;
    out[n].state = state;
    out[n].cancel = cancel;
    n++;
  }
}

// *****************************************************************************
// ***   Public: Update   ******************************************************
// *****************************************************************************
uint32_t Keys::Update(const PanelLinkCore::Snapshot& s, Event* out, uint32_t max)
{
  uint32_t n = 0u;
  const panel_status_t& c = s.confirmed;
  // Inputs that can't be used: no link, still settling. Not an input fault
  // (header comment).
  bool usable = s.up && ((c.flags & PANEL_FLAG_STARTUP) == 0u) && ((s.latest.flags & PANEL_FLAG_STARTUP) == 0u);

  // Not usable, or another link generation: held buttons are cancelled and
  // the counters are taken again when usable
  if((!usable) || (based && (s.generation != generation)))
  {
    for(uint32_t i = 0u; i < KEY_MAX; i++)
    {
      if(held[i]) Add(out, max, n, i, false, true);
      held[i] = false;
    }
    based = false;
  }
  if(usable && (!based))
  {
    for(uint32_t i = 0u; i < KEY_MAX; i++)
    {
      seen[i] = c.press_cnt[KEY_BIT[i]];
    }
    generation = s.generation;
    based = true;
    // A baseline gives no events
    return n;
  }

  if(usable)
  {
    for(uint32_t i = 0u; i < KEY_MAX; i++)
    {
      uint32_t bit = KEY_BIT[i];
      uint32_t clicks = panel_press_delta(c.press_cnt[bit], seen[i]);
      seen[i] = c.press_cnt[bit];
      bool level = ((c.buttons & (1u << bit)) != 0u);
      if(clicks > MAX_CLICKS) clicks = MAX_CLICKS;
      if(clicks > 0u)
      {
        // The held press ended before the new one
        if(held[i]) Add(out, max, n, i, false, false);
        // Whole clicks between the reads
        for(uint32_t k = 1u; k < clicks; k++)
        {
          Add(out, max, n, i, true, false);
          Add(out, max, n, i, false, false);
        }
        // The last press: still held, or released already
        Add(out, max, n, i, true, false);
        held[i] = level;
        if(!level) Add(out, max, n, i, false, false);
      }
      else if(held[i] && (!level))
      {
        Add(out, max, n, i, false, false);
        held[i] = false;
      }
      else
      {
        ; // Do nothing - MISRA rule
      }
    }
  }
  return n;
}
