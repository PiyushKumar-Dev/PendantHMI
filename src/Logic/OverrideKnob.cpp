//******************************************************************************
//  @file OverrideKnob.cpp
//
//  @details Knob clicks to feed and spindle override steps, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Logic/OverrideKnob.h"

// *****************************************************************************
// ***   Public: Add   *********************************************************
// *****************************************************************************
void OverrideKnob::Add(int32_t clicks, bool feed_selected, bool speed_selected)
{
  // Save value to process it later
  if(feed_selected)
  {
    feed_val += clicks;
  }
  // Save value to process it later
  if(speed_selected)
  {
    speed_val += clicks;
  }
}

// *****************************************************************************
// ***   Public: Tick   ********************************************************
// *****************************************************************************
Result OverrideKnob::Tick(GrblComm& gc)
{
  Result result = Result::RESULT_OK;

  // Update feed if necessary. One step at a timer tick.
  if(feed_val > 0)
  {
    if(feed_val > 10)
    {
      result = gc.FeedCoarsePlus();
      feed_val -= 10;
    }
    else
    {
      result = gc.FeedFinePlus();
      feed_val--;
    }
  }
  else if(feed_val < 0)
  {
    if(feed_val < -10)
    {
      result = gc.FeedCoarseMinus();
      feed_val += 10;
    }
    else
    {
      result = gc.FeedFineMinus();
      feed_val++;
    }
  }
  else
  {
    ; // Do nothing - MISRA rule
  }

  // Update speed if necessary. One step at a timer tick.
  if(speed_val > 0)
  {
    if(speed_val > 10)
    {
      result = gc.SpeedCoarsePlus();
      speed_val -= 10;
    }
    else
    {
      result = gc.SpeedFinePlus();
      speed_val--;
    }
  }
  else if(speed_val < 0)
  {
    if(speed_val < -10)
    {
      result = gc.SpeedCoarseMinus();
      speed_val += 10;
    }
    else
    {
      result = gc.SpeedFineMinus();
      speed_val++;
    }
  }
  else
  {
    ; // Do nothing - MISRA rule
  }

  // As a code: Result has no copy constructor of its own
  return Result((Result::ResultCode)result);
}
