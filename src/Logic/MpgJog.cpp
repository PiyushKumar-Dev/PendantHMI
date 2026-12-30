//******************************************************************************
//  @file MpgJog.cpp
//
//  @details The handwheel jog of the MPG page, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "MpgJog.h"

// *****************************************************************************
// ***   Public: ClickSpeed::Add   *********************************************
// *****************************************************************************
void ClickSpeed::Add(int32_t clicks, uint32_t now_ms)
{
  if(clicks < 0) clicks = -clicks;
  if(clicks != 0)
  {
    uint32_t ms_per_click = (now_ms - last_ms) / (uint32_t)clicks;
    last_ms = now_ms;
    // Limited to 1 click per ms(10 revolutions per second of a 100 click wheel)
    if(ms_per_click == 0u) ms_per_click = 1u;
    // Clicks per second
    speed = 1000u / ms_per_click;
  }
}

// *****************************************************************************
// ***   Public: Reset   *******************************************************
// *****************************************************************************
void MpgJog::Reset(void)
{
  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    axis_jog_val[i] = 0;
    axis_jog_dir[i] = 0;
  }
  jog_allowance = 0;
}

// *****************************************************************************
// ***   Public: ClearPending   ************************************************
// *****************************************************************************
void MpgJog::ClearPending(void)
{
  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    axis_jog_val[i] = 0;
  }
}

// *****************************************************************************
// ***   Public: Tick   ********************************************************
// *****************************************************************************
Result MpgJog::Tick(IJogMachine& m, uint32_t axis, int32_t scale, bool match_limits, int32_t wheel_clicks,
                    bool passed, uint32_t speed, uint32_t interval)
{
  Result result = Result::RESULT_OK;

  // Distance(in axis units) the picked axis can travel during one timer
  // period at its maximum rate($110 + axis). Zero if the option is off, no
  // axis is picked or the rate isn't known yet - jog isn't limited then.
  int32_t tick_distance = 0;
  if(match_limits && (axis < AXIS_CNT) && (scale > 0))
  {
    // Maximum feed is in report units per minute x 100: times the units
    // scaler, divided by 100 * 60 * 1000 gives axis units per ms. 64 bits:
    // the product doesn't fit 32 for fast axes in imperial.
    tick_distance = (int32_t)(((uint64_t)m.GetAxisMaxFeedX100((uint8_t)axis) *
                               (uint64_t)m.GetReportUnitsScaler((uint8_t)axis) * interval) / 6000000u);
  }
  // Distance not travelled is kept for the next ticks, so slow axes(or big
  // steps) still get whole clicks; at most one period plus one click
  if(tick_distance > 0)
  {
    jog_allowance += tick_distance;
    if(jog_allowance > (tick_distance + scale)) jog_allowance = tick_distance + scale;
  }
  else
  {
    jog_allowance = 0;
  }

  // The wheel jogs the picked axis only while it is passed
  if(!passed)
  {
    // Not passed(any more): clicks still pending would move without the wheel
    ClearPending();
  }
  else if(axis < AXIS_CNT)
  {
    axis_jog_val[axis] += wheel_clicks;
  }
  else
  {
    ; // Do nothing - MISRA rule
  }

  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    if(axis_jog_val[i] != 0)
    {
      // Only the picked axis is limited: the allowance is its own
      bool limit = (tick_distance > 0) && (i == axis);
      int32_t clicks = axis_jog_val[i];
      int32_t max_pending = 0;
      if(limit)
      {
        int32_t max_clicks = jog_allowance / scale;
        if(clicks > max_clicks)
        {
          clicks = max_clicks;
        }
        else if(clicks < -max_clicks)
        {
          clicks = -max_clicks;
        }
        else
        {
          ; // Do nothing - MISRA rule
        }
        // Clicks that don't fit stay pending, no more than one period plus
        // one click; the rest is dropped
        max_pending = tick_distance / scale + 1;
      }
      if(clicks != 0)
      {
        int32_t distance = clicks * scale;
        // Lathe: clockwise moves the cutter to the work(X decreases)
        if((i == 0u) && m.IsLathe())
        {
          distance = -distance;
        }
        // 600 mm/min, or 21600 deg/min(one revolution per second)
        uint32_t feed_x100 = (m.IsRotaryAxis((uint8_t)i) ? 21600u : 600u) * 100u;
        if(((axis_jog_dir[i] < 0) && (clicks < 0)) || ((axis_jog_dir[i] > 0) && (clicks > 0)))
        {
          // Same direction: the wheel speed, at least 20 clicks per second
          feed_x100 = speed;
          if(feed_x100 < 20u) feed_x100 = 20u;
          // Units per second, then units x 100 per minute
          feed_x100 *= (uint32_t)scale;
          feed_x100 = feed_x100 * 60u / 10u;
        }
        else
        {
          // New direction: the fixed feed above makes the backlash move
          // quick(grblHAL moves the backlash at the requested feed)
          axis_jog_dir[i] = (clicks > 0) ? 1 : -1;
        }
        result = m.Jog((uint8_t)i, distance, feed_x100);
        if(limit) jog_allowance -= ((clicks < 0) ? -clicks : clicks) * scale;
        axis_jog_val[i] -= clicks;
      }
      // Pending above the limit is dropped; all of it if the jog failed,
      // or it would move unexpectedly when jog works again
      if(result.IsBad())
      {
        axis_jog_val[i] = 0;
      }
      else if(axis_jog_val[i] > max_pending)
      {
        axis_jog_val[i] = max_pending;
      }
      else if(axis_jog_val[i] < -max_pending)
      {
        axis_jog_val[i] = -max_pending;
      }
      else
      {
        ; // Do nothing - MISRA rule
      }
      // One axis at a time
      break;
    }
  }
  // As a code: Result has no copy constructor of its own
  return Result((Result::ResultCode)result);
}
