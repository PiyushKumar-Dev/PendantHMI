//******************************************************************************
//  @file Input.cpp
//
//  @details Button and knob events of the operator UI, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/Input.h"
#include <stdio.h>

// *****************************************************************************
// ***   Public: Get Instance   ************************************************
// *****************************************************************************
Input& Input::GetInstance(void)
{
  static Input input;
  return input;
}

// *****************************************************************************
// ***   Public: AddKeyHandler   ***********************************************
// *****************************************************************************
void Input::AddKeyHandler(IInput* obj, uint32_t mask)
{
  if(obj != nullptr)
  {
    DeleteKeyHandler(obj);
    if(key_cnt < MAX_HANDLERS)
    {
      key_handler[key_cnt].obj = obj;
      key_handler[key_cnt].mask = mask;
      key_cnt++;
    }
  }
}

// *****************************************************************************
// ***   Public: DeleteKeyHandler   ********************************************
// *****************************************************************************
void Input::DeleteKeyHandler(IInput* obj)
{
  uint32_t n = 0u;
  for(uint32_t i = 0u; i < key_cnt; i++)
  {
    if(key_handler[i].obj != obj)
    {
      key_handler[n] = key_handler[i];
      n++;
    }
  }
  key_cnt = n;
}

// *****************************************************************************
// ***   Public: AddKnobHandler   **********************************************
// *****************************************************************************
void Input::AddKnobHandler(IInput* obj)
{
  if(obj != nullptr)
  {
    DeleteKnobHandler(obj);
    if(knob_cnt < MAX_HANDLERS)
    {
      knob_handler[knob_cnt] = obj;
      knob_cnt++;
    }
  }
}

// *****************************************************************************
// ***   Public: DeleteKnobHandler   *******************************************
// *****************************************************************************
void Input::DeleteKnobHandler(IInput* obj)
{
  uint32_t n = 0u;
  for(uint32_t i = 0u; i < knob_cnt; i++)
  {
    if(knob_handler[i] != obj)
    {
      knob_handler[n] = knob_handler[i];
      n++;
    }
  }
  knob_cnt = n;
}

// *****************************************************************************
// ***   Private: Dispatch   ***************************************************
// *****************************************************************************
void Input::Dispatch(const Keys::Event& e)
{
  (void)snprintf(last_key, sizeof(last_key), "%s %s", Keys::Name(e.key),
                 e.state ? "pressed" : (e.cancel ? "cancelled" : "released"));
  // Newest first; only the first that wants this key. A handler may add or
  // delete handlers in OnKey(): the loop ends after the call.
  for(uint32_t i = key_cnt; i > 0u; i--)
  {
    const Entry& h = key_handler[i - 1u];
    if((h.mask & (1u << e.key)) != 0u)
    {
      h.obj->OnKey(e);
      break;
    }
  }
}

// *****************************************************************************
// ***   Public: Process   *****************************************************
// *****************************************************************************
void Input::Process(const PanelLinkCore::Snapshot& s, int32_t knob_count, bool knob_valid,
                    int32_t wheel_cnt, bool passed, uint32_t now_ms)
{
  int32_t knob_clicks = 0;
  Keys::Event ev[Keys::MAX_EVENTS];
  uint32_t n = keys.Update(s, ev, Keys::MAX_EVENTS);
  for(uint32_t i = 0u; i < n; i++)
  {
    Dispatch(ev[i]);
  }

  // Knob: the difference of the cumulative count, from the first valid one
  if(!knob_valid)
  {
    knob_based = false;
  }
  else if(!knob_based)
  {
    knob_last = knob_count;
    knob_based = true;
  }
  else
  {
    // Unsigned difference: works across the wrap
    int32_t clicks = (int32_t)((uint32_t)knob_count - (uint32_t)knob_last);
    knob_last = knob_count;
    knob_clicks = clicks;
    if((clicks != 0) && (knob_cnt > 0u))
    {
      knob_handler[knob_cnt - 1u]->OnKnob(clicks);
    }
  }

  // Wheel: clicks passed to a screen count for the speed too(feed of its
  // jog), as in InputDrv
  int32_t wheel_clicks = (int32_t)((uint32_t)wheel_cnt - (uint32_t)wheel_count);
  wheel_count = wheel_cnt;
  wheel_passed = passed;
  int32_t a = (knob_clicks < 0) ? -knob_clicks : knob_clicks;
  int32_t b = (wheel_clicks < 0) ? -wheel_clicks : wheel_clicks;
  speed.Add(a + b, now_ms);
}

// *****************************************************************************
// ***   Public: GetWheelMotion   **********************************************
// *****************************************************************************
int32_t Input::GetWheelMotion(int32_t& last) const
{
  int32_t retval = 0;
  if(wheel_passed)
  {
    // Unsigned difference: works across the wrap
    retval = (int32_t)((uint32_t)wheel_count - (uint32_t)last);
  }
  last = wheel_count;
  return retval;
}
