//******************************************************************************
//  @file TextView.cpp
//
//  @details Drawing of Logic/TextLines: the 3.5" pendant's TextBox on the 7"
//           screen, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/TextView.h"

using namespace UiKit;

// The selector colours of the logic are the screen's
static_assert(TextLines::COLOR_RED == UiKit::COLOR_RED, "TextLines::COLOR_RED");
static_assert(TextLines::COLOR_BLUE == UiKit::COLOR_BLUE, "TextLines::COLOR_BLUE");

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
void TextView::Create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, TextLines& lines)
{
  const lv_font_t* font = &lv_font_montserrat_20;
  text = &lines;
  box = MakeBox(parent, x, y, w, h, COLOR_BLACK);
  lv_obj_set_style_pad_all(box, 0, 0);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  row_h = lv_font_get_line_height(font) + 2;
  rows = (h - 2 * PAD) / row_h;
  if(rows > (int32_t)TextLines::MAX_ROWS) rows = (int32_t)TextLines::MAX_ROWS;
  if(rows < 1) rows = 1;
  // Selector behind the rows
  selector = lv_obj_create(box);
  lv_obj_remove_style_all(selector);
  lv_obj_set_size(selector, w - 2 * PAD, row_h);
  lv_obj_set_style_border_side(selector, LV_BORDER_SIDE_FULL, 0);
  lv_obj_remove_flag(selector, LV_OBJ_FLAG_CLICKABLE);
  for(int32_t i = 0; i < rows; i++)
  {
    row[i].label = MakeLabel(box, font, COLOR_WHITE);
    lv_obj_set_pos(row[i].label, PAD * 2, PAD + i * row_h + 1);
    lv_obj_set_width(row[i].label, w - 4 * PAD);
    lv_label_set_long_mode(row[i].label, LV_LABEL_LONG_CLIP);
    row[i].shown[0] = '\0';
  }
  lines.Setup(rows);
  valid = false;
}

// *****************************************************************************
// ***   Public: Update   ******************************************************
// *****************************************************************************
void TextView::Update(void)
{
  if((text != nullptr) && (!valid || (drawn != text->GetChangeCount())))
  {
    drawn = text->GetChangeCount();
    valid = true;
    for(int32_t i = 0; i < rows; i++)
    {
      SetText(row[i], text->GetRow(i));
    }
    // Selector: nothing to select without lines
    int32_t sel = text->GetSelectorRow();
    bool shown = (text->GetNumberOfLines() > 0) && (sel >= 0) && (sel < rows);
    SetShown(selector, shown);
    if(shown)
    {
      lv_color_t color = lv_color_hex(text->GetSelectorColor());
      uint8_t fill = text->GetSelectorFill();
      lv_obj_set_pos(selector, PAD, PAD + sel * row_h);
      lv_obj_set_style_bg_color(selector, color, 0);
      lv_obj_set_style_bg_opa(selector, (fill == 0u) ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
      lv_obj_set_style_border_color(selector, color, 0);
      lv_obj_set_style_border_width(selector, (int32_t)fill, 0);
      lv_obj_set_style_border_opa(selector, LV_OPA_COVER, 0);
    }
  }
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
void TextView::Show(void)
{
  SetShown(box, true);
  valid = false;
  Update();
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
void TextView::Hide(void)
{
  SetShown(box, false);
}
