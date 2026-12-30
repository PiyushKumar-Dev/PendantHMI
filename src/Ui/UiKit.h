//******************************************************************************
//  @file UiKit.h
//
//  @details Small LVGL helpers of the operator UI: colours, labels, boxes,
//           buttons, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The frame(Ui/Frame) has the layout of the 3.5" pendant's Application on
//  the 800 x 480 panel: page header on top, the screen area, the status box
//  and the two soft buttons at the bottom. Sizes here are the 7" choice(the
//  3.5" sizes are for 320 x 480 portrait).
//
//******************************************************************************

#ifndef UiKit_h
#define UiKit_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include <lvgl.h>

// *****************************************************************************
// ***   UiKit   ***************************************************************
// *****************************************************************************
namespace UiKit
{
  // Colours(the 3.5" names where it has one)
  static constexpr uint32_t COLOR_BG = 0x303030u;      // COLOR_DARKGREY background
  static constexpr uint32_t COLOR_BLACK = 0x000000u;
  static constexpr uint32_t COLOR_WHITE = 0xFFFFFFu;
  static constexpr uint32_t COLOR_GREY = 0x808080u;
  static constexpr uint32_t COLOR_RED = 0xE53935u;
  static constexpr uint32_t COLOR_GREEN = 0x43A047u;
  static constexpr uint32_t COLOR_BLUE = 0x1E5AA8u;
  static constexpr uint32_t COLOR_YELLOW = 0xFDD835u;
  static constexpr uint32_t COLOR_BUTTON = 0x455A64u;
  static constexpr uint32_t COLOR_PRESSED = 0x29B6F6u;
  static constexpr uint32_t COLOR_INACTIVE = 0x37474Fu;

  // Frame layout
  static constexpr int32_t SCREEN_W = 800;
  static constexpr int32_t SCREEN_H = 480;
  static constexpr int32_t HEADER_H = 56;
  static constexpr int32_t SOFT_BTN_H = 48;
  static constexpr int32_t STATUS_H = 48;
  static constexpr int32_t STATUS_Y = SCREEN_H - SOFT_BTN_H - STATUS_H - 2;
  static constexpr int32_t SOFT_BTN_Y = SCREEN_H - SOFT_BTN_H;
  // Area given to a page: under the header, above the status box
  static constexpr int32_t AREA_Y = HEADER_H + 2;
  static constexpr int32_t AREA_H = STATUS_Y - AREA_Y - 2;
  static constexpr int32_t BORDER_W = 4;

  // Text of a label as last set: set again only when it changes
  static constexpr uint32_t TEXT_LEN = 96u;
  struct Text
  {
    lv_obj_t* label;
    char shown[TEXT_LEN];
  };

  // ***************************************************************************
  // ***   SetText - set a label when its text changed   ***********************
  // ***************************************************************************
  void SetText(Text& t, const char* text);

  // ***************************************************************************
  // ***   MakeLabel   *********************************************************
  // ***************************************************************************
  lv_obj_t* MakeLabel(lv_obj_t* parent, const lv_font_t* font, uint32_t color);

  // ***************************************************************************
  // ***   MakeBox - plain rectangle, not clickable   **************************
  // ***************************************************************************
  lv_obj_t* MakeBox(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);

  // ***************************************************************************
  // ***   MakeButton - button with a centred label   ************************
  // ***************************************************************************
  // The label is the button's first child.
  lv_obj_t* MakeButton(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, const char* text,
                       const lv_font_t* font);

  // ***************************************************************************
  // ***   SetButtonText   *****************************************************
  // ***************************************************************************
  void SetButtonText(lv_obj_t* btn, const char* text);

  // ***************************************************************************
  // ***   SetShown - hidden flag   ********************************************
  // ***************************************************************************
  void SetShown(lv_obj_t* obj, bool shown);

  // ***************************************************************************
  // ***   FormatFixed - value / 10^decimals with that many decimals   ********
  // ***************************************************************************
  // As GrblComm::ValueToString: -1500 with 3 decimals is "-1.500".
  void FormatFixed(char* buf, uint32_t size, int32_t value, uint32_t decimals);
}

#endif
