//******************************************************************************
//  @file PowerFeed.cpp
//
//  @details Power feed: the 3.5" DelayControlScr without its screen, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Logic/PowerFeed.h"

// *****************************************************************************
// ***   Public: Setup   *******************************************************
// *****************************************************************************
void PowerFeed::Setup(GrblComm& gc)
{
  // Get current position at startup
  ResetTargets(gc);
  feed = FEED_START;
  // Set scale 0.01 mm
  scale = 10;
}

// *****************************************************************************
// ***   Public: Tick   ********************************************************
// *****************************************************************************
void PowerFeed::Tick(GrblComm& gc)
{
  GrblComm::state_t new_state = gc.GetState();
  if(new_state != grbl_state)
  {
    // A jog ended: a target can't always be matched with whole steps, the
    // window would stay "different" though the axis doesn't move any more
    if((grbl_state == GrblComm::JOG) && (new_state == GrblComm::IDLE))
    {
      ResetTargets(gc);
    }
    grbl_state = new_state;
  }
}

// *****************************************************************************
// ***   Public: SetScale   ****************************************************
// *****************************************************************************
void PowerFeed::SetScale(uint32_t button)
{
  if(button == 0u)
  {
    scale = 1;
  }
  else if(button == 1u)
  {
    scale = 10;
  }
  else if(button == 2u)
  {
    scale = 100;
  }
  else
  {
    ; // Do nothing - MISRA rule
  }
}

// *****************************************************************************
// ***   Public: OnKnob   ******************************************************
// *****************************************************************************
void PowerFeed::OnKnob(int32_t clicks)
{
  if(clicks != 0)
  {
    if(axis < AXIS_CNT)
    {
      // Change distance, within the int32_t range
      int64_t n = (int64_t)target[axis] + (int64_t)clicks * (int64_t)scale;
      if(n > (int64_t)INT32_MAX) n = (int64_t)INT32_MAX;
      if(n < (int64_t)INT32_MIN) n = (int64_t)INT32_MIN;
      target[axis] = (int32_t)n;
    }
    else
    {
      // Change feed, within its limits
      int64_t f = (int64_t)feed + (int64_t)clicks;
      if(f < (int64_t)FEED_MIN) f = (int64_t)FEED_MIN;
      if(f > (int64_t)FEED_MAX) f = (int64_t)FEED_MAX;
      feed = (int32_t)f;
    }
  }
}

// *****************************************************************************
// ***   Public: Go   **********************************************************
// *****************************************************************************
Result PowerFeed::Go(GrblComm& gc)
{
  Result result = Result::RESULT_OK;
  if(gc.GetState() == GrblComm::IDLE)
  {
    (void)gc.JogMultiple(target[GrblComm::AXIS_X], target[GrblComm::AXIS_Y], target[GrblComm::AXIS_Z],
                         (uint32_t)feed * 100u, true);
  }
  else
  {
    result = Result::ERR_UNHANDLED_REQUEST;
  }
  return Result((Result::ResultCode)result);
}

// *****************************************************************************
// ***   Public: Current   *****************************************************
// *****************************************************************************
Result PowerFeed::Current(GrblComm& gc)
{
  Result result = Result::RESULT_OK;
  if(gc.GetState() == GrblComm::IDLE)
  {
    // The selected window only
    if(axis < gc.GetLimitedNumberOfAxis(AXIS_CNT)) target[axis] = gc.GetAxisPosition((uint8_t)axis);
  }
  else
  {
    result = Result::ERR_UNHANDLED_REQUEST;
  }
  return Result((Result::ResultCode)result);
}

// *****************************************************************************
// ***   Public: GetDifference   ***********************************************
// *****************************************************************************
int32_t PowerFeed::GetDifference(GrblComm& gc, uint32_t a) const
{
  int32_t diff = 0;
  if(a < AXIS_CNT)
  {
    // Shown as the 3.5" DataWindow takes it: an int32_t
    diff = (int32_t)((int64_t)target[a] - (int64_t)gc.GetAxisPosition((uint8_t)a));
  }
  return diff;
}

// *****************************************************************************
// ***   Private: ResetTargets   ***********************************************
// *****************************************************************************
void PowerFeed::ResetTargets(GrblComm& gc)
{
  for(uint32_t i = 0u; i < gc.GetLimitedNumberOfAxis(AXIS_CNT); i++)
  {
    target[i] = gc.GetAxisPosition((uint8_t)i);
  }
}
