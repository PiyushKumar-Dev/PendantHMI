//******************************************************************************
//  @file MsgBox.cpp
//
//  @details Message box of the operator UI: the 3.5" pendant's MsgBox, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/MsgBox.h"
#include "Ui/UiKit.h"

using namespace UiKit;

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
void MsgBox::Create(void)
{
  // Shadow over everything: takes the touches meant for what is under it
  shadow = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(shadow, 0, 0);
  lv_obj_set_size(shadow, SCREEN_W, SCREEN_H);
  lv_obj_set_style_bg_color(shadow, lv_color_hex(COLOR_BLACK), 0);
  lv_obj_set_style_bg_opa(shadow, LV_OPA_50, 0);
  lv_obj_set_style_border_width(shadow, 0, 0);
  lv_obj_set_style_radius(shadow, 0, 0);
  lv_obj_set_style_pad_all(shadow, 0, 0);
  lv_obj_remove_flag(shadow, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(shadow, LV_OBJ_FLAG_CLICKABLE);

  box = lv_obj_create(shadow);
  lv_obj_set_width(box, SCREEN_W - 80);
  lv_obj_set_height(box, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_color(box, lv_color_hex(COLOR_BLACK), 0);
  lv_obj_set_style_border_color(box, lv_color_hex(COLOR_YELLOW), 0);
  lv_obj_set_style_border_width(box, BORDER_W, 0);
  lv_obj_set_style_pad_all(box, 16, 0);
  lv_obj_set_style_pad_row(box, 12, 0);
  lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_align(box, LV_ALIGN_CENTER, 0, -SOFT_BTN_H / 2);
  title_label = MakeLabel(box, &lv_font_montserrat_28, COLOR_WHITE);
  text_label = MakeLabel(box, &lv_font_montserrat_20, COLOR_WHITE);

  left_btn.Create(shadow, 0, SOFT_BTN_Y, SCREEN_W / 2 - BORDER_W, SOFT_BTN_H, "Continue", &lv_font_montserrat_20);
  left_btn.SetCallback(OnButton, this);
  right_btn.Create(shadow, SCREEN_W / 2 + BORDER_W, SOFT_BTN_Y, SCREEN_W / 2 - BORDER_W, SOFT_BTN_H, "Cancel",
                   &lv_font_montserrat_20);
  right_btn.SetCallback(OnButton, this);
  lv_obj_add_flag(shadow, LV_OBJ_FLAG_HIDDEN);
}

// *****************************************************************************
// ***   Public: Setup   *******************************************************
// *****************************************************************************
void MsgBox::Setup(const char* title, const char* text)
{
  // By default all boxes non-modal
  modal = false;
  if(title_label != nullptr) lv_label_set_text(title_label, (title != nullptr) ? title : "");
  if(text_label != nullptr) lv_label_set_text(text_label, (text != nullptr) ? text : "");
  if(box != nullptr) lv_obj_align(box, LV_ALIGN_CENTER, 0, -SOFT_BTN_H / 2);
}

// *****************************************************************************
// ***   Public: SetCallback   *************************************************
// *****************************************************************************
void MsgBox::SetCallback(UiCallback cb, void* param)
{
  callback = cb;
  callback_param = param;
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
void MsgBox::Show(void)
{
  if(shadow != nullptr)
  {
    shown = true;
    lv_obj_remove_flag(shadow, LV_OBJ_FLAG_HIDDEN);
    if(!modal)
    {
      left_btn.Show();
      right_btn.Show();
    }
    else
    {
      left_btn.Hide();
      right_btn.Hide();
    }
    // Every button, since it is a modal dialog
    Input::GetInstance().AddKnobHandler(this);
    Input::GetInstance().AddKeyHandler(this, Keys::KM_ALL);
  }
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
void MsgBox::Hide(void)
{
  Input::GetInstance().DeleteKnobHandler(this);
  Input::GetInstance().DeleteKeyHandler(this);
  left_btn.Hide();
  right_btn.Hide();
  if(shadow != nullptr) lv_obj_add_flag(shadow, LV_OBJ_FLAG_HIDDEN);
  shown = false;
}

// *****************************************************************************
// ***   Private: OnButton   ***************************************************
// *****************************************************************************
void MsgBox::OnButton(void* param, const void* ptr)
{
  MsgBox* ths = static_cast<MsgBox*>(param);
  if((ths != nullptr) && ((ptr == &ths->left_btn) || (ptr == &ths->right_btn)))
  {
    ths->selection = (ptr == &ths->left_btn) ? Result::RESULT_OK : Result::ERR_CANCEL;
    // Hide itself and call callback
    ths->Hide();
    if(ths->callback != nullptr) ths->callback(ths->callback_param, ths);
  }
}

// *****************************************************************************
// ***   Public: OnKey   *******************************************************
// *****************************************************************************
void MsgBox::OnKey(const Keys::Event& e)
{
  if(!modal)
  {
    SoftButton* b = nullptr;
    if(e.key == Keys::KEY_LEFT) b = &left_btn;
    else if(e.key == Keys::KEY_RIGHT) b = &right_btn;
    else
    {
      ; // Do nothing - MISRA rule
    }
    if(b != nullptr)
    {
      b->SetPressed(e.state);
      if(IsRelease(e)) OnButton(this, b);
    }
  }
}
