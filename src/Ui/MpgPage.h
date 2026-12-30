//******************************************************************************
//  @file MpgPage.h
//
//  @details The MPG page: SmartPendant's DirectControlScr on the 7" screen,
//           header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Phase 1 of the screens port(README "Screens port"). What the 3.5" jog
//  screen does, laid out for 800 x 480:
//   - a row per axis: name, position, <0>(ZeroAxis). The first tap on a
//     position picks the axis(green border), a tap on the picked one opens
//     the value box to set its position(SetAxisPosition);
//   - lathe: the X name is a button for Radius/Diameter(G8/G7), the mode is
//     shown in the X position;
//   - four scale buttons: the MPG feeds of NVM(metric, imperial or rotary
//     for the picked axis), 1/10/100/1000 rpm for the spindle;
//   - spindle: a tap picks it(and resets a speed override not 100%); then
//     the knob changes the speed, sent at once while it runs; CW/CCW and
//     START/STOP;
//   - Home(middle soft button) when the controller has homing enabled;
//   - <0>, X mode and the spindle buttons only while in control and IDLE or
//     JOG; otherwise the value box closes.
//  The handwheel jogs the picked axis(Logic/MpgJog, host-tested): the page
//  claims the wheel while an axis is picked, and the panel passes its clicks
//  only in MPG mode, after its own MPG settled. Knob clicks never jog. On
//  Show() no axis is picked and earlier clicks are dropped; Hide() gives the
//  wheel back and drops pending clicks.
//  Before the grblHAL link runs('g') the page sends nothing.
//
//******************************************************************************

#ifndef MpgPage_h
#define MpgPage_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/IPage.h"
#include "Ui/Input.h"
#include "Ui/SoftButton.h"
#include "Ui/UiKit.h"
#include "Logic/MpgJog.h"

// *****************************************************************************
// ***   MpgPage Class   *******************************************************
// *****************************************************************************
class MpgPage : public IPage, public IInput
{
  public:
    // *************************************************************************
    // ***   Public: IPage   ***************************************************
    // *************************************************************************
    virtual const char* GetName(void) const {return "MPG";}
    virtual Result Create(lv_obj_t* area);
    virtual Result Setup(void);
    virtual Result Show(void);
    virtual Result Hide(void);
    virtual Result TimerExpired(uint32_t interval);
    virtual Result ProcessCallback(const void* ptr);

    // *************************************************************************
    // ***   Public: OnKey, OnKnob - knob changes the spindle speed only   *****
    // *************************************************************************
    virtual void OnKey(const Keys::Event& e) {(void)e;}
    virtual void OnKnob(int32_t clicks);

  private:
    static constexpr uint32_t AXIS_CNT = MpgJog::AXIS_CNT;
    static constexpr uint32_t SCALE_CNT = 4u;
    // Spindle speed shown is not updated this long after a change
    static constexpr uint32_t SPINDLE_HOLD_MS = 1000u;

    // Axis rows
    SoftButton dw[AXIS_CNT];
    UiKit::Text axis_name[AXIS_CNT] = {};
    SoftButton zero_btn[AXIS_CNT];
    bool dw_selected[AXIS_CNT] = {false};
    // Lathe: Radius/Diameter
    SoftButton x_mode_btn;
    UiKit::Text x_mode_str = {};
    // Rows on the screen(GetLimitedNumberOfAxis())
    uint32_t axis_rows = 0u;

    // Scale buttons
    SoftButton scale_btn[SCALE_CNT];
    char scale_str[SCALE_CNT][12u] = {{0}};
    int32_t scale_val[SCALE_CNT] = {0};
    uint32_t scale_sel = 2u;

    // Spindle
    SoftButton spindle_dw;
    bool spindle_selected = false;
    int32_t spindle_speed = 0;
    int32_t spindle_min = 0;
    int32_t spindle_max = 0;
    SoftButton spindle_dir_btn;
    SoftButton spindle_ctrl_btn;
    int32_t spindle_jog_val = 0;
    uint32_t spindle_change_ms = 0u;

    UiKit::Text version = {};

    // Picked axis, AXIS_CNT for none
    uint32_t axis = AXIS_CNT;
    // Units per click
    int32_t scale = 1;
    // The wheel jog
    MpgJog jog;
    // Last count of the wheel clicks passed to this page
    int32_t wheel_last = 0;
    bool shown = false;

    // *************************************************************************
    // ***   Private: SelectDw - border of the position windows   ***********
    // *************************************************************************
    void SelectDw(uint32_t idx);

    // *************************************************************************
    // ***   Private: SelectSpindle   ******************************************
    // *************************************************************************
    void SelectSpindle(bool sel);

    // *************************************************************************
    // ***   Private: SetSpindleNumber - clamped as DataWindow::SetNumber   **
    // *************************************************************************
    void SetSpindleNumber(int32_t n);

    // *************************************************************************
    // ***   Private: UpdateScaleButtons   *************************************
    // *************************************************************************
    void UpdateScaleButtons(void);

    // *************************************************************************
    // ***   Private: OnButton - SoftButton callback   *************************
    // *************************************************************************
    static void OnButton(void* param, const void* ptr);
};

#endif
