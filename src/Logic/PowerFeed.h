//******************************************************************************
//  @file PowerFeed.h
//
//  @details Power feed: the 3.5" DelayControlScr without its screen, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  SmartPendant Application/DelayControlScr.cpp, line for line:
//   - a target position per axis, set to the axis position by Setup(), by
//     Current(selected axis, in IDLE) and for every axis when a jog ends(JOG
//     to IDLE: a target that can't be reached in whole steps would stay
//     "different");
//   - the knob changes the selected target by the scale(1/10/100 units:
//     0.001/0.01/0.1 mm or 0.0001/0.001/0.01 inch), or with no axis selected
//     the feed(1 to 10000, 300 at start, report feed units);
//   - Go(IDLE only): one absolute jog to the X, Y and Z targets at that feed
//     (GrblComm::JogMultiple(): only in control, only the axes the
//     controller has).
//  Not IDLE: Go and Current are not handled(the frame's Run/Hold and
//  Stop/Reset/Unlock). One difference: a target changed by the knob is
//  limited to the int32_t range(the 3.5" sum could overflow).
//  Host-tested against the real GrblComm(test/host/override_power_feed.cpp).
//
//******************************************************************************

#ifndef PowerFeed_h
#define PowerFeed_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/PendantLogic.h"

// *****************************************************************************
// ***   PowerFeed Class   *****************************************************
// *****************************************************************************
class PowerFeed
{
  public:
    static constexpr uint32_t AXIS_CNT = GrblComm::AXIS_CNT;
    static constexpr int32_t FEED_MIN = 1;
    static constexpr int32_t FEED_MAX = 10000;
    static constexpr int32_t FEED_START = 300;
    static constexpr uint32_t SCALE_CNT = 3u;

    // *************************************************************************
    // ***   Public: Setup - targets at the positions, feed and scale   *******
    // *************************************************************************
    void Setup(GrblComm& gc);

    // *************************************************************************
    // ***   Public: Tick - a jog ended: targets at the positions   ***********
    // *************************************************************************
    void Tick(GrblComm& gc);

    // *************************************************************************
    // ***   Public: SelectAxis - AXIS_CNT: the feed   *************************
    // *************************************************************************
    inline void SelectAxis(uint32_t a) {axis = (a < AXIS_CNT) ? a : AXIS_CNT;}
    inline uint32_t GetAxis(void) const {return axis;}

    // *************************************************************************
    // ***   Public: SetScale - button 0, 1 or 2   *****************************
    // *************************************************************************
    void SetScale(uint32_t button);
    inline int32_t GetScale(void) const {return scale;}

    // *************************************************************************
    // ***   Public: OnKnob - target of the selected axis, or the feed   ******
    // *************************************************************************
    void OnKnob(int32_t clicks);

    // *************************************************************************
    // ***   Public: Go - left button; ERR_UNHANDLED_REQUEST if not IDLE   ****
    // *************************************************************************
    Result Go(GrblComm& gc);

    // *************************************************************************
    // ***   Public: Current - right button; ERR_UNHANDLED_REQUEST if not IDLE
    // *************************************************************************
    Result Current(GrblComm& gc);

    // *************************************************************************
    // ***   Public: values shown   ********************************************
    // *************************************************************************
    inline int32_t GetTarget(uint32_t a) const {return (a < AXIS_CNT) ? target[a] : 0;}
    inline int32_t GetFeed(void) const {return feed;}
    // Target minus position
    int32_t GetDifference(GrblComm& gc, uint32_t a) const;

  private:
    int32_t target[AXIS_CNT] = {0};
    int32_t feed = FEED_START;
    // Selected axis, AXIS_CNT: the feed
    uint32_t axis = AXIS_CNT;
    int32_t scale = 10;
    // State seen last, to find the end of a jog
    GrblComm::state_t grbl_state = GrblComm::UNKNOWN;

    // *************************************************************************
    // ***   Private: ResetTargets - all targets at the positions   ***********
    // *************************************************************************
    void ResetTargets(GrblComm& gc);
};

#endif
