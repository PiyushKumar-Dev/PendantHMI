//******************************************************************************
//  @file SettingsScreen.cpp
//
//  @details Settings screen: the grblHAL link and operator panel settings,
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
#include "Ui/SettingsScreen.h"
#include "Port/MachineLink.h"
#include "Port/PendantLogic.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// *****************************************************************************
// ***   Layout and colours   **************************************************
// *****************************************************************************
static constexpr uint32_t COLOR_BG = 0x101418u;
static constexpr uint32_t COLOR_ROW = 0x1C232Au;
static constexpr uint32_t COLOR_ROW_PRESSED = 0x37474Fu;
static constexpr uint32_t COLOR_TEXT = 0xECEFF1u;
static constexpr uint32_t COLOR_DIM = 0x90A4AEu;
static constexpr uint32_t COLOR_ERR = 0xEF5350u;
static constexpr int32_t MARGIN = 16;
static constexpr int32_t LIST_Y = 66;
static constexpr int32_t ROW_H = 52;

// *****************************************************************************
// ***   Row table   ***********************************************************
// *****************************************************************************
enum Kind : uint8_t
{
  KIND_TX_CONTROL,  // tap: next control mode
  KIND_BAUD,        // tap: next baud rate
  KIND_TRANSPORT,   // tap: plain/framed
  KIND_BOOL,        // tap: on/off
  KIND_NUMBER       // number keyboard
};
struct RowDef
{
  NVM::Parameters param;
  const char* name;       // SmartPendant's menu names
  Kind kind;
  const char* units;
  int32_t min;
  int32_t max;
};
static const RowDef ROW_DEF[] =
{
  {NVM::TX_CONTROL, "MPG request", KIND_TX_CONTROL, "", 0, 0},
  {NVM::BAUD_RATE, "UART Baud Rate", KIND_BAUD, "", 0, 0},
  {NVM::TRANSPORT, "Transport", KIND_TRANSPORT, "", 0, 0},
  {NVM::FRAME_ATTEMPTS, "Frame attempts", KIND_NUMBER, "", (int32_t)FramedUart::MIN_ATTEMPTS, (int32_t)FramedUart::MAX_ATTEMPTS},
  {NVM::ACK_MIN_MS, "Min ack timeout", KIND_NUMBER, "ms", 0, (int32_t)FramedUart::MAX_ACK_MIN_MS},
  {NVM::PANEL_ENABLE, "Operator panel", KIND_BOOL, "", 0, 1},
  {NVM::PANEL_TIMEOUT_MS, "Panel timeout", KIND_NUMBER, "ms", (int32_t)PanelLinkCore::TIMEOUT_MIN_MS, (int32_t)PanelLinkCore::TIMEOUT_MAX_MS},
  {NVM::PANEL_JOG_FEED, "Panel jog feed", KIND_NUMBER, "mm/min", 1, (int32_t)PanelCtrl::MAX_FEED},
  {NVM::PANEL_ZRN_FEED, "Panel ZRN feed", KIND_NUMBER, "mm/min", 1, (int32_t)PanelCtrl::MAX_FEED},
  {NVM::PANEL_MPG_COUNTS_PER_DETENT, "MPG counts/detent", KIND_NUMBER, "", 1, (int32_t)PanelCtrl::MAX_COUNTS_PER_DETENT},
  {NVM::PANEL_AUTO_CONTROL, "Panel takes control", KIND_BOOL, "", 0, 1},
  {NVM::PANEL_AUX_LUBE_PORT, "Lube aux port", KIND_NUMBER, "(-1 = off)", -1, PanelCtrl::MAX_AUX_PORT},
  {NVM::PANEL_AUX_DECLAMP_PORT, "Declamp aux port", KIND_NUMBER, "(-1 = off)", -1, PanelCtrl::MAX_AUX_PORT},
  {NVM::PANEL_DECLAMP_DELAY_MS, "Declamp spin-down", KIND_NUMBER, "ms", 0, (int32_t)PanelCtrl::MAX_DECLAMP_DELAY_MS},
};
static_assert(NumberOf(ROW_DEF) == 14u, "SettingsScreen::ROWS");

// Baud rates offered, as SmartPendant
static const int32_t BAUDS[] = {9600, 19200, 38400, 57600, 115200, 230400};
// GrblComm control modes, in CTRL_* order
static const char* const TX_CONTROL_NAMES[GrblComm::CTRL_TX_CNT] = {"dedicated pin", "sw command", "pin & sw cmd", "full control"};

// *****************************************************************************
// ***   Private: SetText   ****************************************************
// *****************************************************************************
void SettingsScreen::SetText(Text& t, const char* text)
{
  if((t.label != nullptr) && (strncmp(t.shown, text, TEXT_LEN) != 0))
  {
    strncpy(t.shown, text, TEXT_LEN - 1u);
    t.shown[TEXT_LEN - 1u] = '\0';
    lv_label_set_text(t.label, t.shown);
  }
}

// *****************************************************************************
// ***   Private: FormatValue - the stored value of a row as text   *********
// *****************************************************************************
void SettingsScreen::FormatValue(uint32_t idx, char* buf, uint32_t size)
{
  const RowDef& d = ROW_DEF[idx];
  int32_t v = NVM::GetInstance().GetValue(d.param);
  bool started = MachineLink::IsGrblStarted();
  if(d.kind == KIND_TX_CONTROL)
  {
    (void)snprintf(buf, size, "%s", ((v >= 0) && (v < (int32_t)GrblComm::CTRL_TX_CNT)) ? TX_CONTROL_NAMES[v] : "?");
  }
  else if(d.kind == KIND_BAUD)
  {
    bool differs = started && ((uint32_t)v != MachineLink::GetBaudInUse());
    (void)snprintf(buf, size, "%ld%s", (long)v, differs ? " (reboot)" : "");
  }
  else if(d.kind == KIND_TRANSPORT)
  {
    // Unknown values are plain(NVM rule)
    bool framed = (v == NVM::TRANSPORT_FRAMED);
    bool differs = started && (framed != MachineLink::IsFramedInUse());
    (void)snprintf(buf, size, "%s%s", framed ? "Framed" : "Plain", differs ? " (reboot)" : "");
  }
  else if(d.kind == KIND_BOOL)
  {
    (void)snprintf(buf, size, "%s", (v != 0) ? "enabled" : "disabled");
  }
  else if((d.param == NVM::ACK_MIN_MS) && (v == 0))
  {
    (void)snprintf(buf, size, "auto");
  }
  else if(((d.param == NVM::PANEL_AUX_LUBE_PORT) || (d.param == NVM::PANEL_AUX_DECLAMP_PORT)) && (v < 0))
  {
    (void)snprintf(buf, size, "disabled");
  }
  else
  {
    (void)snprintf(buf, size, "%ld %s", (long)v, (d.units[0] == '(') ? "" : d.units);
  }
}

// *****************************************************************************
// ***   Private: Store - write a value, apply what applies at once   *******
// *****************************************************************************
void SettingsScreen::Store(uint32_t idx, int32_t value)
{
  const RowDef& d = ROW_DEF[idx];
  if(NVM::GetInstance().SetValue(d.param, value) == Result::RESULT_OK)
  {
    if((d.param == NVM::FRAME_ATTEMPTS) || (d.param == NVM::ACK_MIN_MS)) MachineLink::ApplyFrameSettings();
    char buf[TEXT_LEN];
    (void)snprintf(buf, sizeof(buf), "Stored: %s", d.name);
    SetText(status, buf);
  }
  else
  {
    SetText(status, "Store FAILED (flash)");
  }
}

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
void SettingsScreen::Create(void)
{
  scr = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(scr, lv_color_hex(COLOR_BG), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* title = lv_label_create(scr);
  lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
  lv_obj_set_style_text_color(title, lv_color_hex(COLOR_TEXT), 0);
  lv_label_set_text(title, "Settings");
  lv_obj_set_pos(title, MARGIN, 14);
  status.label = lv_label_create(scr);
  lv_obj_set_style_text_font(status.label, &lv_font_montserrat_20, 0);
  lv_obj_set_style_text_color(status.label, lv_color_hex(COLOR_DIM), 0);
  lv_label_set_text(status.label, "");
  lv_obj_set_pos(status.label, 190, 22);

  // Rows in a list that scrolls
  lv_obj_t* list = lv_obj_create(scr);
  lv_obj_set_pos(list, MARGIN, LIST_Y);
  lv_obj_set_size(list, 800 - 2 * MARGIN, 480 - LIST_Y - 8);
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(list, 0, 0);
  lv_obj_set_style_pad_all(list, 0, 0);
  lv_obj_set_style_pad_row(list, 6, 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  for(uint32_t i = 0u; i < ROWS; i++)
  {
    lv_obj_t* r = lv_obj_create(list);
    lv_obj_set_size(r, lv_pct(100), ROW_H);
    lv_obj_set_style_bg_color(r, lv_color_hex(COLOR_ROW), 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(COLOR_ROW_PRESSED), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(r, 0, 0);
    lv_obj_set_style_radius(r, 6, 0);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* name = lv_label_create(r);
    lv_obj_set_style_text_font(name, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(name, lv_color_hex(COLOR_TEXT), 0);
    lv_label_set_text(name, ROW_DEF[i].name);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 4, 0);
    row[i].value.label = lv_label_create(r);
    lv_obj_set_style_text_font(row[i].value.label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(row[i].value.label, lv_color_hex(COLOR_DIM), 0);
    lv_label_set_text(row[i].value.label, "");
    lv_obj_align(row[i].value.label, LV_ALIGN_RIGHT_MID, -4, 0);
    row[i].obj = r;
    row[i].idx = i;
    lv_obj_set_user_data(r, &row[i]);
    lv_obj_add_event_cb(r, OnRow, LV_EVENT_CLICKED, this);
  }

  // Number editor: covers the screen
  editor = lv_obj_create(scr);
  lv_obj_set_pos(editor, 0, 0);
  lv_obj_set_size(editor, 800, 480);
  lv_obj_set_style_bg_color(editor, lv_color_hex(COLOR_BG), 0);
  lv_obj_set_style_bg_opa(editor, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(editor, 0, 0);
  lv_obj_set_style_radius(editor, 0, 0);
  lv_obj_remove_flag(editor, LV_OBJ_FLAG_SCROLLABLE);
  edit_title = lv_label_create(editor);
  lv_obj_set_style_text_font(edit_title, &lv_font_montserrat_28, 0);
  lv_obj_set_style_text_color(edit_title, lv_color_hex(COLOR_TEXT), 0);
  lv_obj_set_pos(edit_title, MARGIN, 10);
  edit_range = lv_label_create(editor);
  lv_obj_set_style_text_font(edit_range, &lv_font_montserrat_20, 0);
  lv_obj_set_style_text_color(edit_range, lv_color_hex(COLOR_DIM), 0);
  lv_obj_set_pos(edit_range, MARGIN, 52);
  edit_text = lv_textarea_create(editor);
  lv_textarea_set_one_line(edit_text, true);
  lv_textarea_set_accepted_chars(edit_text, "0123456789-");
  lv_textarea_set_max_length(edit_text, 7u);
  lv_obj_set_style_text_font(edit_text, &lv_font_montserrat_28, 0);
  lv_obj_set_pos(edit_text, MARGIN, 84);
  lv_obj_set_size(edit_text, 300, 56);
  edit_error = lv_label_create(editor);
  lv_obj_set_style_text_font(edit_error, &lv_font_montserrat_20, 0);
  lv_obj_set_style_text_color(edit_error, lv_color_hex(COLOR_ERR), 0);
  lv_label_set_text(edit_error, "");
  lv_obj_set_pos(edit_error, 340, 100);
  lv_obj_t* kb = lv_keyboard_create(editor);
  lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_NUMBER);
  lv_keyboard_set_textarea(kb, edit_text);
  lv_obj_set_size(kb, 800, 320);
  lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_add_event_cb(kb, OnKeyboard, LV_EVENT_READY, this);
  lv_obj_add_event_cb(kb, OnKeyboard, LV_EVENT_CANCEL, this);
  lv_obj_add_flag(editor, LV_OBJ_FLAG_HIDDEN);

  Update();
}

// *****************************************************************************
// ***   Private: OpenEditor   *************************************************
// *****************************************************************************
void SettingsScreen::OpenEditor(uint32_t idx)
{
  const RowDef& d = ROW_DEF[idx];
  edit_idx = idx;
  char buf[TEXT_LEN];
  lv_label_set_text(edit_title, d.name);
  (void)snprintf(buf, sizeof(buf), "%ld .. %ld %s", (long)d.min, (long)d.max, d.units);
  lv_label_set_text(edit_range, buf);
  (void)snprintf(buf, sizeof(buf), "%ld", (long)NVM::GetInstance().GetValue(d.param));
  lv_textarea_set_text(edit_text, buf);
  lv_label_set_text(edit_error, "");
  lv_obj_remove_flag(editor, LV_OBJ_FLAG_HIDDEN);
}

// *****************************************************************************
// ***   Private: CloseEditor   ************************************************
// *****************************************************************************
void SettingsScreen::CloseEditor(void)
{
  lv_obj_add_flag(editor, LV_OBJ_FLAG_HIDDEN);
}

// *****************************************************************************
// ***   Private: OnRow   ******************************************************
// *****************************************************************************
void SettingsScreen::OnRow(lv_event_t* e)
{
  SettingsScreen* self = (SettingsScreen*)lv_event_get_user_data(e);
  Row* r = (Row*)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
  if((self != nullptr) && (r != nullptr) && (r->idx < ROWS))
  {
    const RowDef& d = ROW_DEF[r->idx];
    int32_t v = NVM::GetInstance().GetValue(d.param);
    if(d.kind == KIND_TX_CONTROL)
    {
      v++;
      if((v < 0) || (v >= (int32_t)GrblComm::CTRL_TX_CNT)) v = 0;
      self->Store(r->idx, v);
    }
    else if(d.kind == KIND_BAUD)
    {
      // The next rate of the list, after the last one the first
      int32_t next = BAUDS[0];
      for(uint32_t i = 0u; i < NumberOf(BAUDS); i++)
      {
        if(BAUDS[i] > v)
        {
          next = BAUDS[i];
          break;
        }
      }
      self->Store(r->idx, next);
    }
    else if(d.kind == KIND_TRANSPORT)
    {
      self->Store(r->idx, (v == NVM::TRANSPORT_FRAMED) ? (int32_t)NVM::TRANSPORT_PLAIN : (int32_t)NVM::TRANSPORT_FRAMED);
    }
    else if(d.kind == KIND_BOOL)
    {
      self->Store(r->idx, (v != 0) ? 0 : 1);
    }
    else
    {
      self->OpenEditor(r->idx);
    }
    self->Update();
  }
}

// *****************************************************************************
// ***   Private: OnKeyboard   *************************************************
// *****************************************************************************
void SettingsScreen::OnKeyboard(lv_event_t* e)
{
  SettingsScreen* self = (SettingsScreen*)lv_event_get_user_data(e);
  if(self == nullptr) return;
  if(lv_event_get_code(e) == LV_EVENT_CANCEL)
  {
    self->CloseEditor();
  }
  else
  {
    // A whole number within the row's limits, nothing else
    const RowDef& d = ROW_DEF[self->edit_idx];
    const char* text = lv_textarea_get_text(self->edit_text);
    char* end = nullptr;
    long v = strtol(text, &end, 10);
    bool ok = (text[0] != '\0') && (end != nullptr) && (*end == '\0') && (v >= (long)d.min) && (v <= (long)d.max);
    if(ok)
    {
      self->Store(self->edit_idx, (int32_t)v);
      self->CloseEditor();
      self->Update();
    }
    else
    {
      lv_label_set_text(self->edit_error, "Out of range");
    }
  }
}

// *****************************************************************************
// ***   Public: Update   ******************************************************
// *****************************************************************************
void SettingsScreen::Update(void)
{
  char buf[TEXT_LEN];
  for(uint32_t i = 0u; i < ROWS; i++)
  {
    FormatValue(row[i].idx, buf, sizeof(buf));
    SetText(row[i].value, buf);
    lv_obj_align(row[i].value.label, LV_ALIGN_RIGHT_MID, -4, 0);
  }
}
