//******************************************************************************
//  @file OverridePage.h
//
//  @details The OVERRIDE page: SmartPendant's OverrideCtrlScr on the 7"
//           screen, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Phase 3 of the screens port(README "Screens port"). As the 3.5" screen:
//   - the positions of three axes;
//   - FEED and SPEED override windows: a tap selects one(green border), then
//     the knob changes it(Logic/OverrideKnob, host-tested: 10 % steps while
//     more than 10 clicks are left, then 1 %, one step per UI period);
//     100% beside each resets it;
//   - FLOOD and MIST toggle the coolant(green while on);
//   - soft buttons: the frame's Run/Hold and Stop/Reset/Unlock.
//  Clicks turned before the page is shown are dropped. Before the grblHAL
//  link runs('g') nothing is sent.
//
//******************************************************************************

#ifndef OverridePage_h
#define OverridePage_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/IPage.h"
#include "Ui/Input.h"
#include "Ui/SoftButton.h"
#include "Ui/UiKit.h"
#include "Logic/OverrideKnob.h"

// *****************************************************************************
// ***   OverridePage Class   **************************************************
// *****************************************************************************
class OverridePage : public IPage, public IInput
{
  public:
    // *************************************************************************
    // ***   Public: IPage   ***************************************************
    // *************************************************************************
    virtual const char* GetName(void) const {return "OVERRIDE";}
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
    static constexpr uint32_t AXIS_ROWS = 3u;

    lv_obj_t* axis_box[AXIS_ROWS] = {nullptr};
    UiKit::Text axis_name[AXIS_ROWS] = {};
    UiKit::Text axis_val[AXIS_ROWS] = {};
    uint32_t axis_rows = 0u;

    SoftButton feed_dw;
    SoftButton feed_reset_btn;
    bool feed_selected = false;
    SoftButton speed_dw;
    SoftButton speed_reset_btn;
    bool speed_selected = false;
    SoftButton flood_btn;
    SoftButton mist_btn;

    OverrideKnob knob;

    // *************************************************************************
    // ***   Private: Select - the override the knob changes   ***************
    // *************************************************************************
    void Select(bool feed, bool speed);

    // *************************************************************************
    // ***   Private: OnButton - SoftButton callback   *************************
    // *************************************************************************
    static void OnButton(void* param, const void* ptr);
};

#endif
