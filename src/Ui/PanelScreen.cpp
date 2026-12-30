//******************************************************************************
//  @file PanelScreen.cpp
//
//  @details Bring-up screen: live operator panel state and a touch test
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "PanelScreen.h"
#include <stdio.h>
#include <string.h>

// *****************************************************************************
// ***   Layout and colours   **************************************************
// *****************************************************************************
static constexpr uint32_t COLOR_BG = 0x101418u;
static constexpr uint32_t COLOR_TEXT = 0xECEFF1u;
static constexpr uint32_t COLOR_DIM = 0x90A4AEu;
static constexpr uint32_t COLOR_OFF = 0x2A3138u;
static constexpr uint32_t COLOR_ON = 0x2E9E44u;
static constexpr uint32_t COLOR_STOP = 0xC62828u;
static constexpr uint32_t COLOR_FAULT = 0xEF6C00u;
static constexpr uint32_t COLOR_SIM = 0x1565C0u;
static constexpr uint32_t COLOR_NONE = 0x616161u;
static constexpr uint32_t COLOR_TOUCH = 0x29B6F6u;

static constexpr int32_t MARGIN = 16;
static constexpr int32_t BTN_W = 120;
static constexpr int32_t BTN_H = 44;
static constexpr int32_t BTN_GAP = 10;
static constexpr int32_t BTN_Y = 76;
static constexpr uint32_t BTN_PER_ROW = 6u;
// Third row: the pendant buttons P1-P7, seven across the same width
static constexpr int32_t PEND_W = (6 * BTN_W + 5 * BTN_GAP - 6 * BTN_GAP) / 7;
static constexpr int32_t SEL_W = 144;
static constexpr int32_t SEL_H = 96;
static constexpr int32_t SEL_GAP = 10;
static constexpr int32_t SEL_Y = 244;
static constexpr int32_t INFO_Y = 350;
static constexpr int32_t TOUCH_DOT = 30;

// Button names, index = bit(PanelProtocol.h)
static const char* const BTN_NAMES[PANEL_BTN_COUNT] =
{
  "B0\nE-STOP", "B1\nRESET", "B2\nOPT STOP", "B3\nBLOCK DEL", "B4\nRAPID", "B5\nJOG +",
  "B6\nJOG -", "B7\nCYCLE START", "B8\nFEED HOLD", "B9\nCOOLANT", "B10\nTOOL DECL", "B11\nLUBE",
  "B12\nP1", "B13\nP2", "B14\nP3", "B15\nP4", "B16\nP5", "B17\nP6", "B18\nP7"
};
// Selector names, index = PANEL_SEL_*
static const char* const SEL_NAMES[PANEL_SEL_COUNT] = {"AXIS", "MODE", "FEED", "RAPID/STEP", "SPINDLE"};

// *****************************************************************************
// ***   Private: SetText   ****************************************************
// *****************************************************************************
void PanelScreen::SetText(Text& t, const char* text)
{
  if(strncmp(t.shown, text, TEXT_LEN) != 0)
  {
    strncpy(t.shown, text, TEXT_LEN - 1u);
    t.shown[TEXT_LEN - 1u] = '\0';
    lv_label_set_text(t.label, t.shown);
  }
}

// *****************************************************************************
// ***   Private: MakeLabel   **************************************************
// *****************************************************************************
lv_obj_t* PanelScreen::MakeLabel(lv_obj_t* parent, const lv_font_t* font, uint32_t color)
{
  lv_obj_t* label = lv_label_create(parent);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
  lv_label_set_text(label, "");
  return label;
}

// *****************************************************************************
// ***   Private: MakeBox   ****************************************************
// *****************************************************************************
lv_obj_t* PanelScreen::MakeBox(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color)
{
  lv_obj_t* box = lv_obj_create(parent);
  lv_obj_set_pos(box, x, y);
  lv_obj_set_size(box, w, h);
  lv_obj_set_style_bg_color(box, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(box, 0, 0);
  lv_obj_set_style_radius(box, 6, 0);
  lv_obj_set_style_pad_all(box, 0, 0);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
  return box;
}

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
void PanelScreen::Create(void)
{
  lv_obj_t* scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, lv_color_hex(COLOR_BG), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // Header: title and link state
  lv_obj_t* title = MakeLabel(scr, &lv_font_montserrat_20, COLOR_TEXT);
  lv_label_set_text(title, "PendantHMI - panel link test");
  lv_obj_set_pos(title, MARGIN, 22);
  status_color = COLOR_NONE;
  status_box = MakeBox(scr, 540, 8, 244, 56, status_color);
  status.label = MakeLabel(status_box, &lv_font_montserrat_28, COLOR_TEXT);
  lv_obj_center(status.label);

  // Buttons: B0-B11 in two rows, the pendant buttons P1-P7 in the third
  for(uint32_t i = 0u; i < PANEL_BTN_COUNT; i++)
  {
    int32_t x = MARGIN + (int32_t)(i % BTN_PER_ROW) * (BTN_W + BTN_GAP);
    int32_t y = BTN_Y + (int32_t)(i / BTN_PER_ROW) * (BTN_H + BTN_GAP);
    int32_t w = BTN_W;
    if(i >= (uint32_t)PANEL_BTN_P1)
    {
      uint32_t k = i - (uint32_t)PANEL_BTN_P1;
      x = MARGIN + (int32_t)k * (PEND_W + BTN_GAP);
      y = BTN_Y + 2 * (BTN_H + BTN_GAP);
      w = PEND_W;
    }
    btn_box[i] = MakeBox(scr, x, y, w, BTN_H, COLOR_OFF);
    lv_obj_t* name = MakeLabel(btn_box[i], &lv_font_montserrat_14, COLOR_TEXT);
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(name, BTN_NAMES[i]);
    lv_obj_center(name);
    btn_shown[i] = 2u;
  }

  // Selectors
  for(uint32_t i = 0u; i < PANEL_SEL_COUNT; i++)
  {
    int32_t x = MARGIN + (int32_t)i * (SEL_W + SEL_GAP);
    lv_obj_t* box = MakeBox(scr, x, SEL_Y, SEL_W, SEL_H, COLOR_OFF);
    lv_obj_t* name = MakeLabel(box, &lv_font_montserrat_14, COLOR_DIM);
    lv_label_set_text(name, SEL_NAMES[i]);
    lv_obj_align(name, LV_ALIGN_TOP_MID, 0, 8);
    sel[i].label = MakeLabel(box, &lv_font_montserrat_40, COLOR_TEXT);
    lv_obj_align(sel[i].label, LV_ALIGN_BOTTOM_MID, 0, -8);
  }

  // Handwheel, counters, touch
  mpg.label = MakeLabel(scr, &lv_font_montserrat_28, COLOR_TEXT);
  lv_obj_set_pos(mpg.label, MARGIN, INFO_Y);
  info.label = MakeLabel(scr, &lv_font_montserrat_14, COLOR_DIM);
  lv_obj_set_pos(info.label, MARGIN, INFO_Y + 44);
  touch_text.label = MakeLabel(scr, &lv_font_montserrat_20, COLOR_TOUCH);
  lv_obj_set_pos(touch_text.label, 480, INFO_Y + 4);
  SetText(touch_text, "Touch: --");
  lv_obj_t* footer = MakeLabel(scr, &lv_font_montserrat_14, COLOR_DIM);
  lv_label_set_text(footer, "Bench screen. Reads the panel only, sends nothing to the controller. Touch anywhere to test.");
  lv_obj_set_pos(footer, MARGIN, 450);

  // Touch dot, on top of everything
  touch_dot = MakeBox(scr, 0, 0, TOUCH_DOT, TOUCH_DOT, COLOR_TOUCH);
  lv_obj_set_style_radius(touch_dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_add_flag(touch_dot, LV_OBJ_FLAG_HIDDEN);
  touch_shown = false;
}

// *****************************************************************************
// ***   Public: Update   ******************************************************
// *****************************************************************************
void PanelScreen::Update(const PanelLinkCore::Snapshot& s, const PanelI2cReader::Stats& r)
{
  char text[TEXT_LEN];

  // Link state, coloured like the LED meaning: green OK, orange fault
  uint32_t color = COLOR_STOP;
  if(s.up)
  {
    if((s.latest.flags & PANEL_FLAG_INPUT_FAULT) != 0u) color = COLOR_FAULT;
    else if((s.latest.flags & PANEL_FLAG_SIM) != 0u) color = COLOR_SIM;
    else color = COLOR_ON;
  }
  else if(!s.seen && !s.version_mismatch)
  {
    color = COLOR_NONE;
  }
  else
  {
    ; // Do nothing - MISRA rule
  }
  if(color != status_color)
  {
    status_color = color;
    lv_obj_set_style_bg_color(status_box, lv_color_hex(color), 0);
  }
  SetText(status, PanelLinkCore::StatusText(s));
  lv_obj_center(status.label);

  // Inputs only while the link is up: a lost link shows nothing as active
  for(uint32_t i = 0u; i < PANEL_BTN_COUNT; i++)
  {
    uint8_t on = (s.up && (((s.latest.buttons >> i) & 1u) != 0u)) ? 1u : 0u;
    if(on != btn_shown[i])
    {
      btn_shown[i] = on;
      uint32_t c = COLOR_OFF;
      if(on != 0u) c = (i == (uint32_t)PANEL_BTN_ESTOP) ? COLOR_STOP : COLOR_ON;
      lv_obj_set_style_bg_color(btn_box[i], lv_color_hex(c), 0);
    }
  }
  for(uint32_t i = 0u; i < PANEL_SEL_COUNT; i++)
  {
    if(!s.up || (s.latest.sel[i] == PANEL_SEL_INVALID)) snprintf(text, sizeof(text), "--");
    else snprintf(text, sizeof(text), "%u", (unsigned)s.latest.sel[i]);
    SetText(sel[i], text);
    lv_obj_align(sel[i].label, LV_ALIGN_BOTTOM_MID, 0, -8);
  }

  if(s.up) snprintf(text, sizeof(text), "MPG  %ld", (long)s.latest.mpg_count);
  else snprintf(text, sizeof(text), "MPG  --");
  SetText(mpg, text);
  snprintf(text, sizeof(text), "frames %lu   lost %lu   crc %lu   rd_err %lu   flags 0x%02X",
           (unsigned long)s.status_frames, (unsigned long)s.link_losses, (unsigned long)s.rx.err_crc,
           (unsigned long)r.read_errors, (unsigned)s.latest.flags);
  SetText(info, text);
}

// *****************************************************************************
// ***   Public: ShowTouch   ***************************************************
// *****************************************************************************
void PanelScreen::ShowTouch(bool touched, int32_t x, int32_t y)
{
  char text[TEXT_LEN];
  if(touched)
  {
    snprintf(text, sizeof(text), "Touch: x %ld  y %ld", (long)x, (long)y);
    SetText(touch_text, text);
    lv_obj_set_pos(touch_dot, x - (TOUCH_DOT / 2), y - (TOUCH_DOT / 2));
    if(!touch_shown)
    {
      touch_shown = true;
      lv_obj_remove_flag(touch_dot, LV_OBJ_FLAG_HIDDEN);
    }
  }
  else if(touch_shown)
  {
    touch_shown = false;
    lv_obj_add_flag(touch_dot, LV_OBJ_FLAG_HIDDEN);
  }
  else
  {
    ; // Do nothing - MISRA rule
  }
}
