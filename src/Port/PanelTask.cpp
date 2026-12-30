//******************************************************************************
//  @file PanelTask.cpp
//
//  @details Operator panel task: I2C reads and PanelCtrl, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/PanelTask.h"
#include "Port/MachineLink.h"
#include "Board/Crowpanel7.h"

#include <Wire.h>
#include <cstdio>

// *****************************************************************************
// ***   Public: Get Instance   ************************************************
// *****************************************************************************
PanelTask& PanelTask::GetInstance(void)
{
  // This class is static and declared here
  static PanelTask panel_task;
  // Return reference to class
  return panel_task;
}

// *****************************************************************************
// ***   Public: InitTask   ****************************************************
// *****************************************************************************
Result PanelTask::InitTask(void)
{
  core.Init();
  reader.Init(&core);
  snapshot = core.Get();
  stats = reader.GetStats();
  ctrl.Init();
  // MachineLink::Start() has read the settings
  LoadConfig();
  return AppTask::InitTask();
}

// *****************************************************************************
// ***   Public: TimerExpired   ************************************************
// *****************************************************************************
Result PanelTask::TimerExpired(uint32_t missed_cnt)
{
  (void)missed_cnt;
  uint32_t now_ms = RtosTick::GetTimeMs();
  // Reads what the panel queued and checks the link timeout
  reader.Poll(now_ms, ReadPanel, nullptr);

  // Settings changed apply within a second
  if((uint32_t)(now_ms - config_ms) >= CONFIG_PERIOD_MS)
  {
    config_ms = now_ms;
    LoadConfig();
  }

  // What the panel inputs do. Not before GrblComm runs: PanelMachine calls
  // it. Unsigned difference: works across the wrap.
  bool run_ctrl = MachineLink::IsGrblStarted() && ((uint32_t)(now_ms - ctrl_ms) >= PanelCtrl::PERIOD_MS);
  if(run_ctrl)
  {
    ctrl_ms = now_ms;
    // The panel handwheel is the only one: a screen may claim it for its
    // motion(passed in MPG mode only), otherwise it is the knob
    ctrl.SetScreenClaim(wheel_claim.load());
    ctrl.Run(core.Get(), machine, now_ms);
  }

  // Publish
  if(mutex.Lock() == Result::RESULT_OK)
  {
    snapshot = core.Get();
    stats = reader.GetStats();
    if(run_ctrl)
    {
      const char* msg = ctrl.GetMessage();
      (void)snprintf(message, sizeof(message), "%s", (msg != nullptr) ? msg : "");
      knob_count = ctrl.GetKnobCount();
      knob_valid = true;
      wheel_count = ctrl.GetWheelMotionCount();
      wheel_passed = ctrl.IsWheelPassed();
    }
    (void)mutex.Release();
  }
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: GetState   ****************************************************
// *****************************************************************************
void PanelTask::GetState(PanelLinkCore::Snapshot& s, PanelI2cReader::Stats& r)
{
  if(mutex.Lock() == Result::RESULT_OK)
  {
    s = snapshot;
    r = stats;
    (void)mutex.Release();
  }
  else
  {
    // Fail closed: a reader that can't get the state sees no link
    s = PanelLinkCore::Snapshot{};
    r = PanelI2cReader::Stats{};
  }
}

// *****************************************************************************
// ***   Public: GetMessage   **************************************************
// *****************************************************************************
void PanelTask::GetMessage(char* out, uint32_t size)
{
  if(size != 0u)
  {
    out[0] = '\0';
    if(mutex.Lock() == Result::RESULT_OK)
    {
      (void)snprintf(out, size, "%s", message);
      (void)mutex.Release();
    }
  }
}

// *****************************************************************************
// ***   Private: LoadConfig   *************************************************
// *****************************************************************************
void PanelTask::LoadConfig(void)
{
  // As SmartPendant PanelLink::LoadConfig(): 32 bit words, each read whole;
  // out of range values are clamped by the receivers
  NVM& nvm = NVM::GetInstance();
  PanelCtrl::Config c;
  c.jog_feed = (uint32_t)nvm.GetValue(NVM::PANEL_JOG_FEED);
  c.zrn_feed = (uint32_t)nvm.GetValue(NVM::PANEL_ZRN_FEED);
  c.counts_per_detent = (uint32_t)nvm.GetValue(NVM::PANEL_MPG_COUNTS_PER_DETENT);
  c.lube_port = nvm.GetValue(NVM::PANEL_AUX_LUBE_PORT);
  c.declamp_port = nvm.GetValue(NVM::PANEL_AUX_DECLAMP_PORT);
  c.declamp_delay_ms = (uint32_t)nvm.GetValue(NVM::PANEL_DECLAMP_DELAY_MS);
  c.auto_control = (nvm.GetValue(NVM::PANEL_AUTO_CONTROL) != 0);
  c.enabled = (nvm.GetValue(NVM::PANEL_ENABLE) != 0);
  ctrl.SetConfig(c);
  core.SetTimeout((uint32_t)nvm.GetValue(NVM::PANEL_TIMEOUT_MS));
}

// *****************************************************************************
// ***   Private: ReadPanel   **************************************************
// *****************************************************************************
uint32_t PanelTask::ReadPanel(void* ctx, uint8_t* buf, uint32_t len)
{
  (void)ctx;
  uint32_t got = 0u;
  // The whole transaction: the touch reads of the loop task(core 1) wait
  Crowpanel7::BusLock();
  size_t n = Wire.requestFrom((uint16_t)PANEL_I2C_ADDRESS, (size_t)len, true);
  if(n == len)
  {
    for(uint32_t i = 0u; i < len; i++)
    {
      buf[i] = (uint8_t)Wire.read();
    }
    got = len;
  }
  else
  {
    while(Wire.available() > 0)
    {
      (void)Wire.read();
    }
  }
  Crowpanel7::BusUnlock();
  return got;
}

// *****************************************************************************
// ***   Public: GetKnob   *****************************************************
// *****************************************************************************
bool PanelTask::GetKnob(int32_t& count)
{
  bool valid = false;
  count = 0;
  if(mutex.Lock() == Result::RESULT_OK)
  {
    count = knob_count;
    valid = knob_valid;
    (void)mutex.Release();
  }
  return valid;
}

// *****************************************************************************
// ***   Public: GetWheel   ****************************************************
// *****************************************************************************
void PanelTask::GetWheel(int32_t& count, bool& passed)
{
  // Fail closed: not passed if the state can't be read
  count = 0;
  passed = false;
  if(mutex.Lock() == Result::RESULT_OK)
  {
    count = wheel_count;
    passed = wheel_passed;
    (void)mutex.Release();
  }
}
