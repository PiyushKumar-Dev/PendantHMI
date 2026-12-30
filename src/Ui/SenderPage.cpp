//******************************************************************************
//  @file SenderPage.cpp
//
//  @details The GCODE SENDER page: SmartPendant's ProgramSender on the 7"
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
#include "Ui/SenderPage.h"
#include "Ui/Frame.h"
#include "Board/SdCard.h"
#include "Port/MachineLink.h"
#include <SD.h>
#include <esp_heap_caps.h>
#include <new>
#include <stdio.h>
#include <string.h>

using namespace UiKit;

// The 3.5" COLOR_DARKBLUE(0, 0, 64): border of an override window that
// isn't active
static constexpr uint32_t COLOR_DARKBLUE = 0x000040u;

// Layout in the page area(800 x AREA_H): the program, the override and
// coolant row, the positions
static constexpr int32_t CTRL_H = 48;
static constexpr int32_t AXIS_H = 40;
static constexpr int32_t TEXT_H = AREA_H - CTRL_H - AXIS_H - 2 * BORDER_W;
static constexpr int32_t CTRL_Y = TEXT_H + BORDER_W;
static constexpr int32_t AXIS_Y = CTRL_Y + CTRL_H + BORDER_W;
static constexpr int32_t OVR_W = 232;
static constexpr int32_t SPEED_X = BORDER_W + OVR_W + BORDER_W;
static constexpr int32_t FLOOD_X = SPEED_X + OVR_W + BORDER_W;
static constexpr int32_t MIST_X = FLOOD_X + CTRL_H + BORDER_W;
static constexpr int32_t MEM_X = MIST_X + CTRL_H + BORDER_W * 3;

std::atomic<bool> SenderPage::running(false);

// *****************************************************************************
// ***   Global: MakeWindow - a DataWindow: black, border   ******************
// *****************************************************************************
static void MakeWindow(SoftButton& b, lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, const char* name)
{
  b.Create(parent, x, y, w, h, "", &lv_font_montserrat_28);
  b.SetColor(COLOR_BLACK);
  lv_obj_set_style_border_width(b.GetObj(), BORDER_W, 0);
  lv_obj_set_style_border_opa(b.GetObj(), LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(b.GetObj(), lv_color_hex(COLOR_DARKBLUE), 0);
  lv_obj_align(lv_obj_get_child(b.GetObj(), 0), LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_t* label = MakeLabel(b.GetObj(), &lv_font_montserrat_14, COLOR_WHITE);
  lv_label_set_text(label, name);
  lv_obj_align(label, LV_ALIGN_TOP_LEFT, 0, -4);
}

// *****************************************************************************
// ***   Public: Constructor   *************************************************
// *****************************************************************************
SenderPage::SenderPage() : stream(GrblComm::GetInstance(), lines, send_file, disp_file, *this) {}

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
Result SenderPage::Create(lv_obj_t* area)
{
  Frame& f = Frame::GetInstance();

  view.Create(area, 0, 0, SCREEN_W, TEXT_H, lines);

  // Open dialog over the program; its Select and Cancel over the soft buttons
  menu.Create(area, 0, 0, SCREEN_W, AREA_H, f.GetScreen());
  menu.SetCallback(this, OnMenuOk, OnMenuCancel);

  // Overrides
  MakeWindow(feed_dw, area, BORDER_W, CTRL_Y, OVR_W, CTRL_H, "FEED");
  feed_dw.SetCallback(OnButton, this);
  MakeWindow(speed_dw, area, SPEED_X, CTRL_Y, OVR_W, CTRL_H, "SPEED");
  speed_dw.SetCallback(OnButton, this);
  // Coolant
  flood_btn.Create(area, FLOOD_X, CTRL_Y, CTRL_H, CTRL_H, "F", &lv_font_montserrat_28);
  flood_btn.SetCallback(OnButton, this);
  flood_btn.Disable();
  mist_btn.Create(area, MIST_X, CTRL_Y, CTRL_H, CTRL_H, "M", &lv_font_montserrat_28);
  mist_btn.SetCallback(OnButton, this);
  mist_btn.Disable();
  // Free memory
  mem_info.label = MakeLabel(area, &lv_font_montserrat_14, COLOR_WHITE);
  lv_obj_set_pos(mem_info.label, MEM_X, CTRL_Y + (CTRL_H - lv_font_get_line_height(&lv_font_montserrat_14)) / 2);

  // Positions
  int32_t aw = (SCREEN_W - BORDER_W * (int32_t)(AXIS_ROWS + 1u)) / (int32_t)AXIS_ROWS;
  for(uint32_t i = 0u; i < AXIS_ROWS; i++)
  {
    axis_box[i] = MakeBox(area, BORDER_W + (aw + BORDER_W) * (int32_t)i, AXIS_Y, aw, AXIS_H, COLOR_BLACK);
    lv_obj_set_style_border_width(axis_box[i], BORDER_W / 2, 0);
    lv_obj_set_style_border_color(axis_box[i], lv_color_hex(COLOR_GREY), 0);
    lv_obj_set_style_pad_hor(axis_box[i], BORDER_W, 0);
    axis_name[i].label = MakeLabel(axis_box[i], &lv_font_montserrat_14, COLOR_WHITE);
    lv_obj_align(axis_name[i].label, LV_ALIGN_TOP_LEFT, 0, 2);
    axis_val[i].label = MakeLabel(axis_box[i], &lv_font_montserrat_20, COLOR_WHITE);
    lv_obj_align(axis_val[i].label, LV_ALIGN_RIGHT_MID, 0, 0);
  }
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Setup   *******************************************************
// *****************************************************************************
Result SenderPage::Setup(void)
{
  axis_rows = GrblComm::GetInstance().GetLimitedNumberOfAxis(AXIS_ROWS);
  for(uint32_t i = 0u; i < AXIS_ROWS; i++)
  {
    SetText(axis_name[i], (i < axis_rows) ? GrblComm::GetInstance().GetAxisName((uint8_t)i) : "");
    SetShown(axis_box[i], i < axis_rows);
  }
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
Result SenderPage::Show(void)
{
  Frame& f = Frame::GetInstance();

  // Before the menu: the menu takes the knob while shown
  Input::GetInstance().AddKnobHandler(this);

  // A program in memory(loaded or generated) into the text box
  stream.Show();
  view.Show();

  // Three soft buttons: Run, Open, Stop
  f.InitSoftButtons(true);
  f.GetLeftButton().SetString("Run");
  f.GetMiddleButton().SetString("Open");
  f.GetMiddleButton().Show();
  f.GetRightButton().SetString("Stop");

  SetOverrides(false, false, false);
  flood_btn.Disable();
  mist_btn.Disable();
  shown = true;
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
Result SenderPage::Hide(void)
{
  Frame& f = Frame::GetInstance();
  // Streaming stops: Show() starts from the first line, and a program must
  // never restart without a Run press. A streamed file is closed.
  stream.Hide();
  running.store(false);
  Input::GetInstance().DeleteKnobHandler(this);
  menu.Hide();
  view.Hide();
  f.GetMiddleButton().Hide();
  f.InitSoftButtons(false);
  // Only this page disables them: Run(the other pages' Run/Hold) and the
  // page change
  f.GetLeftButton().Enable();
  f.EnableScreenChange();
  shown = false;
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: TimerExpired   ************************************************
// *****************************************************************************
Result SenderPage::TimerExpired(uint32_t interval)
{
  (void)interval;
  GrblComm& gc = GrblComm::GetInstance();
  Frame& f = Frame::GetInstance();
  bool grbl = MachineLink::IsGrblStarted();

  f.UpdateLeftButtonText();
  f.UpdateRightButtonText();

  // Overrides and coolant
  char buf[32];
  (void)snprintf(buf, sizeof(buf), "%ld%%", (long)(grbl ? gc.GetFeedOverride() : 0));
  feed_dw.SetString(buf);
  (void)snprintf(buf, sizeof(buf), "%ld%%", (long)(grbl ? gc.GetSpeedOverride() : 0));
  speed_dw.SetString(buf);
  lv_obj_set_style_text_color(lv_obj_get_child(flood_btn.GetObj(), 0),
                              lv_color_hex((grbl && gc.GetCoolantFlood()) ? COLOR_GREEN : COLOR_WHITE), 0);
  lv_obj_set_style_text_color(lv_obj_get_child(mist_btn.GetObj(), 0),
                              lv_color_hex((grbl && gc.GetCoolantMist()) ? COLOR_GREEN : COLOR_WHITE), 0);

  // Positions
  for(uint32_t i = 0u; i < axis_rows; i++)
  {
    char num[24];
    FormatFixed(num, sizeof(num), gc.GetAxisPosition((uint8_t)i), gc.GetReportUnitsPrecision((uint8_t)i));
    (void)snprintf(buf, sizeof(buf), "%s %s", num, gc.GetReportUnits((uint8_t)i));
    SetText(axis_val[i], buf);
  }

  // Streaming: nothing before the link runs
  bool idle = grbl ? stream.Tick() : !stream.IsRunning();
  running.store(stream.IsRunning());
  if(idle)
  {
    // Run only from the first line of a program, controller's status OK
    if(grbl && stream.CanRun()) f.GetLeftButton().Enable();
    else f.GetLeftButton().Disable();
    // Overrides and coolant only while a program runs
    if(overrides_active) SetOverrides(false, false, false);
    flood_btn.Disable();
    mist_btn.Disable();
    f.GetMiddleButton().Enable();
    f.EnableScreenChange();
  }

  (void)snprintf(buf, sizeof(buf), "Available memory: %lub", (unsigned long)LargestFreeBlock());
  SetText(mem_info, buf);
  view.Update();
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: ProcessCallback   *********************************************
// *****************************************************************************
Result SenderPage::ProcessCallback(const void* ptr)
{
  Result result = Result::RESULT_OK;
  GrblComm& gc = GrblComm::GetInstance();
  Frame& f = Frame::GetInstance();
  bool grbl = MachineLink::IsGrblStarted();

  // Run. A physical button(or the panel's Cycle Start) comes here even if
  // the button is disabled: Start() checks everything again.
  if(ptr == &f.GetLeftButton())
  {
    // Set first: the panel doesn't send a line once the program may start
    running.store(true);
    bool started = grbl && stream.Start();
    running.store(stream.IsRunning());
    if(started)
    {
      // Overrides with the knob, feed first; coolant
      SetOverrides(true, true, false);
      flood_btn.Enable();
      mist_btn.Enable();
      // No Open and no other page while a program runs
      f.GetMiddleButton().Disable();
      f.DisableScreenChange();
    }
    else
    {
      // The frame's Run/Hold
      result = Result::ERR_UNHANDLED_REQUEST;
    }
  }
  else if(ptr == &f.GetRightButton())
  {
    stream.Stop();
    running.store(false);
    // The frame's Stop/Reset/Unlock
    result = Result::ERR_UNHANDLED_REQUEST;
  }
  else if((ptr == &f.GetMiddleButton()) && f.GetMiddleButton().IsActive() && !stream.IsRunning())
  {
    OpenList();
  }
  else if((ptr == &feed_dw) && overrides_active)
  {
    SetOverrides(true, true, false);
  }
  else if((ptr == &speed_dw) && overrides_active)
  {
    SetOverrides(true, false, true);
  }
  else if((ptr == &flood_btn) && grbl)
  {
    (void)gc.CoolantFloodToggle();
  }
  else if((ptr == &mist_btn) && grbl)
  {
    (void)gc.CoolantMistToggle();
  }
  else
  {
    ; // Do nothing - MISRA rule
  }
  return result;
}

// *****************************************************************************
// ***   Public: OnKnob   ******************************************************
// *****************************************************************************
void SenderPage::OnKnob(int32_t clicks)
{
  stream.OnKnob(clicks, feed_selected, speed_selected);
}

// *****************************************************************************
// ***   Public: ShowMessage   *************************************************
// *****************************************************************************
void SenderPage::ShowMessage(const char* title, const char* text)
{
  MsgBox& box = Frame::GetInstance().GetMsgBox();
  box.SetCallback(nullptr, nullptr);
  box.Setup(title, text);
  box.Show();
}

// *****************************************************************************
// ***   Public: ShowBusy   ****************************************************
// *****************************************************************************
void SenderPage::ShowBusy(bool on)
{
  MsgBox& box = Frame::GetInstance().GetMsgBox();
  if(on)
  {
    box.SetCallback(nullptr, nullptr);
    box.Setup("CHECKING PROGRAM", "If program contains lines\nlonger than 80 characters\nit can't be loaded");
    box.SetModal(true);
    box.Show();
    // Drawn before the check: it takes a while for a big file
    lv_refr_now(nullptr);
  }
  else
  {
    box.Hide();
  }
}

// *****************************************************************************
// ***   Public: Allocate   ****************************************************
// *****************************************************************************
char* SenderPage::Allocate(uint32_t size)
{
  // A bigger program is streamed
  return (size <= IN_MEMORY_MAX) ? new(std::nothrow) char[size] : nullptr;
}

// *****************************************************************************
// ***   Public: Free   ********************************************************
// *****************************************************************************
void SenderPage::Free(char* p)
{
  delete[] p;
}

// *****************************************************************************
// ***   Public: LargestFreeBlock   ********************************************
// *****************************************************************************
uint32_t SenderPage::LargestFreeBlock(void)
{
  // PSRAM included; not more than a program kept in memory
  uint32_t largest = (uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  return (largest > IN_MEMORY_MAX) ? IN_MEMORY_MAX : largest;
}

// *****************************************************************************
// ***   Private: SetOverrides   ***********************************************
// *****************************************************************************
void SenderPage::SetOverrides(bool active, bool feed, bool speed)
{
  overrides_active = active;
  feed_selected = active && feed;
  speed_selected = active && speed;
  uint32_t base = active ? COLOR_RED : COLOR_DARKBLUE;
  lv_obj_set_style_border_color(feed_dw.GetObj(), lv_color_hex(feed_selected ? COLOR_GREEN : base), 0);
  lv_obj_set_style_border_color(speed_dw.GetObj(), lv_color_hex(speed_selected ? COLOR_GREEN : base), 0);
}

// *****************************************************************************
// ***   Private: OpenList   ***************************************************
// *****************************************************************************
void SenderPage::OpenList(void)
{
  Frame& f = Frame::GetInstance();
  // Text and files released: the memory shown is what a program can take
  stream.PrepareOpen();

  uint32_t idx = 0u;
  // The card may have been changed
  if(SdCard::Mount())
  {
    File dir = SD.open("/");
    if(dir && dir.isDirectory())
    {
      File file = dir.openNextFile();
      while(file)
      {
        // Only program files. The same filter finds the file by its index
        // in the folder when it is selected(FindFile()).
        if(ProgramStream::IsProgramFile(file.name(), file.isDirectory()))
        {
          ProgramStream::FormatMenuItem(menu_text[idx], sizeof(menu_text[idx]), file.name(), (uint32_t)file.size());
          char size_str[16];
          (void)snprintf(size_str, sizeof(size_str), "%lub", (unsigned long)file.size());
          (void)menu.CreateString((int32_t)idx, file.name(), size_str);
          idx++;
          // Menu full: the last row says so, otherwise the rest of the files
          // would be missing without any indication
          if(idx == MENU_CNT)
          {
            (void)snprintf(menu_text[idx - 1u], sizeof(menu_text[idx - 1u]), "-- Too many files! --");
            (void)menu.CreateString((int32_t)(idx - 1u), menu_text[idx - 1u], "");
            file.close();
            break;
          }
        }
        file.close();
        file = dir.openNextFile();
      }
    }
    if(dir) dir.close();
  }
  for(uint32_t i = idx; i < MENU_CNT; i++)
  {
    menu_text[i][0] = '\0';
  }

  // The list in place of the program and its buttons
  view.Hide();
  f.GetMiddleButton().Hide();
  menu.SetCount((int32_t)idx);
  menu.Show();
}

// *****************************************************************************
// ***   Private: CloseList   **************************************************
// *****************************************************************************
void SenderPage::CloseList(void)
{
  Frame& f = Frame::GetInstance();
  menu.Hide();
  view.Show();
  f.GetMiddleButton().Show();
}

// *****************************************************************************
// ***   Private: FindFile   ***************************************************
// *****************************************************************************
bool SenderPage::FindFile(int32_t pos, char* name, uint32_t size)
{
  bool found = false;
  if((pos >= 0) && ((uint32_t)pos < MENU_CNT) && SdCard::IsMounted())
  {
    File dir = SD.open("/");
    if(dir && dir.isDirectory())
    {
      int32_t file_idx = 0;
      File file = dir.openNextFile();
      while(file && !found)
      {
        if(ProgramStream::IsProgramFile(file.name(), file.isDirectory()))
        {
          if(file_idx == pos)
          {
            // The same file as in the list: the card may have changed
            char check[ProgramStream::MENU_ITEM_LEN + 1u];
            ProgramStream::FormatMenuItem(check, sizeof(check), file.name(), (uint32_t)file.size());
            found = (strcmp(check, menu_text[pos]) == 0) && (strlen(file.name()) < size);
            if(found) (void)snprintf(name, size, "%s", file.name());
            file.close();
            break;
          }
          file_idx++;
        }
        file.close();
        file = dir.openNextFile();
      }
    }
    if(dir) dir.close();
  }
  return found;
}

// *****************************************************************************
// ***   Private: OnButton   ***************************************************
// *****************************************************************************
void SenderPage::OnButton(void* param, const void* ptr)
{
  SenderPage* ths = static_cast<SenderPage*>(param);
  if((ths != nullptr) && ths->shown) (void)ths->ProcessCallback(ptr);
}

// *****************************************************************************
// ***   Private: OnMenuOk   ***************************************************
// *****************************************************************************
void SenderPage::OnMenuOk(void* param, int32_t pos)
{
  SenderPage* ths = static_cast<SenderPage*>(param);
  if(ths != nullptr)
  {
    char name[96];
    bool found = ths->FindFile(pos, name, sizeof(name));
    ths->menu.Hide();
    // Not found: "; Error open file!"
    ths->stream.Load(found ? name : nullptr);
    ths->CloseList();
  }
}

// *****************************************************************************
// ***   Private: OnMenuCancel   ***********************************************
// *****************************************************************************
void SenderPage::OnMenuCancel(void* param, int32_t pos)
{
  (void)pos;
  SenderPage* ths = static_cast<SenderPage*>(param);
  if(ths != nullptr)
  {
    ths->stream.LoadCancelled();
    ths->CloseList();
  }
}
