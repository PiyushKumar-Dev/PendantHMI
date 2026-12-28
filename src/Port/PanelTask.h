//******************************************************************************
//  @file PanelTask.h
//
//  @details Operator panel task: I2C reads and PanelCtrl, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The ESP32 counterpart of SmartPendant's PanelLink task(Application/
//  PanelLink.*), with the panel on I2C instead of a UART:
//   - every 5 ms: reads the panel(PanelI2cReader into PanelLinkCore), which
//     also checks the link timeout;
//   - every 10 ms: PanelCtrl, what the panel inputs do, through PanelMachine
//     to GrblComm. Only once the grblHAL link runs(MachineLink::IsGrblStarted
//     ()): before that the inputs do nothing;
//   - every second: the panel settings from NVM, so a change applies without
//     a reboot.
//  Other tasks(the screen) read copies under the mutex: GetState(),
//  GetMessage().
//
//  Touch buttons of the screen(TouchInput.h): the screen task passes its
//  state with SetTouch() every loop; TouchMerge adds it to the panel snapshot
//  before PanelCtrl runs. Reset and Feed Hold pressed while the link is down
//  are sent from here.
//
//  The handwheel is never claimed by a screen yet: it is PanelCtrl's alone.
//  One wheel never feeds two motion paths.
//
//******************************************************************************

#ifndef PanelTask_h
#define PanelTask_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/PendantLogic.h"
#include "Port/PanelMachine.h"
#include "PanelLink/PanelI2cReader.h"
#include "Port/TouchInput.h"

// *****************************************************************************
// ***   PanelTask Class   *****************************************************
// *****************************************************************************
class PanelTask : public AppTask
{
  public:
    // *************************************************************************
    // ***   Public: Get Instance   ********************************************
    // *************************************************************************
    static PanelTask& GetInstance(void);

    // *************************************************************************
    // ***   Public: InitTask - after MachineLink::Start()(settings)   *********
    // *************************************************************************
    Result InitTask(void);

    // *************************************************************************
    // ***   Public: TimerExpired   ********************************************
    // *************************************************************************
    virtual Result TimerExpired(uint32_t missed_cnt);

    // *************************************************************************
    // ***   Public: GetState - copies of the link state and read counters   **
    // *************************************************************************
    void GetState(PanelLinkCore::Snapshot& s, PanelI2cReader::Stats& r);

    // *************************************************************************
    // ***   Public: GetMessage - PanelCtrl message, empty if none   **********
    // *************************************************************************
    void GetMessage(char* out, uint32_t size);

    // *************************************************************************
    // ***   Public: SetTouch - the screen's touch buttons, every loop   *******
    // *************************************************************************
    // A state older than TouchInput::STALE_MS counts as released.
    void SetTouch(const TouchInput::State& t);

    // *************************************************************************
    // ***   Public: GetTouchDropped - touch presses dropped(link, stop wins)  *
    // *************************************************************************
    // uint32_t counter: read without the mutex
    inline uint32_t GetTouchDropped(void) const {return merge.GetDropped();}

    // *************************************************************************
    // ***   Public: GetTouchToggled - switches flipped by touch(bits)   *******
    // *************************************************************************
    inline uint16_t GetTouchToggled(void) const {return merge.GetToggled();}

    // *************************************************************************
    // ***   Public: GetTouchStale - PanelCtrl runs with a stale touch state  **
    // *************************************************************************
    // uint32_t counter: read without the mutex
    inline uint32_t GetTouchStale(void) const {return touch_stale;}

  private:
    // Task timer period: the reader's poll period
    static constexpr uint32_t TASK_TIMER_PERIOD_MS = PanelI2cReader::POLL_MS;
    // Settings are read again this often
    static constexpr uint32_t CONFIG_PERIOD_MS = 1000u;

    // Receiver and link state, used by this task only
    PanelLinkCore core;
    PanelI2cReader reader;
    // What the panel inputs do, and its way to the controller
    PanelCtrl ctrl;
    PanelMachine machine;
    // Touch buttons: the newest state from the screen(under the mutex) and
    // the time it came
    TouchInput::State touch = {};
    uint32_t touch_ms = 0u;
    bool have_touch = false;
    TouchMerge merge;
    // PanelCtrl runs with a stale touch state(the screen task late)
    uint32_t touch_stale = 0u;
    // PANEL_ENABLE as applied
    bool enabled = true;
    // Published copies, read by other tasks under the mutex
    PanelLinkCore::Snapshot snapshot = {};
    PanelI2cReader::Stats stats = {};
    char message[PanelCtrl::MSG_LEN + 1u] = {0};
    // Protects snapshot, stats, message and the touch state
    RtosMutex mutex;
    // Time of the last PanelCtrl run
    uint32_t ctrl_ms = 0u;
    // Time the settings were read last
    uint32_t config_ms = 0u;

    // *************************************************************************
    // ***   Private: LoadConfig - settings into PanelCtrl and the link   *****
    // *************************************************************************
    void LoadConfig(void);

    // *************************************************************************
    // ***   Private: ReadPanel - one block from the panel, bytes read   *****
    // *************************************************************************
    static uint32_t ReadPanel(void* ctx, uint8_t* buf, uint32_t len);

    // *************************************************************************
    // ***   Private: Constructor   ********************************************
    // *************************************************************************
    PanelTask() : AppTask(PANEL_TASK_STACK_SIZE, PANEL_TASK_PRIORITY,
                          "PanelTask", 0u, 0u, nullptr, TASK_TIMER_PERIOD_MS, true) {};
};

#endif
