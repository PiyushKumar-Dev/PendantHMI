//******************************************************************************
//  @file MpgJog.h
//
//  @details The handwheel jog of the MPG page: the jog part of the 3.5"
//           pendant's DirectControlScr::TimerExpired(), header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Moved out of the screen so it can be host-tested(test/host/mpg_jog.cpp);
//  the arithmetic is SmartPendant's, line for line:
//   - clicks of the panel handwheel pass to the axis picked on the page only
//     while PanelCtrl passes the wheel(its MPG mode, its own MPG settled);
//     when it stops passing, every pending click is dropped;
//   - one axis jogs per tick, with all its pending clicks, distance = clicks
//     x scale; on a lathe X is inverted;
//   - the feed follows the wheel speed(clicks per second x scale, at least
//     20 clicks/s) while the direction stays, and is 600 mm/min(21600
//     deg/min rotary) on the first click of a new direction, for a quick
//     backlash move;
//   - "Match machine speed limits"(NVM MPG_MATCH_SPEED_LIMITS): the picked
//     axis moves at most what it can travel at its $110.. rate; the rest
//     stays pending up to one period plus one click, above that it is
//     dropped(no running on after the wheel stops);
//   - a jog that fails drops all pending clicks of the axis.
//  ClickSpeed is InputDrv's encoder speed: clicks per second from the time
//  between clicks.
//
//******************************************************************************

#ifndef MpgJog_h
#define MpgJog_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include "Framework/Result.h"

// *****************************************************************************
// ***   IJogMachine - what the jog needs from GrblComm   **********************
// *****************************************************************************
class IJogMachine
{
  public:
    virtual ~IJogMachine() {}
    // GrblComm::Jog(axis, distance, feed_x100, false)
    virtual Result Jog(uint8_t axis, int32_t distance, uint32_t feed_x100) = 0;
    // GrblComm::GetAxisMaxFeedX100()
    virtual uint32_t GetAxisMaxFeedX100(uint8_t axis) = 0;
    // GrblComm::GetReportUnitsScaler(axis)
    virtual int32_t GetReportUnitsScaler(uint8_t axis) = 0;
    // GrblComm::IsRotaryAxis()
    virtual bool IsRotaryAxis(uint8_t axis) = 0;
    // Mode of operation is lathe
    virtual bool IsLathe(void) = 0;
};

// *****************************************************************************
// ***   ClickSpeed Class   ****************************************************
// *****************************************************************************
class ClickSpeed
{
  public:
    // *************************************************************************
    // ***   Public: Add - clicks(any sign) seen at now_ms   *******************
    // *************************************************************************
    void Add(int32_t clicks, uint32_t now_ms);

    // *************************************************************************
    // ***   Public: Get - clicks per second of the last batch   ***************
    // *************************************************************************
    inline uint32_t Get(void) const {return speed;}

  private:
    uint32_t last_ms = 0u;
    uint32_t speed = 0u;
};

// *****************************************************************************
// ***   MpgJog Class   ********************************************************
// *****************************************************************************
class MpgJog
{
  public:
    // GrblComm::AXIS_CNT; axis == AXIS_CNT: none picked
    static constexpr uint32_t AXIS_CNT = 6u;

    // *************************************************************************
    // ***   Public: Reset - pending clicks and directions(Show())   ***********
    // *************************************************************************
    void Reset(void);

    // *************************************************************************
    // ***   Public: ClearPending - pending clicks only(Hide())   **************
    // *************************************************************************
    void ClearPending(void);

    // *************************************************************************
    // ***   Public: Tick - one timer period   *********************************
    // *************************************************************************
    // axis: picked axis, AXIS_CNT for none. scale: units per click.
    // wheel_clicks: passed since the last tick; passed: PanelCtrl passes the
    // wheel now. speed: ClickSpeed::Get(). interval: the period, ms.
    // Returns the result of the jog sent, RESULT_OK if none.
    Result Tick(IJogMachine& m, uint32_t axis, int32_t scale, bool match_limits, int32_t wheel_clicks,
                bool passed, uint32_t speed, uint32_t interval);

    // *************************************************************************
    // ***   Public: GetPending - clicks not jogged yet, for tests   ***********
    // *************************************************************************
    inline int32_t GetPending(uint32_t axis) const {return (axis < AXIS_CNT) ? axis_jog_val[axis] : 0;}

  private:
    // Clicks not jogged yet
    int32_t axis_jog_val[AXIS_CNT] = {0};
    // Direction of the last jog of each axis
    int32_t axis_jog_dir[AXIS_CNT] = {0};
    // Distance the picked axis could travel at its maximum rate, but wasn't
    // asked to(Match machine speed limits)
    int32_t jog_allowance = 0;
};

#endif
