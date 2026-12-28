//******************************************************************************
//  @file MachineScreen.cpp
//
//  @details Machine screen: position display(DRO), controller and panel
//           state, touch buttons for the panel functions, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/MachineScreen.h"
#include "Port/PendantLogic.h"
#include <stdio.h>
#include <string.h>

// *****************************************************************************
// ***   Layout and colours   **************************************************
// *****************************************************************************
static constexpr uint32_t COLOR_BG = 0x101418u;
static constexpr uint32_t COLOR_PANEL = 0x1C232Au;
static constexpr uint32_t COLOR_TEXT = 0xECEFF1u;
static constexpr uint32_t COLOR_DIM = 0x90A4AEu;
static constexpr uint32_t COLOR_OK = 0x2E9E44u;
static constexpr uint32_t COLOR_RUN = 0x1565C0u;
static constexpr uint32_t COLOR_STOP = 0xC62828u;
static constexpr uint32_t COLOR_WARN = 0xEF6C00u;
static constexpr uint32_t COLOR_NONE = 0x616161u;
static constexpr uint32_t COLOR_BTN = 0x37474Fu;
static constexpr uint32_t COLOR_OFF = 0x263238u;
static constexpr uint32_t COLOR_PRESSED = 0x29B6F6u;

static constexpr int32_t MARGIN = 16;
static constexpr int32_t HEADER_H = 60;
static constexpr int32_t ROW_Y = 72;
static constexpr int32_t ROW_H = 54;
static constexpr int32_t DRO_W = 464;
static constexpr int32_t BTN_X = 496;
static constexpr int32_t BTN_W = 136;
static constexpr int32_t BTN_H = 56;
static constexpr int32_t BTN_GAP = 16;
static constexpr int32_t BTN_ROW = 66;

// Axis selector positions 1-5(MODES.md section 3)
static const char* const AXIS_SEL_NAMES[] = {"X", "Y", "Z", "B", "C"};
// Mode selector positions 1-6
static const char* const MODE_SEL_NAMES[] = {"Mode Cancel", "Single Block", "Jog", "MPG", "ZRN", "Home"};

// *****************************************************************************
// ***   Private: SetText   ****************************************************
// *****************************************************************************
void MachineScreen::SetText(Text& t, const char* text)
{
  if((t.label != nullptr) && (strncmp(t.shown, text, TEXT_LEN) != 0))
  {
    strncpy(t.shown, text, TEXT_LEN - 1u);
    t.shown[TEXT_LEN - 1u] = '\0';
    lv_label_set_text(t.label, t.shown);
  }
}

// *****************************************************************************
// ***   Private: MakeLabel   **************************************************
// *****************************************************************************
lv_obj_t* MachineScreen::MakeLabel(lv_obj_t* parent, const lv_font_t* font, uint32_t color)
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
lv_obj_t* MachineScreen::MakeBox(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color)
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
// ***   Private: SetBoxColor   ************************************************
// *****************************************************************************
void MachineScreen::SetBoxColor(lv_obj_t* box, uint32_t& shown, uint32_t color)
{
  if(shown != color)
  {
    shown = color;
    lv_obj_set_style_bg_color(box, lv_color_hex(color), 0);
  }
}

// *****************************************************************************
// ***   Private: MakeButton   *************************************************
// *****************************************************************************
lv_obj_t* MachineScreen::MakeButton(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, Button& b)
{
  lv_obj_t* obj = lv_button_create(parent);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_style_radius(obj, 8, 0);
  lv_obj_set_style_shadow_width(obj, 0, 0);
  lv_obj_set_style_bg_color(obj, lv_color_hex(b.color), 0);
  lv_obj_set_style_bg_color(obj, lv_color_hex(COLOR_PRESSED), LV_STATE_PRESSED);
  lv_obj_set_style_bg_color(obj, lv_color_hex(COLOR_OFF), LV_STATE_DISABLED);
  lv_obj_set_style_text_color(obj, lv_color_hex(COLOR_NONE), LV_STATE_DISABLED);
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  b.text.label = MakeLabel(obj, &lv_font_montserrat_20, COLOR_TEXT);
  lv_obj_set_style_text_align(b.text.label, LV_TEXT_ALIGN_CENTER, 0);
  SetText(b.text, b.name);
  lv_obj_center(b.text.label);
  // The event finds the button through its user data
  lv_obj_set_user_data(obj, &b);
  lv_obj_add_event_cb(obj, OnButton, LV_EVENT_ALL, this);
  lv_obj_add_state(obj, LV_STATE_DISABLED);
  b.obj = obj;
  return obj;
}

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
void MachineScreen::Create(void)
{
  scr = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(scr, lv_color_hex(COLOR_BG), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // Header: title, controller state, panel link
  lv_obj_t* title = MakeLabel(scr, &lv_font_montserrat_28, COLOR_TEXT);
  lv_label_set_text(title, "Machine");
  lv_obj_set_pos(title, MARGIN, 14);
  state_color = COLOR_NONE;
  state_box = MakeBox(scr, 190, 6, 170, HEADER_H - 12, state_color);
  state.label = MakeLabel(state_box, &lv_font_montserrat_28, COLOR_TEXT);
  lv_obj_center(state.label);
  link_color = COLOR_NONE;
  link_box = MakeBox(scr, 370, 6, 170, HEADER_H - 12, link_color);
  link.label = MakeLabel(link_box, &lv_font_montserrat_20, COLOR_TEXT);
  lv_obj_center(link.label);

  // Position display
  for(uint32_t i = 0u; i < AXIS_ROWS; i++)
  {
    axis_row[i] = MakeBox(scr, MARGIN, ROW_Y + (int32_t)i * ROW_H, DRO_W, ROW_H - 6, COLOR_PANEL);
    axis_name[i].label = MakeLabel(axis_row[i], &lv_font_montserrat_40, COLOR_DIM);
    lv_obj_align(axis_name[i].label, LV_ALIGN_LEFT_MID, 14, 0);
    axis_value[i].label = MakeLabel(axis_row[i], &lv_font_montserrat_40, COLOR_TEXT);
    lv_obj_align(axis_value[i].label, LV_ALIGN_RIGHT_MID, -14, 0);
    lv_obj_add_flag(axis_row[i], LV_OBJ_FLAG_HIDDEN);
  }
  units.label = MakeLabel(scr, &lv_font_montserrat_20, COLOR_DIM);
  lv_obj_set_pos(units.label, MARGIN, 300);
  info.label = MakeLabel(scr, &lv_font_montserrat_20, COLOR_TEXT);
  lv_obj_set_pos(info.label, MARGIN, 330);
  panel.label = MakeLabel(scr, &lv_font_montserrat_20, COLOR_TEXT);
  lv_obj_set_pos(panel.label, MARGIN, 362);
  message.label = MakeLabel(scr, &lv_font_montserrat_28, COLOR_WARN);
  lv_obj_set_pos(message.label, MARGIN, 404);

  // Touch buttons: two columns, Cycle Start across both
  static const struct {uint32_t bit; const char* name; uint32_t color;} DEF[BUTTONS] =
  {
    {PANEL_BTN_FEED_HOLD, "FEED HOLD", COLOR_WARN},
    {PANEL_BTN_RESET, "RESET", COLOR_STOP},
    {PANEL_BTN_CYCLE_START, "CYCLE START", COLOR_OK},
    {PANEL_BTN_JOG_MINUS, "JOG -", COLOR_BTN},
    {PANEL_BTN_JOG_PLUS, "JOG +", COLOR_BTN},
    {PANEL_BTN_RAPID, "RAPID", COLOR_BTN},
    {PANEL_BTN_COOLANT, "COOLANT", COLOR_BTN},
    {PANEL_BTN_OPT_STOP, "OPT STOP", COLOR_BTN},
    {PANEL_BTN_BLOCK_DELETE, "BLOCK DEL", COLOR_BTN},
    {PANEL_BTN_LUBE, "LUBE", COLOR_BTN},
    {PANEL_BTN_TOOL_DECLAMP, "TOOL DECL", COLOR_BTN},
  };
  for(uint32_t i = 0u; i < BUTTONS; i++)
  {
    btn[i].bit = DEF[i].bit;
    btn[i].name = DEF[i].name;
    btn[i].color = DEF[i].color;
    int32_t x = BTN_X;
    int32_t y = ROW_Y;
    int32_t w = BTN_W;
    if(i < 2u)
    {
      x = BTN_X + (int32_t)i * (BTN_W + BTN_GAP);
    }
    else if(i == 2u)
    {
      y = ROW_Y + BTN_ROW;
      w = 2 * BTN_W + BTN_GAP;
    }
    else
    {
      uint32_t k = i - 3u;
      x = BTN_X + (int32_t)(k % 2u) * (BTN_W + BTN_GAP);
      y = ROW_Y + (int32_t)(2u + k / 2u) * BTN_ROW;
    }
    (void)MakeButton(scr, x, y, w, BTN_H, btn[i]);
  }

  // Cycle Start confirmation: covers the screen, so nothing else is touched
  confirm = lv_obj_create(scr);
  lv_obj_set_pos(confirm, 0, 0);
  lv_obj_set_size(confirm, 800, 480);
  lv_obj_set_style_bg_color(confirm, lv_color_hex(0x000000u), 0);
  lv_obj_set_style_bg_opa(confirm, LV_OPA_70, 0);
  lv_obj_set_style_border_width(confirm, 0, 0);
  lv_obj_set_style_radius(confirm, 0, 0);
  lv_obj_remove_flag(confirm, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t* box = MakeBox(confirm, 200, 130, 400, 220, COLOR_PANEL);
  lv_obj_t* q = MakeLabel(box, &lv_font_montserrat_28, COLOR_TEXT);
  lv_label_set_text(q, "Start the cycle?");
  lv_obj_align(q, LV_ALIGN_TOP_MID, 0, 30);
  static const char* const ANSWER[2] = {"YES", "NO"};
  for(uint32_t i = 0u; i < 2u; i++)
  {
    lv_obj_t* b = lv_button_create(box);
    lv_obj_set_size(b, 150, 70);
    lv_obj_align(b, LV_ALIGN_BOTTOM_MID, (i == 0u) ? -90 : 90, -24);
    lv_obj_set_style_bg_color(b, lv_color_hex((i == 0u) ? COLOR_OK : COLOR_BTN), 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t* l = MakeLabel(b, &lv_font_montserrat_28, COLOR_TEXT);
    lv_label_set_text(l, ANSWER[i]);
    lv_obj_center(l);
    // user data: non-null for YES
    lv_obj_set_user_data(b, (i == 0u) ? (void*)this : nullptr);
    lv_obj_add_event_cb(b, OnConfirm, LV_EVENT_CLICKED, this);
  }
  lv_obj_add_flag(confirm, LV_OBJ_FLAG_HIDDEN);
}

// *****************************************************************************
// ***   Private: ShowConfirm   ************************************************
// *****************************************************************************
void MachineScreen::ShowConfirm(bool show)
{
  if(show)
  {
    confirm_ms = lv_tick_get();
    lv_obj_remove_flag(confirm, LV_OBJ_FLAG_HIDDEN);
  }
  else
  {
    lv_obj_add_flag(confirm, LV_OBJ_FLAG_HIDDEN);
  }
}

// *****************************************************************************
// ***   Private: OnButton   ***************************************************
// *****************************************************************************
void MachineScreen::OnButton(lv_event_t* e)
{
  MachineScreen* self = (MachineScreen*)lv_event_get_user_data(e);
  lv_obj_t* obj = (lv_obj_t*)lv_event_get_target(e);
  Button* b = (Button*)lv_obj_get_user_data(obj);
  lv_event_code_t code = lv_event_get_code(e);
  if((self == nullptr) || (b == nullptr) || lv_obj_has_state(obj, LV_STATE_DISABLED))
  {
    ; // Nothing to do
  }
  else if(b->bit == PANEL_BTN_CYCLE_START)
  {
    // Only after the operator confirms
    if(code == LV_EVENT_CLICKED) self->ShowConfirm(true);
  }
  else if((TouchInput::TOGGLE_MASK & (1u << b->bit)) != 0u)
  {
    // A tap flips the switch
    if(code == LV_EVENT_CLICKED) self->touch.Press(b->bit);
  }
  else
  {
    // Stops and held buttons act at once: the level follows in PollTouch()
    if(code == LV_EVENT_PRESSED) self->touch.Press(b->bit);
  }
}

// *****************************************************************************
// ***   Private: OnConfirm   **************************************************
// *****************************************************************************
void MachineScreen::OnConfirm(lv_event_t* e)
{
  MachineScreen* self = (MachineScreen*)lv_event_get_user_data(e);
  lv_obj_t* obj = (lv_obj_t*)lv_event_get_target(e);
  if(self != nullptr)
  {
    // YES only while starts are allowed; the panel task checks again
    if((lv_obj_get_user_data(obj) != nullptr) && self->starts_ok) self->touch.Press(PANEL_BTN_CYCLE_START);
    self->ShowConfirm(false);
  }
}

// *****************************************************************************
// ***   Public: PollTouch   ***************************************************
// *****************************************************************************
void MachineScreen::PollTouch(void)
{
  bool shown = (scr != nullptr) && (lv_screen_active() == scr) && lv_obj_has_flag(confirm, LV_OBJ_FLAG_HIDDEN);
  if(!shown)
  {
    touch.ReleaseAll();
  }
  else
  {
    for(uint32_t i = 0u; i < BUTTONS; i++)
    {
      if(btn[i].bit != PANEL_BTN_CYCLE_START)
      {
        bool held = lv_obj_has_state(btn[i].obj, LV_STATE_PRESSED) && !lv_obj_has_state(btn[i].obj, LV_STATE_DISABLED);
        touch.SetHeld(btn[i].bit, held);
      }
    }
  }
  // The confirmation doesn't wait for ever
  if(!lv_obj_has_flag(confirm, LV_OBJ_FLAG_HIDDEN) && ((uint32_t)(lv_tick_get() - confirm_ms) >= CONFIRM_MS))
  {
    ShowConfirm(false);
  }
}

// *****************************************************************************
// ***   Public: Update   ******************************************************
// *****************************************************************************
void MachineScreen::Update(const PanelLinkCore::Snapshot& s, bool grbl, const char* msg, uint16_t toggled)
{
  (void)toggled;
  GrblComm& gc = GrblComm::GetInstance();
  char buf[TEXT_LEN];

  // Controller state
  GrblComm::state_t st = grbl ? gc.GetState() : GrblComm::UNKNOWN;
  uint32_t color = COLOR_NONE;
  if(!grbl) color = COLOR_NONE;
  else if(st == GrblComm::IDLE) color = COLOR_OK;
  else if((st == GrblComm::RUN) || (st == GrblComm::JOG) || (st == GrblComm::HOME)) color = COLOR_RUN;
  else if((st == GrblComm::HOLD) || (st == GrblComm::DOOR) || (st == GrblComm::TOOL)) color = COLOR_WARN;
  else if(st == GrblComm::ALARM) color = COLOR_STOP;
  else
  {
    ; // Do nothing - MISRA rule
  }
  SetBoxColor(state_box, state_color, color);
  SetText(state, grbl ? gc.GetCurrentStateName() : "OFF");
  lv_obj_center(state.label);

  // Panel link
  bool fault = s.up && ((s.latest.flags & PANEL_FLAG_INPUT_FAULT) != 0u);
  bool estop = s.up && ((s.latest.buttons & (1u << PANEL_BTN_ESTOP)) != 0u);
  if(!s.seen) color = COLOR_NONE;
  else if(!s.up) color = COLOR_STOP;
  else if(estop) color = COLOR_STOP;
  else if(fault) color = COLOR_WARN;
  else color = COLOR_OK;
  SetBoxColor(link_box, link_color, color);
  SetText(link, estop ? "E-STOP" : PanelLinkCore::StatusText(s));
  lv_obj_center(link.label);

  // Positions
  bool known = grbl && (st != GrblComm::UNKNOWN);
  uint32_t n = grbl ? gc.GetNumberOfAxis() : 3u;
  if(n > AXIS_ROWS) n = AXIS_ROWS;
  for(uint32_t i = 0u; i < AXIS_ROWS; i++)
  {
    if(i < n)
    {
      lv_obj_remove_flag(axis_row[i], LV_OBJ_FLAG_HIDDEN);
      SetText(axis_name[i], grbl ? gc.GetAxisName((uint8_t)i) : AXIS_SEL_NAMES[i]);
      if(known)
      {
        (void)gc.ValueToStringWithScaler(buf, sizeof(buf), gc.GetAxisPosition((uint8_t)i), gc.GetReportUnitsScaler((uint8_t)i));
      }
      else
      {
        (void)snprintf(buf, sizeof(buf), "---");
      }
      SetText(axis_value[i], buf);
      lv_obj_align(axis_value[i].label, LV_ALIGN_RIGHT_MID, -14, 0);
    }
    else
    {
      lv_obj_add_flag(axis_row[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
  if(!grbl) (void)snprintf(buf, sizeof(buf), "grblHAL link off (serial monitor: g)");
  else (void)snprintf(buf, sizeof(buf), "%s   control: %s", known ? gc.GetReportUnits() : "", gc.IsInControl() ? "yes" : "no");
  SetText(units, buf);
  if(known)
  {
    (void)snprintf(buf, sizeof(buf), "Feed %ld%%   Rapid %ld%%   Spindle %ld%%", (long)gc.GetFeedOverride(),
                   (long)gc.GetRapidOverride(), (long)gc.GetSpeedOverride());
  }
  else
  {
    buf[0] = '\0';
  }
  SetText(info, buf);

  // Panel selectors as PanelCtrl sees them
  if(s.up)
  {
    uint8_t mode = panel_sel_check(PANEL_SEL_MODE, s.confirmed.sel[PANEL_SEL_MODE]);
    uint8_t axis = panel_sel_check(PANEL_SEL_AXIS, s.confirmed.sel[PANEL_SEL_AXIS]);
    const char* mode_name = ((mode >= 1u) && (mode <= NumberOf(MODE_SEL_NAMES))) ? MODE_SEL_NAMES[mode - 1u] : "--";
    const char* axis_sel = ((axis >= 1u) && (axis <= NumberOf(AXIS_SEL_NAMES))) ? AXIS_SEL_NAMES[axis - 1u] : "--";
    (void)snprintf(buf, sizeof(buf), "Panel: %s, axis %s", mode_name, axis_sel);
  }
  else
  {
    (void)snprintf(buf, sizeof(buf), "Panel: no link - only FEED HOLD and RESET work");
  }
  SetText(panel, buf);
  SetText(message, (msg != nullptr) ? msg : "");

  // Switch states as the controller reports them
  for(uint32_t i = 0u; i < BUTTONS; i++)
  {
    int on = -1;
    if(known && (btn[i].bit == PANEL_BTN_COOLANT)) on = gc.GetCoolantFlood() ? 1 : 0;
    else if(known && (btn[i].bit == PANEL_BTN_OPT_STOP)) on = gc.IsPinActive('T') ? 1 : 0;
    else if(known && (btn[i].bit == PANEL_BTN_BLOCK_DELETE)) on = gc.IsPinActive('L') ? 1 : 0;
    else
    {
      ; // Not a switch, or not known
    }
    if(on >= 0)
    {
      (void)snprintf(buf, sizeof(buf), "%s\n%s", btn[i].name, (on != 0) ? "ON" : "OFF");
      SetText(btn[i].text, buf);
    }
    else
    {
      SetText(btn[i].text, btn[i].name);
    }
    lv_obj_center(btn[i].text.label);
  }

  // Which buttons work: stops with the grblHAL link, the rest also needs the
  // panel link(the E-stop state)
  stops_ok = grbl;
  starts_ok = grbl && s.up;
  for(uint32_t i = 0u; i < BUTTONS; i++)
  {
    bool ok = ((TouchInput::STOP_MASK & (1u << btn[i].bit)) != 0u) ? stops_ok : starts_ok;
    if(ok) lv_obj_remove_state(btn[i].obj, LV_STATE_DISABLED);
    else lv_obj_add_state(btn[i].obj, LV_STATE_DISABLED);
  }
  if(!starts_ok) ShowConfirm(false);
}
