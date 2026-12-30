//******************************************************************************
//  @file SoftButton.cpp
//
//  @details A touch button with the behaviour of the 3.5" pendant's UiButton,
//           source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/SoftButton.h"
#include "Ui/UiKit.h"

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
void SoftButton::Create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, const char* text,
                        const lv_font_t* font)
{
  btn = UiKit::MakeButton(parent, x, y, w, h, text, font);
  lv_obj_add_event_cb(btn, OnClick, LV_EVENT_CLICKED, this);
  shown = false;
  lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);
}

// *****************************************************************************
// ***   Public: SetCallback   *************************************************
// *****************************************************************************
void SoftButton::SetCallback(UiCallback cb, void* param)
{
  callback = cb;
  callback_param = param;
}

// *****************************************************************************
// ***   Public: SetString   ***************************************************
// *****************************************************************************
void SoftButton::SetString(const char* text)
{
  UiKit::SetButtonText(btn, text);
}

// *****************************************************************************
// ***   Public: SetPressed   **************************************************
// *****************************************************************************
void SoftButton::SetPressed(bool pressed)
{
  if((btn != nullptr) && (pressed != pressed_shown))
  {
    pressed_shown = pressed;
    if(pressed) lv_obj_add_state(btn, LV_STATE_CHECKED);
    else lv_obj_remove_state(btn, LV_STATE_CHECKED);
  }
}

// *****************************************************************************
// ***   Public: SetColor   ****************************************************
// *****************************************************************************
void SoftButton::SetColor(uint32_t color)
{
  if(btn != nullptr) lv_obj_set_style_bg_color(btn, lv_color_hex(color), 0);
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
void SoftButton::Show(void)
{
  shown = true;
  UiKit::SetShown(btn, true);
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
void SoftButton::Hide(void)
{
  shown = false;
  SetPressed(false);
  UiKit::SetShown(btn, false);
}

// *****************************************************************************
// ***   Public: Enable   ******************************************************
// *****************************************************************************
void SoftButton::Enable(void)
{
  active = true;
  if(btn != nullptr) lv_obj_remove_state(btn, LV_STATE_DISABLED);
}

// *****************************************************************************
// ***   Public: Disable   *****************************************************
// *****************************************************************************
void SoftButton::Disable(void)
{
  active = false;
  SetPressed(false);
  if(btn != nullptr) lv_obj_add_state(btn, LV_STATE_DISABLED);
}

// *****************************************************************************
// ***   Public: SendCallback   ************************************************
// *****************************************************************************
void SoftButton::SendCallback(void)
{
  if(callback != nullptr) callback(callback_param, this);
}

// *****************************************************************************
// ***   Private: OnClick   ****************************************************
// *****************************************************************************
void SoftButton::OnClick(lv_event_t* e)
{
  SoftButton* b = static_cast<SoftButton*>(lv_event_get_user_data(e));
  if((b != nullptr) && b->shown && b->active)
  {
    b->SendCallback();
  }
}
