//******************************************************************************
//  @file MachineScreen.h
//
//  @details Machine screen: position display(DRO), controller and panel
//           state, touch buttons for the panel functions, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The first operator screen of the 7" pendant. Left: the axis positions as
//  the controller reports them(work or machine coordinates, `$10`), the
//  overrides and the panel message. Right: touch buttons for the panel
//  functions(Port/TouchInput.h has the rules):
//   FEED HOLD, RESET   always, once the grblHAL link runs
//   CYCLE START        asks to confirm
//   JOG -, JOG +       move only while held, axis and mode from the panel
//                      selectors(as the panel buttons)
//   RAPID, LUBE, TOOL DECL  held
//   COOLANT, OPT STOP, BLOCK DEL  a tap flips the switch
//  Every button but the two stops is greyed out while the panel link isn't
//  UP: without it the E-stop state is unknown. E-stop has no touch button.
//
//  Presses come from LVGL events; held levels are read from the buttons'
//  pressed state every loop(PollTouch()), so a finger that slides off, a
//  touch that is lost and a screen that isn't shown release them.
//
//******************************************************************************

#ifndef MachineScreen_h
#define MachineScreen_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <lvgl.h>
#include "PanelLinkCore.h"
#include "Port/TouchInput.h"

// *****************************************************************************
// ***   MachineScreen Class   *************************************************
// *****************************************************************************
class MachineScreen
{
  public:
    // *************************************************************************
    // ***   Public: Create - build the screen(not shown)   ********************
    // *************************************************************************
    void Create(void);

    // *************************************************************************
    // ***   Public: GetScreen - the LVGL screen object   **********************
    // *************************************************************************
    inline lv_obj_t* GetScreen(void) const {return scr;}

    // *************************************************************************
    // ***   Public: Update - positions, state, which buttons work   ***********
    // *************************************************************************
    // grbl: the grblHAL link runs. msg: PanelCtrl's message, "" if none.
    void Update(const PanelLinkCore::Snapshot& s, bool grbl, const char* msg, uint16_t toggled);

    // *************************************************************************
    // ***   Public: PollTouch - held levels into touch, every loop   **********
    // *************************************************************************
    void PollTouch(void);

    // *************************************************************************
    // ***   Public: GetTouch - the touch state for the panel task   ***********
    // *************************************************************************
    inline const TouchInput::State& GetTouch(void) const {return touch.Get();}

  private:
    // Text of a label as last set: set again only when it changes
    static constexpr uint32_t TEXT_LEN = 64u;
    struct Text
    {
      lv_obj_t* label;
      char shown[TEXT_LEN];
    };
    // Axis rows of the position display(GrblComm's AXIS_CNT)
    static constexpr uint32_t AXIS_ROWS = 6u;
    // Touch buttons
    struct Button
    {
      uint32_t bit;        // PANEL_BTN_*
      const char* name;
      uint32_t color;
      lv_obj_t* obj;
      Text text;
    };
    static constexpr uint32_t BUTTONS = 11u;
    // The confirmation closes by itself after this
    static constexpr uint32_t CONFIRM_MS = 10000u;

    lv_obj_t* scr = nullptr;
    lv_obj_t* state_box = nullptr;
    Text state = {};
    uint32_t state_color = 0u;
    lv_obj_t* link_box = nullptr;
    Text link = {};
    uint32_t link_color = 0u;
    lv_obj_t* axis_row[AXIS_ROWS] = {nullptr};
    Text axis_name[AXIS_ROWS] = {};
    Text axis_value[AXIS_ROWS] = {};
    Text units = {};
    Text info = {};
    Text panel = {};
    Text message = {};
    Button btn[BUTTONS] = {};
    // Cycle Start confirmation
    lv_obj_t* confirm = nullptr;
    uint32_t confirm_ms = 0u;
    // Buttons that work now
    bool starts_ok = false;
    bool stops_ok = false;
    TouchInput touch;

    // *************************************************************************
    // ***   Private: helpers   ************************************************
    // *************************************************************************
    static void SetText(Text& t, const char* text);
    static lv_obj_t* MakeLabel(lv_obj_t* parent, const lv_font_t* font, uint32_t color);
    static lv_obj_t* MakeBox(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
    static void SetBoxColor(lv_obj_t* box, uint32_t& shown, uint32_t color);
    lv_obj_t* MakeButton(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, Button& b);
    void ShowConfirm(bool show);

    // *************************************************************************
    // ***   Private: OnButton - LVGL event of a touch button   ****************
    // *************************************************************************
    static void OnButton(lv_event_t* e);

    // *************************************************************************
    // ***   Private: OnConfirm - Yes or No of the confirmation   **************
    // *************************************************************************
    static void OnConfirm(lv_event_t* e);
};

#endif
