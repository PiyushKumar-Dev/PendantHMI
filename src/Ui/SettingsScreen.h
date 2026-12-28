//******************************************************************************
//  @file SettingsScreen.h
//
//  @details Settings screen: the grblHAL link and operator panel settings,
//           header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The settings of SmartPendant's General tab that the ESP32 uses, with the
//  same names, values and limits(SmartPendant Application/SettingsScr.cpp):
//   MPG request, UART baud rate, Transport     tap: next value
//   Frame attempts, Min ack timeout            number, apply at once
//   Operator panel, Panel takes control        tap: on/off
//   Panel timeout, jog feed, ZRN feed, MPG counts/detent, Lube and Declamp
//   aux port, Declamp spin-down                number(PanelTask reads them
//                                              again within a second)
//  Baud rate and transport apply when the link starts: "(reboot)" shows a
//  stored value that differs from the one in use.
//
//  A number is typed on a number keyboard; a value out of range is refused
//  and the limits are shown. Every change is one write to flash(NVM).
//
//******************************************************************************

#ifndef SettingsScreen_h
#define SettingsScreen_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <lvgl.h>
#include <stdint.h>

// *****************************************************************************
// ***   SettingsScreen Class   ************************************************
// *****************************************************************************
class SettingsScreen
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
    // ***   Public: Update - show the stored values   *************************
    // *************************************************************************
    void Update(void);

  private:
    static constexpr uint32_t TEXT_LEN = 48u;
    static constexpr uint32_t ROWS = 14u;
    struct Text
    {
      lv_obj_t* label;
      char shown[TEXT_LEN];
    };
    struct Row
    {
      lv_obj_t* obj;
      Text value;
      uint32_t idx;  // index in the row table
    };

    lv_obj_t* scr = nullptr;
    Row row[ROWS] = {};
    Text status = {};
    // Number editor
    lv_obj_t* editor = nullptr;
    lv_obj_t* edit_title = nullptr;
    lv_obj_t* edit_range = nullptr;
    lv_obj_t* edit_text = nullptr;
    lv_obj_t* edit_error = nullptr;
    uint32_t edit_idx = 0u;

    // *************************************************************************
    // ***   Private: helpers   ************************************************
    // *************************************************************************
    static void SetText(Text& t, const char* text);
    static void FormatValue(uint32_t idx, char* buf, uint32_t size);
    void Store(uint32_t idx, int32_t value);
    void OpenEditor(uint32_t idx);
    void CloseEditor(void);

    // *************************************************************************
    // ***   Private: OnRow - a row was tapped   *******************************
    // *************************************************************************
    static void OnRow(lv_event_t* e);

    // *************************************************************************
    // ***   Private: OnKeyboard - OK or close on the number keyboard   ********
    // *************************************************************************
    static void OnKeyboard(lv_event_t* e);
};

#endif
