//******************************************************************************
//  @file UiKit.cpp
//
//  @details Small LVGL helpers of the operator UI, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/UiKit.h"
#include <string.h>
#include <stdio.h>

// *****************************************************************************
// ***   Global: SetText   *****************************************************
// *****************************************************************************
void UiKit::SetText(Text& t, const char* text)
{
  if((t.label != nullptr) && (text != nullptr) && (strncmp(t.shown, text, TEXT_LEN - 1u) != 0))
  {
    strncpy(t.shown, text, TEXT_LEN - 1u);
    t.shown[TEXT_LEN - 1u] = '\0';
    lv_label_set_text(t.label, t.shown);
  }
}

// *****************************************************************************
// ***   Global: MakeLabel   ***************************************************
// *****************************************************************************
lv_obj_t* UiKit::MakeLabel(lv_obj_t* parent, const lv_font_t* font, uint32_t color)
{
  lv_obj_t* label = lv_label_create(parent);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
  lv_label_set_text(label, "");
  return label;
}

// *****************************************************************************
// ***   Global: MakeBox   *****************************************************
// *****************************************************************************
lv_obj_t* UiKit::MakeBox(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color)
{
  lv_obj_t* box = lv_obj_create(parent);
  lv_obj_set_pos(box, x, y);
  lv_obj_set_size(box, w, h);
  lv_obj_set_style_bg_color(box, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(box, 0, 0);
  lv_obj_set_style_radius(box, 4, 0);
  lv_obj_set_style_pad_all(box, 0, 0);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
  return box;
}

// *****************************************************************************
// ***   Global: MakeButton   **************************************************
// *****************************************************************************
lv_obj_t* UiKit::MakeButton(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, const char* text,
                            const lv_font_t* font)
{
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_radius(b, 4, 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(COLOR_BUTTON), 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(COLOR_PRESSED), LV_STATE_PRESSED);
  lv_obj_set_style_bg_color(b, lv_color_hex(COLOR_PRESSED), LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(b, lv_color_hex(COLOR_INACTIVE), LV_STATE_DISABLED);
  lv_obj_set_style_text_color(b, lv_color_hex(COLOR_GREY), LV_STATE_DISABLED);
  lv_obj_t* l = lv_label_create(b);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return b;
}

// *****************************************************************************
// ***   Global: SetButtonText   ***********************************************
// *****************************************************************************
void UiKit::SetButtonText(lv_obj_t* btn, const char* text)
{
  lv_obj_t* l = (btn != nullptr) ? lv_obj_get_child(btn, 0) : nullptr;
  if((l != nullptr) && (text != nullptr) && (strcmp(lv_label_get_text(l), text) != 0))
  {
    lv_label_set_text(l, text);
  }
}

// *****************************************************************************
// ***   Global: SetShown   ****************************************************
// *****************************************************************************
void UiKit::SetShown(lv_obj_t* obj, bool shown)
{
  if(obj != nullptr)
  {
    if(shown) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  }
}

// *****************************************************************************
// ***   Global: FormatFixed   *************************************************
// *****************************************************************************
void UiKit::FormatFixed(char* buf, uint32_t size, int32_t value, uint32_t decimals)
{
  if((buf != nullptr) && (size != 0u))
  {
    // In 64 bits: INT32_MIN has no positive int32_t
    int64_t v = value;
    bool neg = (v < 0);
    if(neg) v = -v;
    if(decimals > 9u) decimals = 9u;
    int64_t scaler = 1;
    for(uint32_t i = 0u; i < decimals; i++) scaler *= 10;
    if(decimals == 0u)
    {
      (void)snprintf(buf, size, "%s%lld", neg ? "-" : "", (long long)v);
    }
    else
    {
      (void)snprintf(buf, size, "%s%lld.%0*lld", neg ? "-" : "", (long long)(v / scaler), (int)decimals,
                     (long long)(v % scaler));
    }
  }
}
