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
//  The handwheel: the MPG page claims it while an axis is picked(ClaimWheel()),
//  as the 3.5" InputDrv::ClaimWheel(); PanelCtrl then passes its clicks to the
//  page only in its MPG mode, after its own MPG settled(GetWheel()). One
//  wheel never feeds two motion paths.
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

#include <atomic>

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
    // ***   Public: GetKnob - the handwheel as the UI knob   ******************
    // *************************************************************************
    // PanelCtrl::GetKnobCount()(cumulative whole detents). False while
    // PanelCtrl doesn't run(before the grblHAL link): no knob then.
    bool GetKnob(int32_t& count);

    // *************************************************************************
    // ***   Public: ClaimWheel - a screen wants to move the machine with it   *
    // *************************************************************************
    // InputDrv::ClaimWheel(): true in the screen's timer while it has an
    // axis picked, false in its Hide()
    inline void ClaimWheel(bool claim) {wheel_claim.store(claim);}

    // *************************************************************************
    // ***   Public: GetWheel - clicks passed to the claiming screen   *********
    // *************************************************************************
    // PanelCtrl::GetWheelMotionCount()(cumulative, wrapping) and
    // IsWheelPassed(). Not passed while PanelCtrl doesn't run.
    void GetWheel(int32_t& count, bool& passed);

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
    // Published copies, read by other tasks under the mutex
    PanelLinkCore::Snapshot snapshot = {};
    PanelI2cReader::Stats stats = {};
    char message[PanelCtrl::MSG_LEN + 1u] = {0};
    // PanelCtrl's knob count, valid once PanelCtrl ran
    int32_t knob_count = 0;
    bool knob_valid = false;
    // PanelCtrl's wheel motion for the claiming screen
    int32_t wheel_count = 0;
    bool wheel_passed = false;
    // Set by the screen(loop task), read by this task
    std::atomic<bool> wheel_claim{false};
    // Protects snapshot, stats, message, the knob and the wheel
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
