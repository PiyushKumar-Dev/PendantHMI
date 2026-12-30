//******************************************************************************
//  @file PowerFeedPage.h
//
//  @details The POWER FEED page: SmartPendant's DelayControlScr on the 7"
//           screen, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Phase 3 of the screens port(README "Screens port"). As the 3.5" screen
//  (logic in Logic/PowerFeed, host-tested):
//   - a row per axis: name, the target position(tap to select it: green;
//     yellow while it differs from the position, otherwise red), the
//     position and the difference(target - position); on a lathe X shows
//     Radius or Diameter;
//   - scale buttons 0.001/0.01/0.1 mm(0.0001/0.001/0.01 inch): the knob
//     changes the selected target by that much;
//   - FEED: tap to select it, then the knob changes it(1 to 10000, report
//     feed units, 300 at start);
//   - soft buttons, in IDLE: Go!(one absolute jog of X, Y and Z to their
//     targets at that feed) and Current(the selected target to the axis
//     position); otherwise the frame's Run/Hold and Stop/Reset/Unlock.
//  Targets are taken from the positions when the page is set up(at start
//  and after the controller settings change) and when a jog ends. Before the
//  grblHAL link runs('g') nothing is sent.
//
//******************************************************************************

#ifndef PowerFeedPage_h
#define PowerFeedPage_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/IPage.h"
#include "Ui/Input.h"
#include "Ui/SoftButton.h"
#include "Ui/UiKit.h"
#include "Logic/PowerFeed.h"

// *****************************************************************************
// ***   PowerFeedPage Class   *************************************************
// *****************************************************************************
class PowerFeedPage : public IPage, public IInput
{
  public:
    // *************************************************************************
    // ***   Public: IPage   ***************************************************
    // *************************************************************************
    virtual const char* GetName(void) const {return "POWER FEED";}
    virtual Result Create(lv_obj_t* area);
    virtual Result Setup(void);
    virtual Result Show(void);
    virtual Result Hide(void);
    virtual Result TimerExpired(uint32_t interval);
    virtual Result ProcessCallback(const void* ptr);

    // *************************************************************************
    // ***   Public: OnKey, OnKnob   *******************************************
    // *************************************************************************
    virtual void OnKey(const Keys::Event& e) {(void)e;}
    virtual void OnKnob(int32_t clicks);

  private:
    static constexpr uint32_t AXIS_CNT = PowerFeed::AXIS_CNT;
    static constexpr uint32_t SCALE_CNT = PowerFeed::SCALE_CNT;

    UiKit::Text axis_name[AXIS_CNT] = {};
    SoftButton dw[AXIS_CNT];
    uint32_t dw_color[AXIS_CNT] = {0u};
    lv_obj_t* real_box[AXIS_CNT] = {nullptr};
    UiKit::Text real_val[AXIS_CNT] = {};
    lv_obj_t* diff_box[AXIS_CNT] = {nullptr};
    UiKit::Text diff_val[AXIS_CNT] = {};
    UiKit::Text x_mode_str = {};
    uint32_t axis_rows = 0u;

    SoftButton scale_btn[SCALE_CNT];
    lv_obj_t* feed_name = nullptr;
    SoftButton dw_feed;
    uint32_t feed_color = 0u;

    PowerFeed feed;

    // *************************************************************************
    // ***   Private: UpdateObjects - borders and scale buttons   ************
    // *************************************************************************
    void UpdateObjects(void);

    // *************************************************************************
    // ***   Private: OnButton - SoftButton callback   *************************
    // *************************************************************************
    static void OnButton(void* param, const void* ptr);
};

#endif
