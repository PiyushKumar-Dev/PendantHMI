//******************************************************************************
//  @file MenuList.cpp
//
//  @details Menu of the operator UI: the 3.5" pendant's Menu, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/MenuList.h"
#include "Ui/UiKit.h"
#include <string.h>

using namespace UiKit;

static constexpr uint32_t COLOR_ROW = 0x202020u;

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
void MenuList::Create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_obj_t* buttons_parent)
{
  list = lv_obj_create(parent);
  lv_obj_set_pos(list, x, y);
  lv_obj_set_size(list, w, h);
  lv_obj_set_style_bg_color(list, lv_color_hex(COLOR_BLACK), 0);
  lv_obj_set_style_bg_opa(list, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(list, 0, 0);
  lv_obj_set_style_radius(list, 0, 0);
  lv_obj_set_style_pad_all(list, 0, 0);
  lv_obj_set_style_pad_row(list, 0, 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_add_flag(list, LV_OBJ_FLAG_HIDDEN);

  int32_t bw = SCREEN_W / 2 - BORDER_W;
  left_btn.Create(buttons_parent, 0, SOFT_BTN_Y, bw, SOFT_BTN_H, "Select", &lv_font_montserrat_20);
  left_btn.SetCallback(OnButton, this);
  right_btn.Create(buttons_parent, SCREEN_W - bw, SOFT_BTN_Y, bw, SOFT_BTN_H, "Cancel", &lv_font_montserrat_20);
  right_btn.SetCallback(OnButton, this);
  sel_color = COLOR_BLUE;
}

// *****************************************************************************
// ***   Public: SetCount   ****************************************************
// *****************************************************************************
void MenuList::SetCount(int32_t cnt)
{
  if(cnt < 0) cnt = 0;
  if(cnt > (int32_t)MAX_ROWS) cnt = (int32_t)MAX_ROWS;
  // Rows are made the first time they are needed and kept
  for(int32_t i = 0; i < cnt; i++)
  {
    if(row[i].obj == nullptr)
    {
      lv_obj_t* r = lv_obj_create(list);
      lv_obj_set_size(r, lv_pct(100), ROW_H);
      lv_obj_set_style_bg_color(r, lv_color_hex(COLOR_ROW), 0);
      lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
      lv_obj_set_style_border_width(r, 0, 0);
      lv_obj_set_style_radius(r, 0, 0);
      lv_obj_set_style_pad_hor(r, 8, 0);
      lv_obj_set_style_pad_ver(r, 0, 0);
      lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_event_cb(r, OnRow, LV_EVENT_CLICKED, this);
      row[i].obj = r;
      row[i].name = MakeLabel(r, &lv_font_montserrat_20, COLOR_WHITE);
      lv_obj_align(row[i].name, LV_ALIGN_LEFT_MID, 0, 0);
      row[i].value = MakeLabel(r, &lv_font_montserrat_20, COLOR_WHITE);
      lv_obj_align(row[i].value, LV_ALIGN_RIGHT_MID, 0, 0);
    }
  }
  for(uint32_t i = 0u; i < MAX_ROWS; i++)
  {
    UiKit::SetShown(row[i].obj, (int32_t)i < cnt);
  }
  count = cnt;
  // For an empty menu cur_pos is -1: the callbacks get no stale row
  if((cur_pos >= count) || (cur_pos < 0)) cur_pos = (count > 0) ? 0 : -1;
  Select(cur_pos, COLOR_BLUE);
}

// *****************************************************************************
// ***   Public: SetCallback   *************************************************
// *****************************************************************************
void MenuList::SetCallback(void* param, MenuCallback ent, MenuCallback esc)
{
  cb_param = param;
  func_ent = ent;
  func_esc = esc;
}

// *****************************************************************************
// ***   Public: CreateString   ************************************************
// *****************************************************************************
Result MenuList::CreateString(int32_t item, const char* str1, const char* str2)
{
  Result result = Result::ERR_INVALID_ITEM;
  if((item >= 0) && (item < count) && (row[item].obj != nullptr))
  {
    const char* s1 = (str1 != nullptr) ? str1 : "";
    const char* s2 = (str2 != nullptr) ? str2 : "";
    if(strcmp(lv_label_get_text(row[item].name), s1) != 0) lv_label_set_text(row[item].name, s1);
    if(strcmp(lv_label_get_text(row[item].value), s2) != 0) lv_label_set_text(row[item].value, s2);
    result = Result::RESULT_OK;
  }
  return result;
}

// *****************************************************************************
// ***   Public: SetButtonText   ***********************************************
// *****************************************************************************
void MenuList::SetButtonText(const char* left, const char* right)
{
  left_btn.SetString(left);
  right_btn.SetString(right);
}

// *****************************************************************************
// ***   Private: Select   *****************************************************
// *****************************************************************************
void MenuList::Select(int32_t pos, uint32_t color)
{
  for(int32_t i = 0; i < count; i++)
  {
    lv_obj_set_style_bg_color(row[i].obj, lv_color_hex((i == pos) ? color : COLOR_ROW), 0);
  }
  sel_color = color;
  cur_pos = pos;
  if((pos >= 0) && (pos < count)) lv_obj_scroll_to_view(row[pos].obj, LV_ANIM_OFF);
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
void MenuList::Show(void)
{
  if(list != nullptr)
  {
    shown = true;
    lv_obj_remove_flag(list, LV_OBJ_FLAG_HIDDEN);
    Select(cur_pos, COLOR_BLUE);
    left_btn.Show();
    right_btn.Show();
    Input::GetInstance().AddKnobHandler(this);
    Input::GetInstance().AddKeyHandler(this, Keys::KM_LEFT | Keys::KM_RIGHT);
  }
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
void MenuList::Hide(void)
{
  Input::GetInstance().DeleteKnobHandler(this);
  Input::GetInstance().DeleteKeyHandler(this);
  left_btn.Hide();
  right_btn.Hide();
  if(list != nullptr) lv_obj_add_flag(list, LV_OBJ_FLAG_HIDDEN);
  shown = false;
}

// *****************************************************************************
// ***   Public: OnKnob   ******************************************************
// *****************************************************************************
void MenuList::OnKnob(int32_t clicks)
{
  int32_t pos = cur_pos + clicks;
  if(pos < 0) pos = 0;
  if(pos >= count) pos = count - 1;
  Select(pos, sel_color);
}

// *****************************************************************************
// ***   Private: OnButton   ***************************************************
// *****************************************************************************
void MenuList::OnButton(void* param, const void* ptr)
{
  MenuList* ths = static_cast<MenuList*>(param);
  if(ths != nullptr)
  {
    if(ptr == &ths->left_btn)
    {
      // cur_pos is -1 without rows
      if((ths->cur_pos >= 0) && (ths->func_ent != nullptr)) ths->func_ent(ths->cb_param, ths->cur_pos);
    }
    else if(ptr == &ths->right_btn)
    {
      if(ths->func_esc != nullptr) ths->func_esc(ths->cb_param, ths->cur_pos);
    }
    else
    {
      ; // Do nothing - MISRA rule
    }
  }
}

// *****************************************************************************
// ***   Private: OnRow   ******************************************************
// *****************************************************************************
void MenuList::OnRow(lv_event_t* e)
{
  MenuList* ths = static_cast<MenuList*>(lv_event_get_user_data(e));
  lv_obj_t* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
  if(ths != nullptr)
  {
    for(int32_t i = 0; i < ths->count; i++)
    {
      if(ths->row[i].obj == target) ths->Select(i, COLOR_BLUE);
    }
  }
}

// *****************************************************************************
// ***   Public: OnKey   *******************************************************
// *****************************************************************************
void MenuList::OnKey(const Keys::Event& e)
{
  SoftButton* b = nullptr;
  uint32_t press_color = COLOR_BLUE;
  if(e.key == Keys::KEY_LEFT)
  {
    b = &left_btn;
    press_color = COLOR_GREEN;
  }
  else if(e.key == Keys::KEY_RIGHT)
  {
    b = &right_btn;
    press_color = COLOR_RED;
  }
  else
  {
    ; // Do nothing - MISRA rule
  }
  if(b != nullptr)
  {
    b->SetPressed(e.state);
    // Colour while pressed, back to blue when released
    Select(cur_pos, e.state ? press_color : COLOR_BLUE);
    if(IsRelease(e)) OnButton(this, b);
  }
}
