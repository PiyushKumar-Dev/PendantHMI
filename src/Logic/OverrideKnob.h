//******************************************************************************
//  @file OverrideKnob.h
//
//  @details Knob clicks to feed and spindle override steps: the 3.5"
//           OverrideCtrlScr arithmetic without its screen, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  SmartPendant Application/OverrideCtrlScr.cpp, line for line: clicks are
//  added to the override that is selected(both, if both are), and every
//  Tick() sends at most one step of each: a coarse step(10 %) while more
//  than 10 clicks are left, otherwise a fine one(1 %). Host-tested against
//  the real GrblComm(test/host/override_power_feed.cpp).
//
//******************************************************************************

#ifndef OverrideKnob_h
#define OverrideKnob_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/PendantLogic.h"

// *****************************************************************************
// ***   OverrideKnob Class   **************************************************
// *****************************************************************************
class OverrideKnob
{
  public:
    // *************************************************************************
    // ***   Public: Clear - clicks not sent yet are dropped   *****************
    // *************************************************************************
    inline void Clear(void) {feed_val = 0; speed_val = 0;}

    // *************************************************************************
    // ***   Public: Add - knob clicks, for the selected override(s)   *********
    // *************************************************************************
    void Add(int32_t clicks, bool feed_selected, bool speed_selected);

    // *************************************************************************
    // ***   Public: Tick - one step of each override at most   ****************
    // *************************************************************************
    Result Tick(GrblComm& gc);

    // *************************************************************************
    // ***   Public: GetFeed, GetSpeed - clicks not sent yet   *****************
    // *************************************************************************
    inline int32_t GetFeed(void) const {return feed_val;}
    inline int32_t GetSpeed(void) const {return speed_val;}

  private:
    int32_t feed_val = 0;
    int32_t speed_val = 0;
};

#endif
