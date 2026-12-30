//******************************************************************************
//  @file PlaceholderPage.cpp
//
//  @details A page of the screens port not ported yet, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/PlaceholderPage.h"
#include "Ui/Frame.h"
#include <stdio.h>

using namespace UiKit;

// Bench menu rows
static const char* const BENCH_ROWS[] =
{
  "Message box test",
  "Value box test: number",
  "Value box test: list",
  "Machine status (bench screen)",
  "Panel test (bench screen)",
  "Link settings (bench screen)"
};
static constexpr int32_t BENCH_CNT = (int32_t)(sizeof(BENCH_ROWS) / sizeof(BENCH_ROWS[0]));
static const char* const LIST_ITEMS[] = {"Flood", "Mist", "None"};

// *****************************************************************************
// ***   Public: SetBench   ****************************************************
// *****************************************************************************
void PlaceholderPage::SetBench(lv_obj_t* machine, lv_obj_t* panel, lv_obj_t* settings)
{
  bench = true;
  bench_scr[0] = machine;
  bench_scr[1] = panel;
  bench_scr[2] = settings;
}

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
Result PlaceholderPage::Create(lv_obj_t* area)
{
  lv_obj_t* title = MakeLabel(area, &lv_font_montserrat_40, COLOR_WHITE);
  lv_label_set_text(title, name);
  lv_obj_set_pos(title, 16, 8);
  lv_obj_t* info = MakeLabel(area, &lv_font_montserrat_20, COLOR_YELLOW);
  char buf[64];
  (void)snprintf(buf, sizeof(buf), "Not ported yet: phase %u of the screens port", (unsigned)phase);
  lv_label_set_text(info, buf);
  lv_obj_set_pos(info, 16, 62);
  key_text.label = MakeLabel(area, &lv_font_montserrat_20, COLOR_WHITE);
  lv_obj_set_pos(key_text.label, 16, 100);
  knob_text.label = MakeLabel(area, &lv_font_montserrat_20, COLOR_WHITE);
  lv_obj_set_pos(knob_text.label, 16, 130);
  result_text.label = MakeLabel(area, &lv_font_montserrat_20, COLOR_GREEN);
  lv_obj_set_pos(result_text.label, 16, 160);
  if(bench)
  {
    // Right half; Select/Cancel over the frame's soft buttons
    menu.Create(area, SCREEN_W / 2, 0, SCREEN_W / 2, AREA_H, Frame::GetInstance().GetScreen());
    menu.SetCount(BENCH_CNT);
    for(int32_t i = 0; i < BENCH_CNT; i++)
    {
      (void)menu.CreateString(i, BENCH_ROWS[i]);
    }
    menu.SetCallback(this, OnMenu, nullptr);
  }
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Setup   *******************************************************
// *****************************************************************************
Result PlaceholderPage::Setup(void)
{
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
Result PlaceholderPage::Show(void)
{
  Input::GetInstance().AddKnobHandler(this);
  if(bench) menu.Show();
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
Result PlaceholderPage::Hide(void)
{
  if(bench) menu.Hide();
  Input::GetInstance().DeleteKnobHandler(this);
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: TimerExpired   ************************************************
// *****************************************************************************
Result PlaceholderPage::TimerExpired(uint32_t interval)
{
  (void)interval;
  Frame& f = Frame::GetInstance();
  f.UpdateLeftButtonText();
  f.UpdateRightButtonText();
  char buf[64];
  (void)snprintf(buf, sizeof(buf), "Last button: %s", Input::GetInstance().GetLastKey());
  SetText(key_text, buf);
  (void)snprintf(buf, sizeof(buf), "Knob: %ld", (long)knob_total);
  SetText(knob_text, buf);
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: ProcessCallback   *********************************************
// *****************************************************************************
Result PlaceholderPage::ProcessCallback(const void* ptr)
{
  (void)ptr;
  // The frame's defaults for its soft buttons
  return Result::ERR_UNHANDLED_REQUEST;
}

// *****************************************************************************
// ***   Private: OnMenu   *****************************************************
// *****************************************************************************
void PlaceholderPage::OnMenu(void* param, int32_t pos)
{
  PlaceholderPage* ths = static_cast<PlaceholderPage*>(param);
  Frame& f = Frame::GetInstance();
  if(ths != nullptr)
  {
    if(pos == 0)
    {
      f.GetMsgBox().Setup("MESSAGE BOX", "Continue: Face Left (P1)\nCancel: Face Right (P2)\nor touch");
      f.GetMsgBox().SetCallback(OnBox, ths);
      f.GetMsgBox().Show();
    }
    else if(pos == 1)
    {
      f.GetValueBox().Setup("VALUE BOX", "mm", 12345, -100000, 100000, 3u);
      f.GetValueBox().SetCallback(OnBox, ths);
      f.GetValueBox().Show();
    }
    else if(pos == 2)
    {
      f.GetValueBox().Setup("LIST BOX", LIST_ITEMS, 3, 0);
      f.GetValueBox().SetCallback(OnBox, ths);
      f.GetValueBox().Show();
    }
    else if((pos >= 3) && (pos <= 5))
    {
      lv_obj_t* target = ths->bench_scr[pos - 3];
      if(target != nullptr) lv_screen_load(target);
    }
    else
    {
      ; // Do nothing - MISRA rule
    }
  }
}

// *****************************************************************************
// ***   Private: OnBox   ******************************************************
// *****************************************************************************
void PlaceholderPage::OnBox(void* param, const void* ptr)
{
  PlaceholderPage* ths = static_cast<PlaceholderPage*>(param);
  Frame& f = Frame::GetInstance();
  if(ths != nullptr)
  {
    char buf[64];
    if(ptr == &f.GetMsgBox())
    {
      (void)snprintf(buf, sizeof(buf), "Message box: %s",
                     (f.GetMsgBox().GetResult() == Result::RESULT_OK) ? "Continue" : "Cancel");
    }
    else
    {
      (void)snprintf(buf, sizeof(buf), "Value box: %s, value %ld", f.GetValueBox().GetResult() ? "Ok" : "Cancel",
                     (long)f.GetValueBox().GetValue());
    }
    SetText(ths->result_text, buf);
  }
}
