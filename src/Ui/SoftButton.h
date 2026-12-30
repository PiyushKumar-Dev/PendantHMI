//******************************************************************************
//  @file SoftButton.h
//
//  @details A touch button with the behaviour of the 3.5" pendant's UiButton,
//           header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  As UiButton: shown or hidden, active or not, drawn pressed while its
//  physical button is held(SetPressed()), and a callback with the button's
//  own address when it is tapped(released on the button) or when its
//  physical button is released(SendCallback()). The callback compares the
//  address, as the 3.5" screens do(`ptr == &left_btn`).
//
//******************************************************************************

#ifndef SoftButton_h
#define SoftButton_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include <lvgl.h>

// Callback: param as given to SetCallback(), ptr the button
typedef void (*UiCallback)(void* param, const void* ptr);

// *****************************************************************************
// ***   SoftButton Class   ****************************************************
// *****************************************************************************
class SoftButton
{
  public:
    // *************************************************************************
    // ***   Public: Create - hidden until Show()   ****************************
    // *************************************************************************
    void Create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, const char* text, const lv_font_t* font);

    // *************************************************************************
    // ***   Public: SetCallback   *********************************************
    // *************************************************************************
    void SetCallback(UiCallback cb, void* param);

    // *************************************************************************
    // ***   Public: SetString   ***********************************************
    // *************************************************************************
    void SetString(const char* text);

    // *************************************************************************
    // ***   Public: SetPressed - drawn pressed   ******************************
    // *************************************************************************
    void SetPressed(bool pressed);

    // *************************************************************************
    // ***   Public: SetColor - background colour   ****************************
    // *************************************************************************
    void SetColor(uint32_t color);

    // *************************************************************************
    // ***   Public: Show, Hide, IsShow   **************************************
    // *************************************************************************
    void Show(void);
    void Hide(void);
    inline bool IsShow(void) const {return shown;}

    // *************************************************************************
    // ***   Public: Enable, Disable, IsActive   *******************************
    // *************************************************************************
    void Enable(void);
    void Disable(void);
    inline bool IsActive(void) const {return active;}

    // *************************************************************************
    // ***   Public: SendCallback - as a tap   *********************************
    // *************************************************************************
    void SendCallback(void);

    // *************************************************************************
    // ***   Public: GetObj - the LVGL button   ********************************
    // *************************************************************************
    inline lv_obj_t* GetObj(void) const {return btn;}

  private:
    lv_obj_t* btn = nullptr;
    UiCallback callback = nullptr;
    void* callback_param = nullptr;
    bool shown = false;
    bool active = true;
    bool pressed_shown = false;

    // *************************************************************************
    // ***   Private: OnClick - LVGL event   ***********************************
    // *************************************************************************
    static void OnClick(lv_event_t* e);
};

#endif
