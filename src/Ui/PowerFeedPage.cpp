//******************************************************************************
//  @file PowerFeedPage.cpp
//
//  @details The POWER FEED page: SmartPendant's DelayControlScr on the 7"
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
#include "Ui/PowerFeedPage.h"
#include "Ui/Frame.h"
#include "Port/MachineLink.h"
#include <stdio.h>

using namespace UiKit;

// Layout in the page area(800 x AREA_H): a row per axis, the scale buttons,
// the feed. Rows not higher than the 3.5" windows' 60 px.
static constexpr int32_t ROW_H_MAX = 60;
static constexpr int32_t NAME_W = 96;
static constexpr int32_t DW_X = NAME_W + BORDER_W;
static constexpr int32_t DW_W = 400;
static constexpr int32_t RIGHT_X = DW_X + DW_W + BORDER_W * 2;
static constexpr int32_t RIGHT_W = SCREEN_W - RIGHT_X - BORDER_W;
static constexpr int32_t FEED_NAME_W = 160;

// Scale buttons(the 3.5" texts)
static const char* const SCALE_METRIC[PowerFeed::SCALE_CNT] = {"0.001\nmm", "0.01\nmm", "0.1\nmm"};
static const char* const SCALE_IMPERIAL[PowerFeed::SCALE_CNT] = {"0.0001\ninch", "0.001\ninch", "0.01\ninch"};

// *****************************************************************************
// ***   Global: MakeWindow - a DataWindow: black, red border   **************
// *****************************************************************************
static void MakeWindow(SoftButton& b, lv_obj_t* parent)
{
  b.Create(parent, 0, 0, 10, 10, "", &lv_font_montserrat_28);
  b.SetColor(COLOR_BLACK);
  lv_obj_set_style_border_width(b.GetObj(), BORDER_W, 0);
  lv_obj_set_style_border_opa(b.GetObj(), LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(b.GetObj(), lv_color_hex(COLOR_RED), 0);
}

// *****************************************************************************
// ***   Global: MakeSmallBox - position or difference: grey border   *******
// *****************************************************************************
static lv_obj_t* MakeSmallBox(lv_obj_t* parent, Text& value)
{
  lv_obj_t* box = MakeBox(parent, 0, 0, 10, 10, COLOR_BLACK);
  lv_obj_set_style_border_width(box, BORDER_W / 2, 0);
  lv_obj_set_style_border_color(box, lv_color_hex(COLOR_GREY), 0);
  lv_obj_set_style_pad_hor(box, BORDER_W, 0);
  value.label = MakeLabel(box, &lv_font_montserrat_14, COLOR_WHITE);
  lv_obj_align(value.label, LV_ALIGN_RIGHT_MID, 0, 0);
  return box;
}

// *****************************************************************************
// ***   Global: SetBorder - colour, only when it changes   ******************
// *****************************************************************************
static void SetBorder(SoftButton& b, uint32_t& shown, uint32_t color)
{
  if(color != shown)
  {
    shown = color;
    lv_obj_set_style_border_color(b.GetObj(), lv_color_hex(color), 0);
  }
}

// *****************************************************************************
// ***   Global: FormatValue - "1.125 mm"   ***********************************
// *****************************************************************************
static void FormatValue(char* buf, uint32_t size, int32_t value, uint8_t axis)
{
  GrblComm& gc = GrblComm::GetInstance();
  char num[24];
  FormatFixed(num, sizeof(num), value, gc.GetReportUnitsPrecision(axis));
  (void)snprintf(buf, size, "%s %s", num, gc.GetReportUnits(axis));
}

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
Result PowerFeedPage::Create(lv_obj_t* area)
{
  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    axis_name[i].label = MakeLabel(area, &lv_font_montserrat_40, COLOR_WHITE);
    lv_obj_set_width(axis_name[i].label, NAME_W);
    lv_obj_set_style_text_align(axis_name[i].label, LV_TEXT_ALIGN_CENTER, 0);
    MakeWindow(dw[i], area);
    dw[i].SetCallback(OnButton, this);
    dw_color[i] = COLOR_RED;
    real_box[i] = MakeSmallBox(area, real_val[i]);
    diff_box[i] = MakeSmallBox(area, diff_val[i]);
  }
  // Lathe: Radius/Diameter on top of the X window
  x_mode_str.label = MakeLabel(dw[0].GetObj(), &lv_font_montserrat_14, COLOR_WHITE);
  lv_obj_align(x_mode_str.label, LV_ALIGN_TOP_LEFT, 0, -4);
  for(uint32_t i = 0u; i < SCALE_CNT; i++)
  {
    scale_btn[i].Create(area, 0, 0, 10, 10, "", &lv_font_montserrat_20);
    scale_btn[i].SetCallback(OnButton, this);
  }
  feed_name = MakeLabel(area, &lv_font_montserrat_40, COLOR_WHITE);
  lv_label_set_text(feed_name, "FEED:");
  lv_obj_set_width(feed_name, FEED_NAME_W);
  lv_obj_set_style_text_align(feed_name, LV_TEXT_ALIGN_CENTER, 0);
  MakeWindow(dw_feed, area);
  dw_feed.SetCallback(OnButton, this);
  feed_color = COLOR_RED;
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Setup   *******************************************************
// *****************************************************************************
Result PowerFeedPage::Setup(void)
{
  GrblComm& gc = GrblComm::GetInstance();
  axis_rows = gc.GetLimitedNumberOfAxis(AXIS_CNT);
  // Row height: the axes, the scale buttons and the feed
  int32_t rows = (int32_t)axis_rows + 2;
  int32_t row_h = AREA_H / rows - BORDER_W * 2;
  if(row_h > ROW_H_MAX) row_h = ROW_H_MAX;
  const lv_font_t* font = (row_h >= 56) ? &lv_font_montserrat_40 : ((row_h >= 40) ? &lv_font_montserrat_28 : &lv_font_montserrat_20);
  int32_t half_h = (row_h - BORDER_W) / 2;

  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    bool row = (i < axis_rows);
    int32_t y = BORDER_W + (int32_t)i * (row_h + BORDER_W * 2);
    lv_obj_set_style_text_font(axis_name[i].label, font, 0);
    SetText(axis_name[i], row ? gc.GetAxisName((uint8_t)i) : "");
    lv_obj_set_pos(axis_name[i].label, 0, y + (row_h - lv_font_get_line_height(font)) / 2);
    lv_obj_set_pos(dw[i].GetObj(), DW_X, y);
    lv_obj_set_size(dw[i].GetObj(), DW_W, row_h);
    lv_obj_set_style_text_font(lv_obj_get_child(dw[i].GetObj(), 0), font, 0);
    lv_obj_align(lv_obj_get_child(dw[i].GetObj(), 0), LV_ALIGN_RIGHT_MID, 0, 0);
    // Position on top, difference below
    lv_obj_set_pos(real_box[i], RIGHT_X, y);
    lv_obj_set_size(real_box[i], RIGHT_W, half_h);
    lv_obj_set_pos(diff_box[i], RIGHT_X, y + row_h - half_h);
    lv_obj_set_size(diff_box[i], RIGHT_W, half_h);
    SetShown(axis_name[i].label, row);
    SetShown(real_box[i], row);
    SetShown(diff_box[i], row);
  }

  int32_t scale_y = BORDER_W + (int32_t)axis_rows * (row_h + BORDER_W * 2);
  for(uint32_t i = 0u; i < SCALE_CNT; i++)
  {
    lv_obj_set_pos(scale_btn[i].GetObj(), (int32_t)i * (SCREEN_W / 3) + BORDER_W, scale_y);
    lv_obj_set_size(scale_btn[i].GetObj(), SCREEN_W / 3 - BORDER_W * 2, row_h);
    scale_btn[i].SetString(gc.IsMetric() ? SCALE_METRIC[i] : SCALE_IMPERIAL[i]);
  }
  int32_t feed_y = scale_y + row_h + BORDER_W * 2;
  lv_obj_set_style_text_font(feed_name, font, 0);
  lv_obj_set_pos(feed_name, 0, feed_y + (row_h - lv_font_get_line_height(font)) / 2);
  lv_obj_set_pos(dw_feed.GetObj(), FEED_NAME_W + BORDER_W, feed_y);
  lv_obj_set_size(dw_feed.GetObj(), SCREEN_W - FEED_NAME_W - BORDER_W * 2, row_h);
  lv_obj_set_style_text_font(lv_obj_get_child(dw_feed.GetObj(), 0), font, 0);
  lv_obj_align(lv_obj_get_child(dw_feed.GetObj(), 0), LV_ALIGN_RIGHT_MID, 0, 0);

  // Targets at the positions, feed 300, scale 0.01 mm
  feed.Setup(gc);
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
Result PowerFeedPage::Show(void)
{
  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    if(i < axis_rows) dw[i].Show();
    else dw[i].Hide();
  }
  for(uint32_t i = 0u; i < SCALE_CNT; i++)
  {
    scale_btn[i].Show();
  }
  dw_feed.Show();
  UpdateObjects();
  Input::GetInstance().AddKnobHandler(this);
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
Result PowerFeedPage::Hide(void)
{
  Input::GetInstance().DeleteKnobHandler(this);
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: TimerExpired   ************************************************
// *****************************************************************************
Result PowerFeedPage::TimerExpired(uint32_t interval)
{
  (void)interval;
  GrblComm& gc = GrblComm::GetInstance();
  Frame& f = Frame::GetInstance();

  // Radius/Diameter on a lathe
  bool lathe = (gc.GetModeOfOperation() == GrblComm::MODE_OF_OPERATION_LATHE);
  SetText(x_mode_str, lathe ? (gc.IsLatheDiameterMode() ? "Diameter" : "Radius") : "");

  // A jog ended: targets at the positions
  feed.Tick(gc);

  f.UpdateLeftButtonIdleText("Go!");
  f.UpdateRightButtonIdleText("Current");

  char buf[32];
  for(uint32_t i = 0u; i < axis_rows; i++)
  {
    FormatValue(buf, sizeof(buf), feed.GetTarget(i), (uint8_t)i);
    dw[i].SetString(buf);
    FormatValue(buf, sizeof(buf), gc.GetAxisPosition((uint8_t)i), (uint8_t)i);
    SetText(real_val[i], buf);
    FormatValue(buf, sizeof(buf), feed.GetDifference(gc, i), (uint8_t)i);
    SetText(diff_val[i], buf);
  }
  (void)snprintf(buf, sizeof(buf), "%ld %s", (long)feed.GetFeed(), gc.GetReportFeedUnits());
  dw_feed.SetString(buf);
  UpdateObjects();
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: ProcessCallback   *********************************************
// *****************************************************************************
Result PowerFeedPage::ProcessCallback(const void* ptr)
{
  Result result = Result::RESULT_OK;
  GrblComm& gc = GrblComm::GetInstance();
  Frame& f = Frame::GetInstance();
  bool grbl = MachineLink::IsGrblStarted();

  if(ptr == &f.GetLeftButton())
  {
    // Go! in IDLE, otherwise the frame's Run/Hold
    result = grbl ? feed.Go(gc) : Result(Result::ERR_UNHANDLED_REQUEST);
  }
  else if(ptr == &f.GetRightButton())
  {
    // Current in IDLE, otherwise the frame's Stop/Reset/Unlock
    result = grbl ? feed.Current(gc) : Result(Result::ERR_UNHANDLED_REQUEST);
  }
  else if(ptr == &dw_feed)
  {
    feed.SelectAxis(AXIS_CNT);
  }
  else
  {
    for(uint32_t i = 0u; i < SCALE_CNT; i++)
    {
      if(ptr == &scale_btn[i]) feed.SetScale(i);
    }
    for(uint32_t i = 0u; i < axis_rows; i++)
    {
      if(ptr == &dw[i]) feed.SelectAxis(i);
    }
  }
  UpdateObjects();
  return result;
}

// *****************************************************************************
// ***   Public: OnKnob   ******************************************************
// *****************************************************************************
void PowerFeedPage::OnKnob(int32_t clicks)
{
  feed.OnKnob(clicks);
}

// *****************************************************************************
// ***   Private: UpdateObjects   **********************************************
// *****************************************************************************
void PowerFeedPage::UpdateObjects(void)
{
  GrblComm& gc = GrblComm::GetInstance();
  SetBorder(dw_feed, feed_color, (feed.GetAxis() < AXIS_CNT) ? COLOR_RED : COLOR_GREEN);
  for(uint32_t i = 0u; i < axis_rows; i++)
  {
    // Selected green; yellow: this axis will move
    uint32_t color = COLOR_RED;
    if(i == feed.GetAxis()) color = COLOR_GREEN;
    else if(feed.GetDifference(gc, i) != 0) color = COLOR_YELLOW;
    else
    {
      ; // Do nothing - MISRA rule
    }
    SetBorder(dw[i], dw_color[i], color);
  }
  scale_btn[0u].SetPressed(feed.GetScale() == 1);
  scale_btn[1u].SetPressed(feed.GetScale() == 10);
  scale_btn[2u].SetPressed(feed.GetScale() == 100);
}

// *****************************************************************************
// ***   Private: OnButton   ***************************************************
// *****************************************************************************
void PowerFeedPage::OnButton(void* param, const void* ptr)
{
  PowerFeedPage* ths = static_cast<PowerFeedPage*>(param);
  if(ths != nullptr) (void)ths->ProcessCallback(ptr);
}
