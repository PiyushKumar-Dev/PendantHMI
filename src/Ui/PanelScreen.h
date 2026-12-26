//******************************************************************************
//  @file PanelScreen.h
//
//  @details Bring-up screen: live operator panel state and a touch test, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  A bench screen, not the operator UI. It shows what the panel link
//  receives(the `latest` view, like the serial line) and where the screen is
//  touched. It starts nothing.
//
//******************************************************************************

#ifndef PanelScreen_h
#define PanelScreen_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <lvgl.h>
#include "PanelLink/PanelI2cReader.h"

// *****************************************************************************
// ***   PanelScreen Class   ***************************************************
// *****************************************************************************
class PanelScreen
{
  public:
    // *************************************************************************
    // ***   Public: Create - build the widgets on the active screen   *********
    // *************************************************************************
    void Create(void);

    // *************************************************************************
    // ***   Public: Update - show link state and inputs   *********************
    // *************************************************************************
    void Update(const PanelLinkCore::Snapshot& s, const PanelI2cReader::Stats& r);

    // *************************************************************************
    // ***   Public: ShowTouch - touch point, or none   ************************
    // *************************************************************************
    void ShowTouch(bool touched, int32_t x, int32_t y);

  private:
    // Text of a label as last set: set again only when it changes
    static constexpr uint32_t TEXT_LEN = 96u;
    struct Text
    {
      lv_obj_t* label;
      char shown[TEXT_LEN];
    };

    // Link state box and its text
    lv_obj_t* status_box = nullptr;
    Text status = {};
    uint32_t status_color = 0u;
    // One box per button and its on/off state(2 = not drawn yet)
    lv_obj_t* btn_box[PANEL_BTN_COUNT] = {};
    uint8_t btn_shown[PANEL_BTN_COUNT] = {};
    // Selector values
    Text sel[PANEL_SEL_COUNT] = {};
    // Handwheel, flags, counters, touch
    Text mpg = {};
    Text info = {};
    Text touch_text = {};
    // Dot that follows the finger
    lv_obj_t* touch_dot = nullptr;
    bool touch_shown = false;

    // *************************************************************************
    // ***   Private: SetText - set a label when its text changed   ************
    // *************************************************************************
    static void SetText(Text& t, const char* text);

    // *************************************************************************
    // ***   Private: MakeLabel   **********************************************
    // *************************************************************************
    static lv_obj_t* MakeLabel(lv_obj_t* parent, const lv_font_t* font, uint32_t color);

    // *************************************************************************
    // ***   Private: MakeBox - plain rectangle   ******************************
    // *************************************************************************
    static lv_obj_t* MakeBox(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
};

#endif
