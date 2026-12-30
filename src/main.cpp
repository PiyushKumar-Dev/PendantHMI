//******************************************************************************
//  @file main.cpp
//
//  @details PendantHMI bring-up: the operator panel over I2C, its logic, the
//           grblHAL link on request, and the state on the display and on the
//           USB serial port
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Bench firmware(SmartPendant docs/TEST_PLAN.md section 8). The PanelTask
//  (core 0) reads the panel every 5 ms and runs SmartPendant's panel logic
//  (PanelCtrl). Nothing goes to the grblHAL controller until the owner sends
//  'g': the panel inputs do nothing before that.
//
//  Display: the operator UI(Ui/Frame, shown at start), the 3.5" pendant's
//   pages being ported one phase at a time(README "Screens port"); the
//   pendant buttons P1-P7 work as the 3.5" buttons(Ui/Keys). Ported: MPG
//   (Ui/MpgPage), GCODE SENDER(Ui/SenderPage), OVERRIDE(Ui/OverridePage)
//   and POWER FEED(Ui/PowerFeedPage); the others are stand-ins
//   (Ui/PlaceholderPage); the I/O page has a bench menu
//   for the message box, the value box and the bench screens:
//   Machine(Ui/MachineScreen): positions, controller and panel state and
//    the panel buttons as indicators.
//   Settings(Ui/SettingsScreen): grblHAL link and operator panel settings.
//   Panel test(Ui/PanelScreen): the link state, buttons, selectors,
//    handwheel and counters; a dot follows the finger.
//  Serial monitor: 115200 baud on the USB-C port. Once a second one line:
//   link state, frames, buttons B11..B0 and P7..P1, selector positions, handwheel count,
//   flags, error counters, the touch point, the grblHAL state and the panel
//   message. Commands(one letter):
//    s  scan the I2C bus again
//    g  start the grblHAL link(UART1, Option B pins). Once per boot.
//    f  store transport framed(the controller's framed plugin)
//    p  store transport plain
//    d  SD card: type, size, the root folder and /Scripts(read only)
//   f and p apply at the next 'g'; once the link runs, after a reboot.
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <Arduino.h>
#include <Wire.h>
#include <new>
#include <lvgl.h>
#include "Board/Crowpanel7.h"
#include "Board/SdCard.h"
#include "Port/MachineLink.h"
#include "Port/PanelTask.h"
#include "Ui/PanelScreen.h"
#include "Ui/MachineScreen.h"
#include "Ui/SettingsScreen.h"
#include "Ui/Frame.h"
#include "Ui/PlaceholderPage.h"
#include "Ui/MpgPage.h"
#include "Ui/SenderPage.h"
#include "Ui/OverridePage.h"
#include "Ui/PowerFeedPage.h"

// *****************************************************************************
// ***   Settings   ************************************************************
// *****************************************************************************
static constexpr int I2C_SDA_PIN = Crowpanel7::I2C_SDA_PIN;
static constexpr int I2C_SCL_PIN = Crowpanel7::I2C_SCL_PIN;
// 400 kHz: a 41 byte panel read takes about 1 ms
static constexpr uint32_t I2C_HZ = 400000u;
// A read that takes longer failed(the panel resets its side after 50 ms)
static constexpr uint16_t I2C_TIMEOUT_MS = 20u;
// Status line period
static constexpr uint32_t PRINT_MS = 1000u;
// Screen update period
static constexpr uint32_t SCREEN_MS = Frame::TIMER_PERIOD_MS;
// Pendant buttons and knob are read this often
static constexpr uint32_t INPUT_MS = 20u;
// LVGL draws into this many lines at a time(internal RAM), then copies them
// into the frame buffer in PSRAM
static constexpr uint32_t DRAW_LINES = 40u;
static constexpr uint32_t DRAW_BUF_SIZE = (uint32_t)Crowpanel7::WIDTH * DRAW_LINES * 2u;

// *****************************************************************************
// ***   Variables   ***********************************************************
// *****************************************************************************
static PanelScreen screen;
static MachineScreen machine;
static SettingsScreen settings;
// Pages of the operator UI: the 3.5" pendant's, in its order, and the phase
// of the screens port that ports each(README "Screens port")
static MpgPage page_mpg;
static OverridePage page_override;
static PowerFeedPage page_power_feed;
static PlaceholderPage page_rotary("ROTARY TABLE", 7u);
static SenderPage page_sender;
static PlaceholderPage page_generator("GCODE GENERATOR", 6u);
static PlaceholderPage page_probe("PROBE", 5u);
static PlaceholderPage page_settings("SETTINGS", 4u);
static PlaceholderPage page_io("I/O", 8u);
// Copies of the PanelTask state, made by the loop task
static PanelLinkCore::Snapshot panel_state = {};
static PanelI2cReader::Stats panel_stats = {};
static uint32_t print_ms = 0u;
static uint32_t screen_ms = 0u;
static uint32_t input_ms = 0u;
// The display started: LVGL runs
static bool display_ok = false;
// Last touch point, read by LVGL's input timer
static bool touch_down = false;
static int32_t touch_x = 0;
static int32_t touch_y = 0;
static uint32_t touch_count = 0u;

// *****************************************************************************
// ***   Private: TickMs - LVGL time base   ************************************
// *****************************************************************************
static uint32_t TickMs(void)
{
  return (uint32_t)millis();
}

// *****************************************************************************
// ***   Private: Flush - LVGL rendered an area   ******************************
// *****************************************************************************
static void Flush(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map)
{
  Crowpanel7::DisplayPush(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area), px_map);
  lv_display_flush_ready(disp);
}

// *****************************************************************************
// ***   Private: ReadTouch - LVGL pointer input   *****************************
// *****************************************************************************
static void ReadTouch(lv_indev_t* indev, lv_indev_data_t* data)
{
  (void)indev;
  int32_t x = 0;
  int32_t y = 0;
  bool down = Crowpanel7::TouchRead(&x, &y);
  if(down)
  {
    if(!touch_down) touch_count++;
    touch_x = x;
    touch_y = y;
  }
  touch_down = down;
  data->point.x = touch_x;
  data->point.y = touch_y;
  data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

// *****************************************************************************
// ***   Private: OnSwitch - a header button shows the other screen   *********
// *****************************************************************************
static void OnSwitch(lv_event_t* e)
{
  lv_obj_t* target = (lv_obj_t*)lv_event_get_user_data(e);
  if(target != nullptr) lv_screen_load(target);
}

// *****************************************************************************
// ***   Private: AddSwitch - a button on parent that shows target   ********
// *****************************************************************************
static void AddSwitch(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, const char* text, lv_obj_t* target)
{
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(0x455A64u), 0);
  lv_obj_t* l = lv_label_create(b);
  lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  lv_obj_add_event_cb(b, OnSwitch, LV_EVENT_CLICKED, target);
}

// *****************************************************************************
// ***   Private: UpdateMachine - the machine screen from the newest state   *
// *****************************************************************************
static void UpdateMachine(void)
{
  char msg[PanelCtrl::MSG_LEN + 1u];
  PanelTask::GetInstance().GetMessage(msg, sizeof(msg));
  machine.Update(panel_state, MachineLink::IsGrblStarted(), msg);
}

// *****************************************************************************
// ***   Private: StartDisplay - panel, touch, LVGL, first frame   ***********
// *****************************************************************************
static bool StartDisplay(void)
{
  if(!Crowpanel7::DisplayInit())
  {
    Serial.println("Display: start FAILED (frame buffer: is PSRAM enabled?)");
    return false;
  }
  uint8_t* draw_buf = new(std::nothrow) uint8_t[DRAW_BUF_SIZE];
  if(draw_buf == nullptr)
  {
    Serial.println("Display: no RAM for the draw buffer");
    return false;
  }
  lv_init();
  lv_tick_set_cb(TickMs);
  Crowpanel7::TouchInit();
  lv_display_t* disp = lv_display_create(Crowpanel7::WIDTH, Crowpanel7::HEIGHT);
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
  lv_display_set_flush_cb(disp, Flush);
  lv_display_set_buffers(disp, draw_buf, nullptr, DRAW_BUF_SIZE, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_indev_t* indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, ReadTouch);
  screen.Create();
  screen.Update(panel_state, panel_stats);
  lv_obj_t* panel_scr = lv_screen_active();
  machine.Create();
  settings.Create();
  AddSwitch(panel_scr, 380, 8, 140, 56, "MACHINE", machine.GetScreen());
  AddSwitch(machine.GetScreen(), 552, 6, 110, 48, "SETUP", settings.GetScreen());
  AddSwitch(settings.GetScreen(), 644, 6, 140, 48, "MACHINE", machine.GetScreen());
  UpdateMachine();
  // Operator UI: the 3.5" pages(Rotary Table not on a lathe, Probe on a mill
  // only), then the I/O page of the 7" system
  Frame& frame = Frame::GetInstance();
  page_io.SetBench(machine.GetScreen(), panel_scr, settings.GetScreen());
  frame.AddPage(&page_mpg, Frame::PM_ALL);
  frame.AddPage(&page_override, Frame::PM_ALL);
  frame.AddPage(&page_power_feed, Frame::PM_ALL);
  frame.AddPage(&page_rotary, Frame::PM_ALL & ~Frame::PM_LATHE);
  frame.AddPage(&page_sender, Frame::PM_ALL);
  frame.AddPage(&page_generator, Frame::PM_ALL);
  frame.AddPage(&page_probe, Frame::PM_MILL);
  frame.AddPage(&page_settings, Frame::PM_ALL, true);
  frame.AddPage(&page_io, Frame::PM_ALL);
  frame.Create();
  frame.SetCycleStartPage(&page_sender);
  // Back from the bench screens
  AddSwitch(machine.GetScreen(), 674, 6, 110, 48, "PAGES", frame.GetScreen());
  frame.TimerExpired(panel_state);
  lv_screen_load(frame.GetScreen());
  // Draw the first frame before the backlight comes on: no garbage flash
  lv_refr_now(disp);
  Crowpanel7::BacklightOn();
  Serial.println("Display: on");
  // Margin of LVGL's heap with every screen built
  lv_mem_monitor_t mon;
  lv_mem_monitor(&mon);
  Serial.printf("LVGL memory: %u of %u bytes used (%u%%), biggest free %u\n",
                (unsigned)(mon.total_size - mon.free_size), (unsigned)mon.total_size, (unsigned)mon.used_pct,
                (unsigned)mon.free_biggest_size);
  return true;
}

// *****************************************************************************
// ***   Private: ScanBus - print every address that answers   **************
// *****************************************************************************
static void ScanBus(void)
{
  Serial.println("I2C scan (IO19 SDA, IO20 SCL):");
  uint32_t found = 0u;
  for(uint8_t addr = 1u; addr < 127u; addr++)
  {
    Crowpanel7::BusLock();
    Wire.beginTransmission(addr);
    bool acked = (Wire.endTransmission(true) == 0u);
    Crowpanel7::BusUnlock();
    if(acked)
    {
      char line[48];
      const char* what = "";
      if(addr == PANEL_I2C_ADDRESS) what = "  <- operator panel";
      else if((addr == 0x5Du) || (addr == 0x14u)) what = "  <- GT911 touch?";
      else if(addr == Crowpanel7::EXPANDER_ADDRESS) what = "  <- PCA9557 board expander";
      else
      {
        ; // Do nothing - MISRA rule
      }
      snprintf(line, sizeof(line), "  0x%02X%s", addr, what);
      Serial.println(line);
      found++;
    }
  }
  if(found == 0u) Serial.println("  nothing answers: check SDA/SCL/GND");
}

// *****************************************************************************
// ***   Private: PrintState - one status line   *****************************
// *****************************************************************************
static void PrintState(void)
{
  const PanelLinkCore::Snapshot& s = panel_state;
  const PanelI2cReader::Stats& r = panel_stats;
  char msg[PanelCtrl::MSG_LEN + 1u];
  PanelTask::GetInstance().GetMessage(msg, sizeof(msg));
  // Panel buttons B11 first, like a binary number, then the pendant buttons P7 first
  static constexpr uint32_t PANEL_CNT = PANEL_BTN_P1;
  static constexpr uint32_t PEND_CNT = PANEL_BTN_COUNT - PANEL_BTN_P1;
  char btn[PANEL_CNT + 1u];
  char pend[PEND_CNT + 1u];
  for(uint32_t i = 0u; i < PANEL_CNT; i++)
  {
    btn[i] = ((s.latest.buttons >> (PANEL_CNT - 1u - i)) & 1u) ? '1' : '0';
  }
  btn[PANEL_CNT] = '\0';
  for(uint32_t i = 0u; i < PEND_CNT; i++)
  {
    pend[i] = ((s.latest.buttons >> (PANEL_BTN_COUNT - 1u - i)) & 1u) ? '1' : '0';
  }
  pend[PEND_CNT] = '\0';
  char sel[PANEL_SEL_COUNT][4];
  for(uint32_t i = 0u; i < PANEL_SEL_COUNT; i++)
  {
    if(s.latest.sel[i] == PANEL_SEL_INVALID) snprintf(sel[i], sizeof(sel[i]), "--");
    else snprintf(sel[i], sizeof(sel[i]), "%u", (unsigned)s.latest.sel[i]);
  }
  char line[320];
  snprintf(line, sizeof(line),
           "%-10s frames %lu | btn B11..B0 %s P7..P1 %s | axis %s mode %s feed %s step %s spindle %s | mpg %ld | flags 0x%02X"
           " | lost %lu crc %lu rd_err %lu | touches %lu last %ld,%ld | %s | %s",
           PanelLinkCore::StatusText(s), (unsigned long)s.status_frames, btn, pend, sel[PANEL_SEL_AXIS],
           sel[PANEL_SEL_MODE], sel[PANEL_SEL_FEED], sel[PANEL_SEL_RAPID_STEP], sel[PANEL_SEL_SPINDLE],
           (long)s.latest.mpg_count, (unsigned)s.latest.flags, (unsigned long)s.link_losses,
           (unsigned long)s.rx.err_crc, (unsigned long)r.read_errors, (unsigned long)touch_count,
           (long)touch_x, (long)touch_y, MachineLink::GetGrblText(), (msg[0] != '\0') ? msg : "-");
  Serial.println(line);
}

// *****************************************************************************
// ***   Private: HandleCommand - one letter from the serial monitor   ********
// *****************************************************************************
static void HandleCommand(int c)
{
  if(c == 's')
  {
    ScanBus();
  }
  else if(c == 'g')
  {
    if(MachineLink::IsGrblStarted())
    {
      Serial.println("grbl: link already running");
    }
    else
    {
      Serial.printf("grbl: starting the link, UART1 TX IO%d RX IO%d, %s\n", MachineLink::GRBL_TX_PIN,
                    MachineLink::GRBL_RX_PIN, MachineLink::GetTransportText());
      MachineLink::StartGrbl();
    }
  }
  else if(c == 'd')
  {
    SdCard::PrintList(Serial);
  }
  else if((c == 'f') || (c == 'p'))
  {
    bool ok = MachineLink::SetFramed(c == 'f');
    Serial.printf("%s%s%s\n", ok ? "stored " : "store FAILED, ", MachineLink::GetTransportText(),
                  MachineLink::IsGrblStarted() ? " (applies after a reboot)" : "");
  }
  else
  {
    ; // Do nothing - MISRA rule
  }
}

// *****************************************************************************
// ***   Global: setup   *******************************************************
// *****************************************************************************
void setup(void)
{
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("PendantHMI bench firmware: panel, panel logic, grblHAL link off until 'g'");
  Serial.printf("PSRAM: %s, %u bytes\n", psramFound() ? "found" : "NOT FOUND", (unsigned)ESP.getPsramSize());
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_HZ);
  Wire.setTimeOut(I2C_TIMEOUT_MS);
  // Before the scan: the expander releases the touch controller from reset
  Serial.println(Crowpanel7::ExpanderInit() ? "PCA9557: start sequence done" : "PCA9557: does not answer");
  ScanBus();
  // SD card(read only): mounted once here, again by 'd'
  (void)SdCard::Mount();
  SdCard::PrintInfo(Serial);
  // Settings, then the panel task that uses them. The grblHAL link waits
  // for 'g'.
  MachineLink::Start();
  Serial.printf("%s, %s, %s\n", MachineLink::GetNvmText(), MachineLink::GetTransportText(),
                MachineLink::GetGrblText());
  if(PanelTask::GetInstance().InitTask() != Result::RESULT_OK)
  {
    Serial.println("PanelTask: start FAILED");
  }
  PanelTask::GetInstance().GetState(panel_state, panel_stats);
  display_ok = StartDisplay();
}

// *****************************************************************************
// ***   Global: loop   ********************************************************
// *****************************************************************************
void loop(void)
{
  uint32_t now = millis();
  if(display_ok)
  {
    if((uint32_t)(now - screen_ms) >= SCREEN_MS)
    {
      screen_ms = now;
      PanelTask::GetInstance().GetState(panel_state, panel_stats);
      screen.Update(panel_state, panel_stats);
      screen.ShowTouch(touch_down, touch_x, touch_y);
      UpdateMachine();
      if(lv_screen_active() == settings.GetScreen()) settings.Update();
      Frame::GetInstance().TimerExpired(panel_state);
    }
    // Pendant buttons and knob: always read, so no press is replayed later
    if((uint32_t)(now - input_ms) >= INPUT_MS)
    {
      input_ms = now;
      PanelTask::GetInstance().GetState(panel_state, panel_stats);
      int32_t knob = 0;
      bool knob_valid = PanelTask::GetInstance().GetKnob(knob);
      int32_t wheel = 0;
      bool passed = false;
      PanelTask::GetInstance().GetWheel(wheel, passed);
      Frame::GetInstance().Process(panel_state, knob, knob_valid, wheel, passed, now);
      // The claim of the screen(MPG page with an axis picked) to PanelCtrl
      PanelTask::GetInstance().ClaimWheel(Input::GetInstance().IsWheelClaimed());
    }
    (void)lv_timer_handler();
  }
  if((uint32_t)(now - print_ms) >= PRINT_MS)
  {
    print_ms = now;
    PanelTask::GetInstance().GetState(panel_state, panel_stats);
    PrintState();
  }
  if(Serial.available() > 0)
  {
    HandleCommand(Serial.read());
  }
  delay(1);
}
