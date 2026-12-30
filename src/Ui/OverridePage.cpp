//******************************************************************************
//  @file OverridePage.cpp
//
//  @details The OVERRIDE page: SmartPendant's OverrideCtrlScr on the 7"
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
#include "Ui/OverridePage.h"
#include "Ui/Frame.h"
#include "Port/MachineLink.h"
#include <stdio.h>

using namespace UiKit;

// Layout in the page area(800 x AREA_H): positions, FEED, SPEED, coolant
static constexpr int32_t AXIS_H = 48;
static constexpr int32_t ROW_H = 72;
static constexpr int32_t FEED_Y = AXIS_H + BORDER_W * 3;
static constexpr int32_t SPEED_Y = FEED_Y + ROW_H + BORDER_W * 2;
static constexpr int32_t COOLANT_Y = SPEED_Y + ROW_H + BORDER_W * 2;
static constexpr int32_t COOLANT_H = AREA_H - COOLANT_Y - BORDER_W;
static constexpr int32_t NAME_W = 176;
static constexpr int32_t DW_W = 392;
static constexpr int32_t RESET_X = NAME_W + DW_W + BORDER_W * 2;
static constexpr int32_t RESET_W = SCREEN_W - RESET_X - BORDER_W;

// *****************************************************************************
// ***   Global: MakeWindow - a DataWindow: black, red border   **************
// *****************************************************************************
static void MakeWindow(SoftButton& b, lv_obj_t* parent, int32_t y, const char* name)
{
  lv_obj_t* label = MakeLabel(parent, &lv_font_montserrat_28, COLOR_WHITE);
  lv_label_set_text(label, name);
  lv_obj_set_width(label, NAME_W);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(label, 0, y + (ROW_H - lv_font_get_line_height(&lv_font_montserrat_28)) / 2);
  b.Create(parent, NAME_W + BORDER_W, y, DW_W, ROW_H, "", &lv_font_montserrat_40);
  b.SetColor(COLOR_BLACK);
  lv_obj_set_style_border_width(b.GetObj(), BORDER_W, 0);
  lv_obj_set_style_border_opa(b.GetObj(), LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(b.GetObj(), lv_color_hex(COLOR_RED), 0);
  lv_obj_align(lv_obj_get_child(b.GetObj(), 0), LV_ALIGN_RIGHT_MID, 0, 0);
}

// *****************************************************************************
// ***   Global: SetTextColor - coolant on: green   ************************
// *****************************************************************************
static void SetTextColor(SoftButton& b, bool on)
{
  lv_obj_set_style_text_color(lv_obj_get_child(b.GetObj(), 0), lv_color_hex(on ? COLOR_GREEN : COLOR_WHITE), 0);
}

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
Result OverridePage::Create(lv_obj_t* area)
{
  // Positions
  int32_t aw = (SCREEN_W - BORDER_W * (int32_t)(AXIS_ROWS + 1u)) / (int32_t)AXIS_ROWS;
  for(uint32_t i = 0u; i < AXIS_ROWS; i++)
  {
    axis_box[i] = MakeBox(area, BORDER_W + (aw + BORDER_W) * (int32_t)i, BORDER_W, aw, AXIS_H, COLOR_BLACK);
    lv_obj_set_style_border_width(axis_box[i], BORDER_W / 2, 0);
    lv_obj_set_style_border_color(axis_box[i], lv_color_hex(COLOR_GREY), 0);
    lv_obj_set_style_pad_hor(axis_box[i], BORDER_W, 0);
    axis_name[i].label = MakeLabel(axis_box[i], &lv_font_montserrat_14, COLOR_WHITE);
    lv_obj_align(axis_name[i].label, LV_ALIGN_TOP_LEFT, 0, 2);
    axis_val[i].label = MakeLabel(axis_box[i], &lv_font_montserrat_20, COLOR_WHITE);
    lv_obj_align(axis_val[i].label, LV_ALIGN_RIGHT_MID, 0, 0);
  }

  // Overrides
  MakeWindow(feed_dw, area, FEED_Y, "FEED:");
  feed_dw.SetCallback(OnButton, this);
  feed_reset_btn.Create(area, RESET_X, FEED_Y, RESET_W, ROW_H, "100%", &lv_font_montserrat_28);
  feed_reset_btn.SetCallback(OnButton, this);
  MakeWindow(speed_dw, area, SPEED_Y, "SPEED:");
  speed_dw.SetCallback(OnButton, this);
  speed_reset_btn.Create(area, RESET_X, SPEED_Y, RESET_W, ROW_H, "100%", &lv_font_montserrat_28);
  speed_reset_btn.SetCallback(OnButton, this);

  // Coolant
  int32_t cw = SCREEN_W / 2 - BORDER_W * 2;
  flood_btn.Create(area, BORDER_W, COOLANT_Y, cw, COOLANT_H, "FLOOD", &lv_font_montserrat_28);
  flood_btn.SetCallback(OnButton, this);
  mist_btn.Create(area, SCREEN_W / 2 + BORDER_W, COOLANT_Y, cw, COOLANT_H, "MIST", &lv_font_montserrat_28);
  mist_btn.SetCallback(OnButton, this);
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Setup   *******************************************************
// *****************************************************************************
Result OverridePage::Setup(void)
{
  GrblComm& gc = GrblComm::GetInstance();
  axis_rows = gc.GetLimitedNumberOfAxis(AXIS_ROWS);
  for(uint32_t i = 0u; i < AXIS_ROWS; i++)
  {
    SetText(axis_name[i], (i < axis_rows) ? gc.GetAxisName((uint8_t)i) : "");
    SetShown(axis_box[i], i < axis_rows);
  }
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
Result OverridePage::Show(void)
{
  feed_dw.Show();
  feed_reset_btn.Show();
  speed_dw.Show();
  speed_reset_btn.Show();
  flood_btn.Show();
  mist_btn.Show();
  // Clicks buffered before are never sent
  knob.Clear();
  Select(feed_selected, speed_selected);
  Input::GetInstance().AddKnobHandler(this);
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
Result OverridePage::Hide(void)
{
  Input::GetInstance().DeleteKnobHandler(this);
  knob.Clear();
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: TimerExpired   ************************************************
// *****************************************************************************
Result OverridePage::TimerExpired(uint32_t interval)
{
  (void)interval;
  Result result = Result::RESULT_OK;
  GrblComm& gc = GrblComm::GetInstance();
  Frame& f = Frame::GetInstance();
  bool grbl = MachineLink::IsGrblStarted();

  f.UpdateLeftButtonText();
  f.UpdateRightButtonText();

  char buf[32];
  for(uint32_t i = 0u; i < axis_rows; i++)
  {
    char num[24];
    FormatFixed(num, sizeof(num), gc.GetAxisPosition((uint8_t)i), gc.GetReportUnitsPrecision((uint8_t)i));
    (void)snprintf(buf, sizeof(buf), "%s %s", num, gc.GetReportUnits((uint8_t)i));
    SetText(axis_val[i], buf);
  }

  // Current overrides and coolant
  (void)snprintf(buf, sizeof(buf), "%ld%%", (long)(grbl ? gc.GetFeedOverride() : 0));
  feed_dw.SetString(buf);
  (void)snprintf(buf, sizeof(buf), "%ld%%", (long)(grbl ? gc.GetSpeedOverride() : 0));
  speed_dw.SetString(buf);
  SetTextColor(flood_btn, grbl && gc.GetCoolantFlood());
  SetTextColor(mist_btn, grbl && gc.GetCoolantMist());

  // One step of each override per period; nothing before the link runs
  if(grbl) result = knob.Tick(gc);
  else knob.Clear();
  return result;
}

// *****************************************************************************
// ***   Public: ProcessCallback   *********************************************
// *****************************************************************************
Result OverridePage::ProcessCallback(const void* ptr)
{
  Result result = Result::RESULT_OK;
  GrblComm& gc = GrblComm::GetInstance();
  bool grbl = MachineLink::IsGrblStarted();

  if(ptr == &feed_dw)
  {
    Select(true, false);
  }
  else if(ptr == &feed_reset_btn)
  {
    if(grbl) (void)gc.FeedReset();
  }
  else if(ptr == &speed_dw)
  {
    Select(false, true);
  }
  else if(ptr == &speed_reset_btn)
  {
    if(grbl) (void)gc.SpeedReset();
  }
  else if(ptr == &flood_btn)
  {
    if(grbl) (void)gc.CoolantFloodToggle();
  }
  else if(ptr == &mist_btn)
  {
    if(grbl) (void)gc.CoolantMistToggle();
  }
  else
  {
    // The frame's Run/Hold, Stop/Reset/Unlock
    result = Result::ERR_UNHANDLED_REQUEST;
  }
  return result;
}

// *****************************************************************************
// ***   Public: OnKnob   ******************************************************
// *****************************************************************************
void OverridePage::OnKnob(int32_t clicks)
{
  knob.Add(clicks, feed_selected, speed_selected);
}

// *****************************************************************************
// ***   Private: Select   *****************************************************
// *****************************************************************************
void OverridePage::Select(bool feed, bool speed)
{
  feed_selected = feed;
  speed_selected = speed;
  lv_obj_set_style_border_color(feed_dw.GetObj(), lv_color_hex(feed ? COLOR_GREEN : COLOR_RED), 0);
  lv_obj_set_style_border_color(speed_dw.GetObj(), lv_color_hex(speed ? COLOR_GREEN : COLOR_RED), 0);
}

// *****************************************************************************
// ***   Private: OnButton   ***************************************************
// *****************************************************************************
void OverridePage::OnButton(void* param, const void* ptr)
{
  OverridePage* ths = static_cast<OverridePage*>(param);
  if(ths != nullptr) (void)ths->ProcessCallback(ptr);
}
