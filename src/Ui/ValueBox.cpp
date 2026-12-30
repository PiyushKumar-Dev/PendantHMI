//******************************************************************************
//  @file ValueBox.cpp
//
//  @details Value box of the operator UI: the 3.5" pendant's ChangeValueBox,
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
#include "Ui/ValueBox.h"
#include "Ui/UiKit.h"
#include <stdio.h>

using namespace UiKit;

constexpr int32_t ValueBox::SCALE_VAL[ValueBox::SCALES];

// Layout inside the box
static constexpr int32_t BOX_W = SCREEN_W - 80;
static constexpr int32_t INNER_W = BOX_W - 2 * 16 - 2 * BORDER_W;
static constexpr int32_t VALUE_H = 72;
static constexpr int32_t BTN_H = 56;

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
void ValueBox::Create(void)
{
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
  lv_obj_set_width(box, BOX_W);
  lv_obj_set_height(box, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_color(box, lv_color_hex(COLOR_BLACK), 0);
  lv_obj_set_style_border_color(box, lv_color_hex(COLOR_YELLOW), 0);
  lv_obj_set_style_border_width(box, BORDER_W, 0);
  lv_obj_set_style_pad_all(box, 16, 0);
  lv_obj_set_style_pad_row(box, 10, 0);
  lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);

  title_label = MakeLabel(box, &lv_font_montserrat_28, COLOR_WHITE);

  // Value in a green frame, units at the bottom right
  value_box = lv_obj_create(box);
  lv_obj_set_size(value_box, INNER_W, VALUE_H);
  lv_obj_set_style_bg_color(value_box, lv_color_hex(COLOR_BLACK), 0);
  lv_obj_set_style_border_color(value_box, lv_color_hex(COLOR_GREEN), 0);
  lv_obj_set_style_border_width(value_box, BORDER_W, 0);
  lv_obj_set_style_pad_all(value_box, 4, 0);
  lv_obj_remove_flag(value_box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(value_box, LV_OBJ_FLAG_CLICKABLE);
  value_label = MakeLabel(value_box, &lv_font_montserrat_40, COLOR_WHITE);
  lv_obj_align(value_label, LV_ALIGN_CENTER, 0, 0);
  units_label = MakeLabel(value_box, &lv_font_montserrat_20, COLOR_WHITE);
  lv_obj_align(units_label, LV_ALIGN_BOTTOM_RIGHT, -4, 0);

  // Scale buttons, then - and +: rows of plain containers
  scale_row = lv_obj_create(box);
  lv_obj_set_size(scale_row, INNER_W, BTN_H);
  lv_obj_set_style_bg_opa(scale_row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(scale_row, 0, 0);
  lv_obj_set_style_pad_all(scale_row, 0, 0);
  lv_obj_remove_flag(scale_row, LV_OBJ_FLAG_SCROLLABLE);
  int32_t sw = (INNER_W - BORDER_W * (int32_t)(SCALES - 1u)) / (int32_t)SCALES;
  for(uint32_t i = 0u; i < SCALES; i++)
  {
    scale_btn[i].Create(scale_row, (int32_t)i * (sw + BORDER_W), 0, sw, BTN_H, "", &lv_font_montserrat_20);
    scale_btn[i].SetCallback(OnButton, this);
    scale_btn[i].Show();
  }
  lv_obj_t* step_row = lv_obj_create(box);
  lv_obj_set_size(step_row, INNER_W, BTN_H);
  lv_obj_set_style_bg_opa(step_row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(step_row, 0, 0);
  lv_obj_set_style_pad_all(step_row, 0, 0);
  lv_obj_remove_flag(step_row, LV_OBJ_FLAG_SCROLLABLE);
  int32_t hw = (INNER_W - BORDER_W) / 2;
  dec_btn.Create(step_row, 0, 0, hw, BTN_H, "-", &lv_font_montserrat_40);
  inc_btn.Create(step_row, hw + BORDER_W, 0, hw, BTN_H, "+", &lv_font_montserrat_40);
  dec_btn.SetCallback(OnButton, this);
  inc_btn.SetCallback(OnButton, this);
  dec_btn.Show();
  inc_btn.Show();

  left_btn.Create(shadow, 0, SOFT_BTN_Y, SCREEN_W / 2 - BORDER_W, SOFT_BTN_H, "Ok", &lv_font_montserrat_20);
  left_btn.SetCallback(OnButton, this);
  right_btn.Create(shadow, SCREEN_W / 2 + BORDER_W, SOFT_BTN_Y, SCREEN_W / 2 - BORDER_W, SOFT_BTN_H, "Cancel",
                   &lv_font_montserrat_20);
  right_btn.SetCallback(OnButton, this);
  lv_obj_add_flag(shadow, LV_OBJ_FLAG_HIDDEN);
}

// *****************************************************************************
// ***   Public: Setup - a number   ********************************************
// *****************************************************************************
void ValueBox::Setup(const char* title, const char* in_units, int32_t val, int32_t min, int32_t max,
                     uint32_t point_pos)
{
  items = nullptr;
  items_cnt = 0;
  if(title_label != nullptr) lv_label_set_text(title_label, (title != nullptr) ? title : "");
  (void)snprintf(units, sizeof(units), "%s", (in_units != nullptr) ? in_units : "");
  if(units_label != nullptr) lv_label_set_text(units_label, units);
  min_value = (min <= max) ? min : max;
  max_value = (min <= max) ? max : min;
  decimals = point_pos;
  value = val;
  if(value < min_value) value = min_value;
  if(value > max_value) value = max_value;
  // Scale button texts: 1, 10 and 100 counts with the units
  for(uint32_t i = 0u; i < SCALES; i++)
  {
    char num[24];
    char txt[48];
    FormatFixed(num, sizeof(num), SCALE_VAL[i], decimals);
    (void)snprintf(txt, sizeof(txt), "%s\n%s", num, units);
    scale_btn[i].SetString(txt);
  }
  // Three buttons: a point position over 2 selects the highest
  scale = SCALE_VAL[(point_pos > 2u) ? 2u : point_pos];
  UiKit::SetShown(scale_row, true);
  UpdateObjects();
  if(box != nullptr) lv_obj_align(box, LV_ALIGN_CENTER, 0, -SOFT_BTN_H / 2);
}

// *****************************************************************************
// ***   Public: Setup - one of a list of items   ******************************
// *****************************************************************************
void ValueBox::Setup(const char* title, const char* const* itms, int32_t n, int32_t val)
{
  // Only with a valid list: no access out of bounds
  if((itms != nullptr) && (n > 0))
  {
    if(val < 0) val = 0;
    if(val > n - 1) val = n - 1;
    Setup(title, "", val, 0, n - 1, 0u);
    items = itms;
    items_cnt = n;
    // No scale buttons for a list: one item a step
    scale = 1;
    UiKit::SetShown(scale_row, false);
    UpdateObjects();
  }
}

// *****************************************************************************
// ***   Public: SetCallback   *************************************************
// *****************************************************************************
void ValueBox::SetCallback(UiCallback cb, void* param)
{
  callback = cb;
  callback_param = param;
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
void ValueBox::Show(void)
{
  if(shadow != nullptr)
  {
    shown = true;
    lv_obj_remove_flag(shadow, LV_OBJ_FLAG_HIDDEN);
    left_btn.Show();
    right_btn.Show();
    Input::GetInstance().AddKnobHandler(this);
    Input::GetInstance().AddKeyHandler(this, Keys::KM_ALL);
  }
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
void ValueBox::Hide(void)
{
  Input::GetInstance().DeleteKnobHandler(this);
  Input::GetInstance().DeleteKeyHandler(this);
  left_btn.Hide();
  right_btn.Hide();
  if(shadow != nullptr) lv_obj_add_flag(shadow, LV_OBJ_FLAG_HIDDEN);
  shown = false;
}

// *****************************************************************************
// ***   Private: StepValue   **************************************************
// *****************************************************************************
void ValueBox::StepValue(int32_t steps)
{
  // In 64 bits, then clamped: no overflow at the limits
  int64_t v = (int64_t)value + (int64_t)steps * (int64_t)scale;
  if(v < min_value) v = min_value;
  if(v > max_value) v = max_value;
  value = (int32_t)v;
}

// *****************************************************************************
// ***   Private: UpdateObjects   **********************************************
// *****************************************************************************
void ValueBox::UpdateObjects(void)
{
  if(value_label != nullptr)
  {
    char buf[32];
    if((items != nullptr) && (value >= 0) && (value < items_cnt))
    {
      lv_label_set_text(value_label, items[value]);
    }
    else
    {
      FormatFixed(buf, sizeof(buf), value, decimals);
      lv_label_set_text(value_label, buf);
    }
  }
  for(uint32_t i = 0u; i < SCALES; i++)
  {
    scale_btn[i].SetPressed(scale == SCALE_VAL[i]);
  }
}

// *****************************************************************************
// ***   Private: OnButton   ***************************************************
// *****************************************************************************
void ValueBox::OnButton(void* param, const void* ptr)
{
  ValueBox* ths = static_cast<ValueBox*>(param);
  if(ths != nullptr)
  {
    if((ptr == &ths->left_btn) || (ptr == &ths->right_btn))
    {
      // Only Ok applies the value
      ths->is_ok_pressed = (ptr == &ths->left_btn);
      ths->Hide();
      if(ths->callback != nullptr) ths->callback(ths->callback_param, ths);
    }
    else if(ptr == &ths->dec_btn)
    {
      ths->StepValue(-1);
    }
    else if(ptr == &ths->inc_btn)
    {
      ths->StepValue(1);
    }
    else
    {
      for(uint32_t i = 0u; i < SCALES; i++)
      {
        if(ptr == &ths->scale_btn[i]) ths->scale = SCALE_VAL[i];
      }
    }
    ths->UpdateObjects();
  }
}

// *****************************************************************************
// ***   Public: OnKey   *******************************************************
// *****************************************************************************
void ValueBox::OnKey(const Keys::Event& e)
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

// *****************************************************************************
// ***   Public: OnKnob   ******************************************************
// *****************************************************************************
void ValueBox::OnKnob(int32_t clicks)
{
  if(clicks != 0)
  {
    StepValue(clicks);
    UpdateObjects();
  }
}
