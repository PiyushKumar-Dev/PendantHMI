//******************************************************************************
//  @file Frame.cpp
//
//  @details The operator UI frame: the 3.5" pendant's Application on the 7"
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
#include "Ui/Frame.h"
#include "Port/MachineLink.h"
#include "Port/PanelTask.h"
#include "Port/PendantLogic.h"
#include <atomic>
#include <stdio.h>
#include <string.h>

using namespace UiKit;

// Commands from the frame to the controller(header comment): on since phase 1
static constexpr bool MACHINE_COMMANDS = true;
// The panel's Cycle Start, from the panel task(RequestCycleStart())
static std::atomic<bool> cycle_start_request(false);

// Status box layout
static constexpr int32_t MPG_W = 128;
static constexpr int32_t STATUS_W = SCREEN_W - MPG_W - BORDER_W;
static constexpr int32_t TEXT_X = 176;

// *****************************************************************************
// ***   Public: Get Instance   ************************************************
// *****************************************************************************
Frame& Frame::GetInstance(void)
{
  static Frame frame;
  return frame;
}

// *****************************************************************************
// ***   Public: AddPage   *****************************************************
// *****************************************************************************
void Frame::AddPage(IPage* p, uint32_t modes, bool settings)
{
  if((p != nullptr) && (page_cnt < MAX_PAGES) && (scr == nullptr))
  {
    page[page_cnt] = p;
    page_modes[page_cnt] = modes;
    if(settings) settings_page = page_cnt;
    page_cnt++;
  }
}

// *****************************************************************************
// ***   Private: Header::Create   *********************************************
// *****************************************************************************
void Frame::Header::Create(lv_obj_t* parent)
{
  static constexpr int32_t SIDE_W = 120;
  btn_left.Create(parent, 0, 0, SIDE_W, HEADER_H, LV_SYMBOL_LEFT, &lv_font_montserrat_28);
  caption.Create(parent, SIDE_W + BORDER_W, 0, SCREEN_W - 2 * (SIDE_W + BORDER_W), HEADER_H, "",
                 &lv_font_montserrat_28);
  btn_right.Create(parent, SCREEN_W - SIDE_W, 0, SIDE_W, HEADER_H, LV_SYMBOL_RIGHT, &lv_font_montserrat_28);
  Frame& f = Frame::GetInstance();
  btn_left.SetCallback(OnButton, &f);
  caption.SetCallback(OnButton, &f);
  btn_right.SetCallback(OnButton, &f);
}

// *****************************************************************************
// ***   Private: Header::SetCaption   *****************************************
// *****************************************************************************
void Frame::Header::SetCaption(const char* text)
{
  caption.SetString(text);
}

// *****************************************************************************
// ***   Private: Header::Enable   *********************************************
// *****************************************************************************
void Frame::Header::Enable(bool en)
{
  enabled = en;
  if(en)
  {
    btn_left.Enable();
    btn_right.Enable();
    caption.Enable();
  }
  else
  {
    btn_left.Disable();
    btn_right.Disable();
    caption.Disable();
  }
}

// *****************************************************************************
// ***   Private: Header::Show   ***********************************************
// *****************************************************************************
void Frame::Header::Show(void)
{
  btn_left.Show();
  caption.Show();
  btn_right.Show();
  Input::GetInstance().AddKeyHandler(this, Keys::KM_LEFT_UP | Keys::KM_RIGHT_UP);
}

// *****************************************************************************
// ***   Private: Header::OnKey   **********************************************
// *****************************************************************************
void Frame::Header::OnKey(const Keys::Event& e)
{
  SoftButton* b = nullptr;
  if(e.key == Keys::KEY_LEFT_UP) b = &btn_left;
  else if(e.key == Keys::KEY_RIGHT_UP) b = &btn_right;
  else
  {
    ; // Do nothing - MISRA rule
  }
  // Not while the header is disabled
  if((b != nullptr) && enabled)
  {
    b->SetPressed(e.state);
    if(IsRelease(e)) Frame::GetInstance().ProcessCallback(b);
  }
}

// *****************************************************************************
// ***   Public: Create   ******************************************************
// *****************************************************************************
void Frame::Create(void)
{
  scr = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(scr, lv_color_hex(COLOR_BG), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // Status box: state, panel(top line), status(bottom line), pins
  status_box = MakeBox(scr, 0, STATUS_Y, STATUS_W, STATUS_H, COLOR_GREY);
  state_str.label = MakeLabel(status_box, &lv_font_montserrat_28, COLOR_WHITE);
  lv_obj_align(state_str.label, LV_ALIGN_LEFT_MID, 8, 0);
  panel_color = COLOR_YELLOW;
  panel_str.label = MakeLabel(status_box, &lv_font_montserrat_14, panel_color);
  lv_obj_set_pos(panel_str.label, TEXT_X, 3);
  status_str.label = MakeLabel(status_box, &lv_font_montserrat_20, COLOR_WHITE);
  lv_obj_set_pos(status_str.label, TEXT_X, 22);
  pins_str.label = MakeLabel(status_box, &lv_font_montserrat_14, COLOR_RED);
  lv_obj_align(pins_str.label, LV_ALIGN_TOP_RIGHT, -8, 3);
  // MPG button(USR)
  mpg_btn.Create(scr, SCREEN_W - MPG_W, STATUS_Y, MPG_W, STATUS_H, "MPG", &lv_font_montserrat_28);
  mpg_btn.SetCallback(OnButton, this);
  mpg_btn.SetPressed(false);
  mpg_btn.Show();
  mpg_color = 0u;

  // Soft buttons(Face Left/Right)
  int32_t bw = SCREEN_W / 2 - BORDER_W;
  left_btn.Create(scr, 0, SOFT_BTN_Y, bw, SOFT_BTN_H, "", &lv_font_montserrat_20);
  left_btn.SetCallback(OnButton, this);
  left_btn.Show();
  right_btn.Create(scr, SCREEN_W - bw, SOFT_BTN_Y, bw, SOFT_BTN_H, "", &lv_font_montserrat_20);
  right_btn.SetCallback(OnButton, this);
  right_btn.Show();
  middle_btn.Create(scr, bw + BORDER_W, SOFT_BTN_Y, bw, SOFT_BTN_H, "",
                    &lv_font_montserrat_20);
  middle_btn.SetCallback(OnButton, this);
  InitSoftButtons(false);

  // The frame's buttons: registered first, so everything shown later is
  // before it(Application::Setup())
  Input::GetInstance().AddKeyHandler(this, Keys::KM_USR | Keys::KM_LEFT | Keys::KM_RIGHT);

  header.Create(scr);
  header.Show();

  // Pages: each in its own area, made once
  for(uint32_t i = 0u; i < page_cnt; i++)
  {
    page_area[i] = lv_obj_create(scr);
    lv_obj_set_pos(page_area[i], 0, AREA_Y);
    lv_obj_set_size(page_area[i], SCREEN_W, AREA_H);
    lv_obj_set_style_bg_opa(page_area[i], LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(page_area[i], 0, 0);
    lv_obj_set_style_radius(page_area[i], 0, 0);
    lv_obj_set_style_pad_all(page_area[i], 0, 0);
    lv_obj_remove_flag(page_area[i], LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(page_area[i], LV_OBJ_FLAG_HIDDEN);
    (void)page[i]->Create(page_area[i]);
  }

  // Page list over everything, opened from the header name
  page_list = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(page_list, 0, 0);
  lv_obj_set_size(page_list, SCREEN_W, SCREEN_H);
  lv_obj_set_style_bg_color(page_list, lv_color_hex(COLOR_BLACK), 0);
  lv_obj_set_style_bg_opa(page_list, LV_OPA_70, 0);
  lv_obj_set_style_border_width(page_list, 0, 0);
  lv_obj_set_style_radius(page_list, 0, 0);
  lv_obj_set_style_pad_all(page_list, 0, 0);
  lv_obj_remove_flag(page_list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(page_list, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(page_list, OnListShadow, LV_EVENT_CLICKED, this);
  lv_obj_add_flag(page_list, LV_OBJ_FLAG_HIDDEN);
  for(uint32_t i = 0u; i < MAX_PAGES; i++)
  {
    // Three columns
    int32_t w = (SCREEN_W - 4 * 16) / 3;
    int32_t x = 16 + (int32_t)(i % 3u) * (w + 16);
    int32_t y = 16 + (int32_t)(i / 3u) * (72 + 16);
    page_btn[i].Create(page_list, x, y, w, 72, "", &lv_font_montserrat_20);
    page_btn[i].SetCallback(OnButton, this);
  }

  msg_box.Create();
  value_box.Create();

  InitHeader();
  for(uint32_t i = 0u; i < page_cnt; i++)
  {
    (void)page[i]->Setup();
  }

  // First page, or Settings after an NVM error
  Result nvm_result = MachineLink::GetNvmResult();
  uint32_t first = 0u;
  if(nvm_result.IsBad())
  {
    for(uint32_t i = 0u; i < shown_cnt; i++)
    {
      if(shown_idx[i] == settings_page) first = i;
    }
  }
  scr_idx = (shown_cnt > 0u) ? first : 0u;
  ChangeScreen(scr_idx);

  // The message box AFTER the page: it must be before the page's handlers
  if(nvm_result.IsBad())
  {
    if(nvm_result == Result::ERR_INVALID_DATA)
    {
      msg_box.Setup("NVM ERROR", "Some parameters set\nto default state\n\nPlease check parameters\nbefore use!");
    }
    else
    {
      msg_box.Setup("NVM ERROR", "Data read error\nplease restart the device.");
    }
    msg_box.Show();
  }
}

// *****************************************************************************
// ***   Private: InitHeader   *************************************************
// *****************************************************************************
void Frame::InitHeader(void)
{
  // Mode of operation: known once the controller reported it
  uint32_t mode = PM_UNKNOWN;
  if(MachineLink::IsGrblStarted())
  {
    uint8_t m = GrblComm::GetInstance().GetModeOfOperation();
    if(m == GrblComm::MODE_OF_OPERATION_MILL) mode = PM_MILL;
    else if(m == GrblComm::MODE_OF_OPERATION_LASER) mode = PM_LASER;
    else if(m == GrblComm::MODE_OF_OPERATION_LATHE) mode = PM_LATHE;
    else
    {
      ; // Do nothing - MISRA rule
    }
  }
  shown_cnt = 0u;
  for(uint32_t i = 0u; i < page_cnt; i++)
  {
    if((page_modes[i] & mode) != 0u)
    {
      shown_idx[shown_cnt] = (uint8_t)i;
      shown_cnt++;
    }
  }
  for(uint32_t i = 0u; i < MAX_PAGES; i++)
  {
    if(i < shown_cnt)
    {
      page_btn[i].SetString(page[shown_idx[i]]->GetName());
      page_btn[i].Show();
    }
    else
    {
      page_btn[i].Hide();
    }
  }
}

// *****************************************************************************
// ***   Private: CurrentPage   ************************************************
// *****************************************************************************
IPage* Frame::CurrentPage(void) const
{
  return (scr_idx < shown_cnt) ? page[shown_idx[scr_idx]] : nullptr;
}

// *****************************************************************************
// ***   Private: ChangeScreen   ***********************************************
// *****************************************************************************
void Frame::ChangeScreen(uint32_t idx)
{
  if(idx < shown_cnt)
  {
    // Old page's Hide() before the new page's Show()
    for(uint32_t i = 0u; i < page_cnt; i++)
    {
      if(!lv_obj_has_flag(page_area[i], LV_OBJ_FLAG_HIDDEN))
      {
        (void)page[i]->Hide();
        lv_obj_add_flag(page_area[i], LV_OBJ_FLAG_HIDDEN);
      }
    }
    scr_idx = idx;
    uint32_t p = shown_idx[scr_idx];
    header.SetCaption(page[p]->GetName());
    lv_obj_remove_flag(page_area[p], LV_OBJ_FLAG_HIDDEN);
    (void)page[p]->Show();
  }
}

// *****************************************************************************
// ***   Private: OpenPageList   ***********************************************
// *****************************************************************************
void Frame::OpenPageList(void)
{
  for(uint32_t i = 0u; i < shown_cnt; i++)
  {
    page_btn[i].SetPressed(i == scr_idx);
  }
  UiKit::SetShown(page_list, true);
}

// *****************************************************************************
// ***   Private: ClosePageList   **********************************************
// *****************************************************************************
void Frame::ClosePageList(void)
{
  UiKit::SetShown(page_list, false);
}

// *****************************************************************************
// ***   Private: OnListShadow   ***********************************************
// *****************************************************************************
void Frame::OnListShadow(lv_event_t* e)
{
  Frame* ths = static_cast<Frame*>(lv_event_get_user_data(e));
  // Only a tap on the shadow itself, not on a page button
  if((ths != nullptr) && (lv_event_get_target(e) == ths->page_list)) ths->ClosePageList();
}

// *****************************************************************************
// ***   Private: OnButton   ***************************************************
// *****************************************************************************
void Frame::OnButton(void* param, const void* ptr)
{
  Frame* ths = static_cast<Frame*>(param);
  if(ths != nullptr) ths->ProcessCallback(ptr);
}

// *****************************************************************************
// ***   Public: EnableScreenChange   ******************************************
// *****************************************************************************
void Frame::EnableScreenChange(void)
{
  header.Enable(true);
  mpg_btn.Enable();
}

// *****************************************************************************
// ***   Public: DisableScreenChange   *****************************************
// *****************************************************************************
void Frame::DisableScreenChange(void)
{
  header.Enable(false);
  mpg_btn.Disable();
  ClosePageList();
}

// *****************************************************************************
// ***   Public: ProcessCallback   *********************************************
// *****************************************************************************
void Frame::ProcessCallback(const void* ptr)
{
  Result result = Result::RESULT_OK;
  bool grbl = MachineLink::IsGrblStarted();
  GrblComm& gc = GrblComm::GetInstance();

  // MPG button, if enabled
  if((ptr == &mpg_btn) && mpg_btn.IsActive())
  {
    if(MACHINE_COMMANDS && grbl)
    {
      if(gc.GetMpgModeRequest()) gc.ReleaseControl();
      else gc.GainControl();
    }
  }
  // Header: previous, next(no wrap), the page list
  else if((ptr == &header.btn_left) || (ptr == &header.btn_right) || (ptr == &header.caption))
  {
    if(header.IsEnabled())
    {
      if((ptr == &header.btn_left) && (scr_idx > 0u)) ChangeScreen(scr_idx - 1u);
      else if((ptr == &header.btn_right) && (scr_idx + 1u < shown_cnt)) ChangeScreen(scr_idx + 1u);
      else if(ptr == &header.caption) OpenPageList();
      else
      {
        ; // Do nothing - MISRA rule
      }
    }
  }
  else
  {
    // A page in the list
    bool list_btn = false;
    for(uint32_t i = 0u; i < shown_cnt; i++)
    {
      if(ptr == &page_btn[i])
      {
        list_btn = true;
        ClosePageList();
        if(header.IsEnabled() && (i != scr_idx)) ChangeScreen(i);
      }
    }
    // Everything else is the page's
    if(!list_btn)
    {
      IPage* p = CurrentPage();
      result = (p != nullptr) ? p->ProcessCallback(ptr) : Result(Result::ERR_UNHANDLED_REQUEST);
    }
  }

  // Not handled by the page: the 3.5" defaults
  if((result == Result::ERR_UNHANDLED_REQUEST) && MACHINE_COMMANDS && grbl)
  {
    if(ptr == &left_btn)
    {
      if(gc.GetState() != GrblComm::RUN) (void)gc.Run();
      else (void)gc.Hold();
    }
    else if(ptr == &right_btn)
    {
      if(gc.GetState() == GrblComm::ALARM)
      {
        if(gc.GetStatusCode() == GrblComm::Status_NotAllowedCriticalEvent) (void)gc.Reset();
        else (void)gc.Unlock();
      }
      else if((gc.GetState() == GrblComm::UNKNOWN) || (gc.GetState() == GrblComm::HOME))
      {
        (void)gc.Reset();
      }
      else
      {
        (void)gc.Stop();
      }
    }
    else
    {
      ; // Do nothing - MISRA rule
    }
  }
}

// *****************************************************************************
// ***   Public: OnKey   *******************************************************
// *****************************************************************************
void Frame::OnKey(const Keys::Event& e)
{
  SoftButton* b = nullptr;
  if(e.key == Keys::KEY_LEFT) b = &left_btn;
  else if(e.key == Keys::KEY_RIGHT) b = &right_btn;
  else
  {
    ; // Do nothing - MISRA rule
  }
  // Only a button on the screen and active
  if((b != nullptr) && b->IsShow() && b->IsActive())
  {
    b->SetPressed(e.state);
    if(IsRelease(e)) b->SendCallback();
  }
  // MPG button acts on the press
  if((e.key == Keys::KEY_USR) && e.state && (!e.cancel))
  {
    ProcessCallback(&mpg_btn);
  }
}

// *****************************************************************************
// ***   Public: UpdateLeftButtonText   ****************************************
// *****************************************************************************
void Frame::UpdateLeftButtonText(void)
{
  left_btn.SetString((GrblComm::GetInstance().GetState() == GrblComm::RUN) ? "Hold" : "Run");
}

// *****************************************************************************
// ***   Public: UpdateLeftButtonIdleText   ************************************
// *****************************************************************************
void Frame::UpdateLeftButtonIdleText(const char* str)
{
  GrblComm::state_t st = GrblComm::GetInstance().GetState();
  if(((st == GrblComm::IDLE) || (st == GrblComm::UNKNOWN)) && (str != nullptr)) left_btn.SetString(str);
  else UpdateLeftButtonText();
}

// *****************************************************************************
// ***   Public: UpdateRightButtonText   ***************************************
// *****************************************************************************
void Frame::UpdateRightButtonText(void)
{
  GrblComm& gc = GrblComm::GetInstance();
  if(gc.GetState() == GrblComm::ALARM)
  {
    right_btn.SetString((gc.GetStatusCode() == GrblComm::Status_NotAllowedCriticalEvent) ? "Reset" : "Unlock");
  }
  else if((gc.GetState() == GrblComm::UNKNOWN) || (gc.GetState() == GrblComm::HOME))
  {
    right_btn.SetString("Reset");
  }
  else
  {
    right_btn.SetString("Stop");
  }
}

// *****************************************************************************
// ***   Public: UpdateRightButtonIdleText   ***********************************
// *****************************************************************************
void Frame::UpdateRightButtonIdleText(const char* str)
{
  if((GrblComm::GetInstance().GetState() == GrblComm::IDLE) && (str != nullptr)) right_btn.SetString(str);
  else UpdateRightButtonText();
}

// *****************************************************************************
// ***   Public: Process   *****************************************************
// *****************************************************************************
void Frame::Process(const PanelLinkCore::Snapshot& s, int32_t knob_count, bool knob_valid,
                    int32_t wheel_count, bool wheel_passed, uint32_t now_ms)
{
  Input::GetInstance().Process(s, knob_count, knob_valid, wheel_count, wheel_passed, now_ms);
}

// *****************************************************************************
// ***   Public: TimerExpired   ************************************************
// *****************************************************************************
void Frame::TimerExpired(const PanelLinkCore::Snapshot& panel)
{
  bool grbl = MachineLink::IsGrblStarted();
  GrblComm& gc = GrblComm::GetInstance();

  // State and status; a message of the operator panel takes the place of
  // the status. Before the link runs: how to start it.
  SetText(state_str, grbl ? gc.GetCurrentStateName() : "OFF");
  char msg[PanelCtrl::MSG_LEN + 1u];
  PanelTask::GetInstance().GetMessage(msg, sizeof(msg));
  if(!grbl) SetText(status_str, "grblHAL link off (send g)");
  else if(msg[0] != '\0') SetText(status_str, msg);
  else SetText(status_str, gc.GetCurrentStatusName());
  SetText(pins_str, grbl ? gc.GetPinsStr() : "");

  // Operator panel link: green only while UP with real inputs; then the
  // mode, axis and step take the place of "PANEL OK"
  bool panel_ok = panel.up && ((panel.latest.flags & (PANEL_FLAG_INPUT_FAULT | PANEL_FLAG_SIM)) == 0u);
  uint32_t color = panel_ok ? COLOR_GREEN : COLOR_YELLOW;
  if(NVM::GetInstance().GetValue(NVM::PANEL_ENABLE) == 0)
  {
    color = COLOR_YELLOW;
    SetText(panel_str, "PANEL OFF");
  }
  else if(panel_ok)
  {
    char mode_now[PanelCtrl::MODE_TEXT_LEN + 1u];
    (void)PanelCtrl::ModeText(panel.confirmed, mode_now, sizeof(mode_now));
    SetText(panel_str, mode_now);
  }
  else
  {
    SetText(panel_str, PanelLinkCore::StatusText(panel));
  }
  if(color != panel_color)
  {
    panel_color = color;
    lv_obj_set_style_text_color(panel_str.label, lv_color_hex(color), 0);
  }

  // MPG button: the control request and whether control is held
  uint32_t mpg = COLOR_BUTTON;
  if(grbl)
  {
    if(gc.GetMpgModeRequest())
    {
      mpg_btn.SetPressed(true);
      mpg = gc.GetMpgMode() ? COLOR_GREEN : COLOR_RED;
    }
    else
    {
      mpg_btn.SetPressed(false);
      mpg = gc.GetMpgMode() ? COLOR_RED : COLOR_BUTTON;
    }
  }
  if(mpg != mpg_color)
  {
    mpg_color = mpg;
    mpg_btn.SetColor(mpg);
  }

  // Controller settings changed: pages set up again for metric/imperial or
  // mill/lathe
  if(grbl && gc.IsSettingsChanged())
  {
    // Modal boxes first: a callback from a stale box would reach another page
    value_box.Hide();
    msg_box.Hide();
    ClosePageList();
    IPage* p = CurrentPage();
    if(p != nullptr)
    {
      (void)p->Hide();
      lv_obj_add_flag(page_area[shown_idx[scr_idx]], LV_OBJ_FLAG_HIDDEN);
    }
    // Navigation back: only the page that disabled it would enable it, and
    // it is torn down here
    EnableScreenChange();
    InitHeader();
    for(uint32_t i = 0u; i < page_cnt; i++)
    {
      (void)page[i]->Setup();
    }
    scr_idx = 0u;
    ChangeScreen(scr_idx);
    // After the page: the box must be before the page's handlers
    if(!gc.IsWorkOffsetReportEnabled())
    {
      msg_box.Setup("WORK OFFSET", "Controller doesn't report work\noffset. Please enable it in\nthe controller settings:\n\n"
                                   "General->Status report options\n[v] Work coordinate offset");
      msg_box.Show();
    }
  }

  // The panel's Cycle Start(a request before the link ran is dropped)
  if(cycle_start_request.exchange(false) && MACHINE_COMMANDS && grbl)
  {
    Result handled = Result::ERR_UNHANDLED_REQUEST;
    IPage* cp = CurrentPage();
    if((cp != nullptr) && (cp == cycle_start_page) && (gc.GetState() == GrblComm::IDLE))
    {
      handled = cp->ProcessCallback(&left_btn);
    }
    if(handled == Result::ERR_UNHANDLED_REQUEST)
    {
      (void)gc.Run();
    }
  }

  IPage* p = CurrentPage();
  if(p != nullptr) (void)p->TimerExpired(TIMER_PERIOD_MS);
}

// *****************************************************************************
// ***   Public: RequestCycleStart   *******************************************
// *****************************************************************************
void Frame::RequestCycleStart(void)
{
  cycle_start_request.store(true);
}

// *****************************************************************************
// ***   Public: InitSoftButtons   *********************************************
// *****************************************************************************
void Frame::InitSoftButtons(bool three_buttons)
{
  // Width depends how many buttons there are
  int32_t bw = three_buttons ? ((SCREEN_W - BORDER_W * 2) / 3) : (SCREEN_W / 2 - BORDER_W);
  lv_obj_set_size(left_btn.GetObj(), bw, SOFT_BTN_H);
  lv_obj_set_pos(right_btn.GetObj(), SCREEN_W - bw, SOFT_BTN_Y);
  lv_obj_set_size(right_btn.GetObj(), bw, SOFT_BTN_H);
  if(three_buttons)
  {
    lv_obj_set_pos(middle_btn.GetObj(), bw + BORDER_W, SOFT_BTN_Y);
    lv_obj_set_size(middle_btn.GetObj(), bw, SOFT_BTN_H);
    middle_btn.Enable();
  }
  else
  {
    // Two buttons: the middle one is never on the screen
    middle_btn.Hide();
  }
}
