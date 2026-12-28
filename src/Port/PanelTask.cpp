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
    // The touch buttons into a copy of the panel state
    TouchInput::State t = {};
    bool fresh = false;
    if(mutex.Lock() == Result::RESULT_OK)
    {
      t = touch;
      fresh = have_touch && ((uint32_t)(now_ms - touch_ms) < TouchInput::STALE_MS);
      (void)mutex.Release();
    }
    if(!fresh && ((t.held & TouchInput::HOLD_MASK) != 0u)) touch_stale++;
    PanelLinkCore::Snapshot s = core.Get();
    TouchMerge::Direct direct = merge.Apply(s, t, fresh, s.up && enabled);
    // Link down: PanelCtrl sends nothing, the touch stops go out from here
    if(direct.reset) machine.Reset();
    if(direct.hold) machine.Realtime(IPanelMachine::CMD_FEED_HOLD);
    // No screen claims the handwheel yet: it is PanelCtrl's alone
    ctrl.SetScreenClaim(false);
    ctrl.Run(s, machine, now_ms);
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
// ***   Public: SetTouch   ****************************************************
// *****************************************************************************
void PanelTask::SetTouch(const TouchInput::State& t)
{
  if(mutex.Lock() == Result::RESULT_OK)
  {
    touch = t;
    // Stamped here: the screen task's clock(millis()) isn't RtosTick's
    touch_ms = RtosTick::GetTimeMs();
    have_touch = true;
    (void)mutex.Release();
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
  enabled = c.enabled;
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
