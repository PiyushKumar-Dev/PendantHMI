//******************************************************************************
//  @file MpgPage.cpp
//
//  @details The MPG page: SmartPendant's DirectControlScr on the 7" screen,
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
#include "Ui/MpgPage.h"
#include "Ui/Frame.h"
#include "Port/MachineLink.h"
#include "Port/PendantLogic.h"
#include <stdio.h>
#include <string.h>

using namespace UiKit;

// Layout in the page area(800 x AREA_H): axis rows on the left, scale and
// spindle on the right
static constexpr int32_t LEFT_W = 528;
static constexpr int32_t NAME_W = 72;
static constexpr int32_t ZERO_W = 96;
static constexpr int32_t DW_X = NAME_W + BORDER_W;
static constexpr int32_t DW_W = LEFT_W - NAME_W - ZERO_W - 2 * BORDER_W;
static constexpr int32_t ROW_H_MAX = 96;
static constexpr int32_t RIGHT_X = LEFT_W + 2 * BORDER_W;
static constexpr int32_t RIGHT_W = SCREEN_W - RIGHT_X - BORDER_W;
static constexpr int32_t HALF_W = (RIGHT_W - BORDER_W) / 2;
static constexpr int32_t SCALE_H = 64;
static constexpr int32_t SPINDLE_Y = 2 * (SCALE_H + BORDER_W) + BORDER_W;
static constexpr int32_t SPINDLE_H = 80;
static constexpr int32_t SPINDLE_BTN_Y = SPINDLE_Y + SPINDLE_H + BORDER_W * 2;
static constexpr int32_t SPINDLE_BTN_H = 56;
static constexpr int32_t VERSION_Y = SPINDLE_BTN_Y + SPINDLE_BTN_H + BORDER_W * 2;

// *****************************************************************************
// ***   GrblJog - the jog's machine: GrblComm   *******************************
// *****************************************************************************
class GrblJog : public IJogMachine
{
  public:
    virtual Result Jog(uint8_t a, int32_t distance, uint32_t feed_x100)
    {
      return GrblComm::GetInstance().Jog(a, distance, feed_x100, false);
    }
    virtual uint32_t GetAxisMaxFeedX100(uint8_t a) {return GrblComm::GetInstance().GetAxisMaxFeedX100(a);}
    virtual int32_t GetReportUnitsScaler(uint8_t a) {return GrblComm::GetInstance().GetReportUnitsScaler(a);}
    virtual bool IsRotaryAxis(uint8_t a) {return GrblComm::GetInstance().IsRotaryAxis(a);}
    virtual bool IsLathe(void)
    {
      return GrblComm::GetInstance().GetModeOfOperation() == GrblComm::MODE_OF_OPERATION_LATHE;
    }
};
static GrblJog grbl_jog;

// *****************************************************************************
// ***   Global: IsLathe   *****************************************************
// *****************************************************************************
static bool IsLathe(void)
{
  return GrblComm::GetInstance().GetModeOfOperation() == GrblComm::MODE_OF_OPERATION_LATHE;
}

// *****************************************************************************
// ***   Global: SetBorder - colour of a window's border   *******************
// *****************************************************************************
static void SetBorder(SoftButton& b, bool selected)
{
  lv_obj_set_style_border_color(b.GetObj(), lv_color_hex(selected ? COLOR_GREEN : COLOR_RED), 0);
}

// *****************************************************************************
// ***   Global: MakeWindow - a DataWindow: black, red border   **************
// *****************************************************************************
static void MakeWindow(SoftButton& b, lv_obj_t* parent, const lv_font_t* font)
{
  b.Create(parent, 0, 0, 10, 10, "", font);
  b.SetColor(COLOR_BLACK);
  lv_obj_set_style_border_width(b.GetObj(), BORDER_W, 0);
  lv_obj_set_style_border_opa(b.GetObj(), LV_OPA_COVER, 0);
  SetBorder(b, false);
}

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
Result MpgPage::Create(lv_obj_t* area)
{
  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    axis_name[i].label = MakeLabel(area, &lv_font_montserrat_40, COLOR_WHITE);
    lv_obj_set_width(axis_name[i].label, NAME_W);
    lv_obj_set_style_text_align(axis_name[i].label, LV_TEXT_ALIGN_CENTER, 0);
    MakeWindow(dw[i], area, &lv_font_montserrat_40);
    dw[i].SetCallback(OnButton, this);
    zero_btn[i].Create(area, 0, 0, ZERO_W, 10, "<0>", &lv_font_montserrat_28);
    zero_btn[i].SetCallback(OnButton, this);
  }
  // Lathe: the X name is the Radius/Diameter button, the mode in X's window
  x_mode_btn.Create(area, 0, 0, NAME_W, 10, "", &lv_font_montserrat_40);
  x_mode_btn.SetCallback(OnButton, this);
  x_mode_str.label = MakeLabel(dw[0].GetObj(), &lv_font_montserrat_14, COLOR_WHITE);
  lv_obj_align(x_mode_str.label, LV_ALIGN_TOP_LEFT, 0, -4);
  SetShown(x_mode_str.label, false);

  // Scale buttons, two by two
  for(uint32_t i = 0u; i < SCALE_CNT; i++)
  {
    int32_t x = RIGHT_X + (int32_t)(i % 2u) * (HALF_W + BORDER_W);
    int32_t y = BORDER_W + (int32_t)(i / 2u) * (SCALE_H + BORDER_W);
    scale_btn[i].Create(area, x, y, HALF_W, SCALE_H, "", &lv_font_montserrat_20);
    scale_btn[i].SetCallback(OnButton, this);
  }

  // Spindle
  MakeWindow(spindle_dw, area, &lv_font_montserrat_40);
  lv_obj_set_pos(spindle_dw.GetObj(), RIGHT_X, SPINDLE_Y);
  lv_obj_set_size(spindle_dw.GetObj(), RIGHT_W, SPINDLE_H);
  lv_obj_align(lv_obj_get_child(spindle_dw.GetObj(), 0), LV_ALIGN_BOTTOM_RIGHT, 0, 4);
  spindle_dw.SetCallback(OnButton, this);
  lv_obj_t* name = MakeLabel(spindle_dw.GetObj(), &lv_font_montserrat_14, COLOR_WHITE);
  lv_label_set_text(name, "SPINDLE");
  lv_obj_align(name, LV_ALIGN_TOP_LEFT, 0, -4);
  spindle_dir_btn.Create(area, RIGHT_X, SPINDLE_BTN_Y, HALF_W, SPINDLE_BTN_H, "CW", &lv_font_montserrat_28);
  spindle_dir_btn.SetCallback(OnButton, this);
  spindle_ctrl_btn.Create(area, RIGHT_X + HALF_W + BORDER_W, SPINDLE_BTN_Y, HALF_W, SPINDLE_BTN_H, "START",
                          &lv_font_montserrat_28);
  spindle_ctrl_btn.SetCallback(OnButton, this);

  // Version(the 3.5" shows its own and the crystal)
  version.label = MakeLabel(area, &lv_font_montserrat_14, COLOR_WHITE);
  lv_obj_set_pos(version.label, RIGHT_X, VERSION_Y);
  char ver[48];
  (void)snprintf(ver, sizeof(ver), "PendantHMI, logic %u.%03u.%u" VERSION_SUFFIX, (unsigned)VERSION_MAJOR,
                 (unsigned)VERSION_MINOR, (unsigned)VERSION_BUILD);
  SetText(version, ver);
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Setup   *******************************************************
// *****************************************************************************
Result MpgPage::Setup(void)
{
  GrblComm& gc = GrblComm::GetInstance();
  axis_rows = gc.GetLimitedNumberOfAxis(AXIS_CNT);
  // Row height: all rows in the area, not higher than ROW_H_MAX
  int32_t rows = (axis_rows > 0u) ? (int32_t)axis_rows : 1;
  int32_t row_h = (AREA_H - BORDER_W) / rows - BORDER_W;
  if(row_h > ROW_H_MAX) row_h = ROW_H_MAX;
  const lv_font_t* font = (row_h >= 64) ? &lv_font_montserrat_40 : &lv_font_montserrat_28;
  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    int32_t y = BORDER_W + (int32_t)i * (row_h + BORDER_W);
    lv_obj_set_pos(dw[i].GetObj(), DW_X, y);
    lv_obj_set_size(dw[i].GetObj(), DW_W, row_h);
    lv_obj_set_style_text_font(lv_obj_get_child(dw[i].GetObj(), 0), font, 0);
    lv_obj_align(lv_obj_get_child(dw[i].GetObj(), 0), LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_pos(zero_btn[i].GetObj(), DW_X + DW_W + BORDER_W, y);
    lv_obj_set_size(zero_btn[i].GetObj(), ZERO_W, row_h);
    lv_obj_set_style_text_font(axis_name[i].label, font, 0);
    SetText(axis_name[i], (i < axis_rows) ? gc.GetAxisName((uint8_t)i) : "");
    lv_obj_set_pos(axis_name[i].label, 0, y + (row_h - lv_font_get_line_height(font)) / 2);
  }
  lv_obj_set_pos(x_mode_btn.GetObj(), 0, BORDER_W);
  lv_obj_set_size(x_mode_btn.GetObj(), NAME_W, row_h);
  lv_obj_set_style_text_font(lv_obj_get_child(x_mode_btn.GetObj(), 0), font, 0);
  x_mode_btn.SetString(gc.GetAxisName(GrblComm::AXIS_X));

  // Third scale button pressed
  scale_sel = 2u;
  for(uint32_t i = 0u; i < SCALE_CNT; i++)
  {
    scale_btn[i].SetPressed(i == scale_sel);
  }

  // Spindle speed limits of the controller
  spindle_min = gc.GetSpindleMinSpeed();
  spindle_max = gc.GetSpindleMaxSpeed();
  spindle_speed = spindle_min;
  SetSpindleNumber(spindle_min);
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
Result MpgPage::Show(void)
{
  GrblComm& gc = GrblComm::GetInstance();
  Frame& f = Frame::GetInstance();

  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    bool row = (i < axis_rows);
    SetShown(axis_name[i].label, row);
    if(row)
    {
      dw[i].Show();
      zero_btn[i].Show();
    }
    else
    {
      dw[i].Hide();
      zero_btn[i].Hide();
    }
  }

  // No axis picked: no accidental movement
  axis = AXIS_CNT;
  SelectDw(AXIS_CNT);

  UpdateScaleButtons();

  // Clicks buffered before are never jogged; speed changes neither
  jog.Reset();
  spindle_jog_val = 0;

  // Lathe: Radius/Diameter in place of the X name
  bool lathe = IsLathe() && (axis_rows > 0u);
  SetShown(x_mode_str.label, lathe);
  if(lathe)
  {
    x_mode_btn.Show();
    SetShown(axis_name[0].label, false);
  }
  else
  {
    x_mode_btn.Hide();
  }

  // Spindle: not picked, a tap resets the speed override
  spindle_dw.Show();
  SelectSpindle(false);
  spindle_dir_btn.Show();
  spindle_ctrl_btn.Show();

  if(gc.IsHomingEnabled())
  {
    // Three soft buttons, Home in the middle
    f.InitSoftButtons(true);
    f.GetMiddleButton().SetString("Home");
    f.GetMiddleButton().Show();
  }

  Input::GetInstance().AddKnobHandler(this);
  // Clicks turned before the page was shown aren't for it
  (void)Input::GetInstance().GetWheelMotion(wheel_last);
  shown = true;
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
Result MpgPage::Hide(void)
{
  Frame& f = Frame::GetInstance();
  Input::GetInstance().DeleteKnobHandler(this);
  // The wheel goes back to the panel's MPG; its jog is cancelled there
  Input::GetInstance().ClaimWheel(false);
  jog.ClearPending();
  axis = AXIS_CNT;
  // The value box, if this page opened it
  f.GetValueBox().Hide();
  f.GetMiddleButton().Hide();
  f.InitSoftButtons(false);
  shown = false;
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: TimerExpired   ************************************************
// *****************************************************************************
Result MpgPage::TimerExpired(uint32_t interval)
{
  Result result = Result::RESULT_OK;
  GrblComm& gc = GrblComm::GetInstance();
  Frame& f = Frame::GetInstance();
  Input& in = Input::GetInstance();
  bool grbl = MachineLink::IsGrblStarted();

  f.UpdateLeftButtonText();
  f.UpdateRightButtonText();

  if(IsLathe())
  {
    SetText(x_mode_str, gc.IsLatheDiameterMode() ? "Diameter" : "Radius");
  }

  // Positions
  for(uint32_t i = 0u; i < axis_rows; i++)
  {
    char num[24];
    char buf[32];
    FormatFixed(num, sizeof(num), gc.GetAxisPosition((uint8_t)i), gc.GetReportUnitsPrecision((uint8_t)i));
    (void)snprintf(buf, sizeof(buf), "%s %s", num, gc.GetReportUnits((uint8_t)i));
    dw[i].SetString(buf);
  }

  // The handwheel jogs the picked axis: claimed while an axis is picked,
  // passed by the panel in its MPG mode only. Nothing before the link runs.
  in.ClaimWheel(axis < AXIS_CNT);
  int32_t wheel_clicks = in.GetWheelMotion(wheel_last);
  bool passed = grbl && in.IsWheelPassed();
  bool match = (NVM::GetInstance().GetValue(NVM::MPG_MATCH_SPEED_LIMITS) != 0);
  result = jog.Tick(grbl_jog, axis, scale, match, wheel_clicks, passed, in.GetSpeed(), interval);

  // Spindle direction and control
  spindle_dir_btn.SetString(gc.IsSpindleCCW() ? "CCW" : "CW");
  uint32_t now_ms = RtosTick::GetTimeMs();
  if(gc.IsSpindleRunning())
  {
    spindle_ctrl_btn.SetString("STOP");
    // Current speed, but not within a second after a change
    if((uint32_t)(now_ms - spindle_change_ms) >= SPINDLE_HOLD_MS) SetSpindleNumber(gc.GetSpindleSpeed());
  }
  else
  {
    spindle_ctrl_btn.SetString("START");
  }

  // Speed changed with the knob
  if(spindle_jog_val != 0)
  {
    SetSpindleNumber(spindle_speed + spindle_jog_val * scale);
    spindle_jog_val = 0;
    spindle_change_ms = now_ms;
    if(grbl && gc.IsSpindleRunning())
    {
      (void)gc.SetSpindleSpeed(spindle_speed, gc.IsSpindleCCW());
    }
  }

  // Buttons only in control and IDLE or JOG
  if(grbl && gc.IsInControl() && ((gc.GetState() == GrblComm::IDLE) || (gc.GetState() == GrblComm::JOG)))
  {
    x_mode_btn.Enable();
    for(uint32_t i = 0u; i < AXIS_CNT; i++)
    {
      zero_btn[i].Enable();
    }
    spindle_ctrl_btn.Enable();
    // Not while the spindle runs
    if(gc.IsSpindleRunning()) spindle_dir_btn.Disable();
    else spindle_dir_btn.Enable();
  }
  else
  {
    f.GetValueBox().Hide();
    x_mode_btn.Disable();
    for(uint32_t i = 0u; i < AXIS_CNT; i++)
    {
      zero_btn[i].Disable();
    }
    spindle_ctrl_btn.Disable();
    spindle_dir_btn.Disable();
  }
  return result;
}

// *****************************************************************************
// ***   Public: ProcessCallback   *********************************************
// *****************************************************************************
Result MpgPage::ProcessCallback(const void* ptr)
{
  Result result = Result::RESULT_OK;
  GrblComm& gc = GrblComm::GetInstance();
  Frame& f = Frame::GetInstance();
  ValueBox& box = f.GetValueBox();
  bool grbl = MachineLink::IsGrblStarted();

  if((ptr == &f.GetLeftButton()) || (ptr == &f.GetRightButton()))
  {
    // The frame's Run/Hold, Stop/Reset/Unlock
    result = Result::ERR_UNHANDLED_REQUEST;
  }
  else if(ptr == &f.GetMiddleButton())
  {
    if(grbl) (void)gc.Homing();
  }
  else if(ptr == &x_mode_btn)
  {
    if(grbl)
    {
      if(gc.IsLatheDiameterMode()) (void)gc.SetLatheRadiusMode();
      else (void)gc.SetLatheDiameterMode();
    }
  }
  else if(ptr == &box)
  {
    if(box.GetResult() && grbl && (box.GetId() < AXIS_CNT))
    {
      (void)gc.SetAxisPosition((uint8_t)box.GetId(), box.GetValue());
    }
  }
  else if(ptr == &spindle_ctrl_btn)
  {
    if(grbl)
    {
      if(gc.IsSpindleRunning()) (void)gc.StopSpindle();
      else (void)gc.SetSpindleSpeed(spindle_speed, gc.IsSpindleCCW());
    }
  }
  else if(ptr == &spindle_dir_btn)
  {
    if(grbl) (void)gc.SetSpindleDirection(!gc.IsSpindleCCW());
  }
  else if(ptr == &spindle_dw)
  {
    // Speed override not 100%: back to 100%, and the speed sent again so the
    // spindle keeps the speed shown - only if it runs: M3/M4 would start it
    if(grbl && (gc.GetSpeedOverride() != 100))
    {
      (void)gc.SpeedReset();
      if(gc.IsSpindleRunning()) (void)gc.SetSpindleSpeed(spindle_speed, gc.IsSpindleCCW());
    }
    SelectSpindle(true);
    axis = AXIS_CNT;
    SelectDw(AXIS_CNT);
    UpdateScaleButtons();
  }
  else
  {
    bool found = false;
    for(uint32_t i = 0u; (i < SCALE_CNT) && !found; i++)
    {
      if(ptr == &scale_btn[i])
      {
        found = true;
        scale_sel = i;
        for(uint32_t j = 0u; j < SCALE_CNT; j++)
        {
          scale_btn[j].SetPressed(j == scale_sel);
        }
        scale = scale_val[i];
      }
    }
    for(uint32_t i = 0u; (i < axis_rows) && !found; i++)
    {
      if((ptr == &dw[i]) && dw_selected[i])
      {
        found = true;
        // Tap on the picked axis: its position in the value box
        box.Setup(gc.GetAxisName((uint8_t)i), gc.GetReportUnits(), gc.GetAxisPosition((uint8_t)i), -10000000,
                  10000000, gc.GetReportUnitsPrecision((uint8_t)i));
        box.SetCallback(OnButton, this);
        box.SetId(i);
        box.Show();
      }
      else if(ptr == &dw[i])
      {
        found = true;
        SelectSpindle(false);
        SelectDw(i);
        axis = i;
        UpdateScaleButtons();
      }
      else if(ptr == &zero_btn[i])
      {
        found = true;
        if(grbl) (void)gc.ZeroAxis((uint8_t)i);
      }
      else
      {
        ; // Do nothing - MISRA rule
      }
    }
  }
  return result;
}

// *****************************************************************************
// ***   Public: OnKnob   ******************************************************
// *****************************************************************************
void MpgPage::OnKnob(int32_t clicks)
{
  // Knob clicks never jog. The speed changes only with the spindle picked:
  // otherwise a turn right after the page is shown would change it.
  if(spindle_selected)
  {
    spindle_jog_val += clicks;
  }
}

// *****************************************************************************
// ***   Private: SelectDw   ***************************************************
// *****************************************************************************
void MpgPage::SelectDw(uint32_t idx)
{
  // idx AXIS_CNT: none
  for(uint32_t i = 0u; i < AXIS_CNT; i++)
  {
    dw_selected[i] = (i == idx);
    SetBorder(dw[i], dw_selected[i]);
  }
}

// *****************************************************************************
// ***   Private: SelectSpindle   **********************************************
// *****************************************************************************
void MpgPage::SelectSpindle(bool sel)
{
  spindle_selected = sel;
  SetBorder(spindle_dw, sel);
}

// *****************************************************************************
// ***   Private: SetSpindleNumber   *******************************************
// *****************************************************************************
void MpgPage::SetSpindleNumber(int32_t n)
{
  if(n < spindle_min) n = spindle_min;
  if(n > spindle_max) n = spindle_max;
  spindle_speed = n;
  char buf[24];
  (void)snprintf(buf, sizeof(buf), "%ld RPM", (long)n);
  spindle_dw.SetString(buf);
}

// *****************************************************************************
// ***   Private: UpdateScaleButtons   *****************************************
// *****************************************************************************
void MpgPage::UpdateScaleButtons(void)
{
  GrblComm& gc = GrblComm::GetInstance();
  NVM& nvm = NVM::GetInstance();
  for(uint32_t i = 0u; i < SCALE_CNT; i++)
  {
    memset(scale_str[i], 0, sizeof(scale_str[i]));
    if(axis < AXIS_CNT)
    {
      // The MPG feeds of the measurement system, rotary ones for a rotary axis
      uint32_t idx = gc.IsMetric() ? (uint32_t)NVM::MPG_METRIC_FEED_1 : (uint32_t)NVM::MPG_IMPERIAL_FEED_1;
      if(gc.IsRotaryAxis((uint8_t)axis)) idx = NVM::MPG_ROTARY_FEED_1;
      scale_val[i] = nvm.GetValue((NVM::Parameters)(idx + i));
      (void)gc.ValueToStringWithScalerAndUnits(scale_str[i], sizeof(scale_str[i]), scale_val[i],
                                               gc.GetReportUnitsScaler((uint8_t)axis),
                                               gc.GetReportUnits((uint8_t)axis), gc.IsRotaryAxis((uint8_t)axis));
    }
    else
    {
      // Spindle: 1, 10, 100, 1000 rpm
      scale_val[i] = (i == 0u) ? 1 : scale_val[i - 1u] * 10;
      (void)gc.ValueToStringWithScalerAndUnits(scale_str[i], sizeof(scale_str[i]), scale_val[i], 1, "rpm");
    }
    // Value and units on two lines
    for(uint32_t j = 0u; j < sizeof(scale_str[i]); j++)
    {
      if(scale_str[i][j] == ' ')
      {
        scale_str[i][j] = '\n';
        break;
      }
    }
    scale_btn[i].SetString(scale_str[i]);
    scale_btn[i].Show();
    if(i == scale_sel) scale = scale_val[i];
  }
}

// *****************************************************************************
// ***   Private: OnButton   ***************************************************
// *****************************************************************************
void MpgPage::OnButton(void* param, const void* ptr)
{
  MpgPage* ths = static_cast<MpgPage*>(param);
  if(ths != nullptr) (void)ths->ProcessCallback(ptr);
}
