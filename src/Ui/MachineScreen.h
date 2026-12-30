//******************************************************************************
//  @file MachineScreen.h
//
//  @details Machine screen: position display(DRO), controller and panel
//           state, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The first operator screen of the 7" pendant. It only shows the state: the
//  inputs come from the operator panel(owner's team 2026-12-30: "the 7 inch
//  panel should only show the status, the inputs should be from the hardware
//  panel"). Left: the axis positions as the controller reports them(work or
//  machine coordinates, `$10`), the overrides, the panel selectors and the
//  panel message. Right: one indicator per panel button, lit while it is
//  pressed; the switches(Coolant, Opt Stop, Block Del) show the controller's
//  ON/OFF.
//
//******************************************************************************

#ifndef MachineScreen_h
#define MachineScreen_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <lvgl.h>
#include "PanelLinkCore.h"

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
    // ***   Public: Update - positions, state, panel buttons   ****************
    // *************************************************************************
    // grbl: the grblHAL link runs. msg: PanelCtrl's message, "" if none.
    void Update(const PanelLinkCore::Snapshot& s, bool grbl, const char* msg);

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
    // Panel button indicators
    struct Lamp
    {
      uint32_t bit;        // PANEL_BTN_*
      const char* name;
      uint32_t on_color;   // colour while pressed or ON
      lv_obj_t* box;
      uint32_t color;      // colour shown
      Text text;
    };
    static constexpr uint32_t LAMPS = 11u;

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
    Lamp lamp[LAMPS] = {};

    // *************************************************************************
    // ***   Private: helpers   ************************************************
    // *************************************************************************
    static void SetText(Text& t, const char* text);
    static lv_obj_t* MakeLabel(lv_obj_t* parent, const lv_font_t* font, uint32_t color);
    static lv_obj_t* MakeBox(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
    static void SetBoxColor(lv_obj_t* box, uint32_t& shown, uint32_t color);
};

#endif
