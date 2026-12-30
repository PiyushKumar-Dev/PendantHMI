//******************************************************************************
//  @file MachineLink.h
//
//  @details Settings and the grblHAL link: what SmartPendant's AppMain starts,
//           header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  What SmartPendant's AppMain does for these parts, in two steps:
//   Start(), at boot: NVM reads the settings(emulated EEPROM in ESP32
//    flash) and writes the defaults of missing ones(GetReadResult());
//   StartGrbl(), on request: the transport(plain or framed UART from NVM
//    TRANSPORT, baud rate, frame attempts, acknowledge timeout floor) and the
//    GrblComm task.
//  Nothing goes to the controller before StartGrbl(): the owner starts the
//  link from the serial monitor('g') for the bench and machine tests
//  (SmartPendant docs/TEST_PLAN.md). The panel inputs do nothing before it
//  (PanelTask).
//
//  grblHAL UART: Option B(decided 2026-12-28), UART1 at the NVM BAUD_RATE
//  (115200 by default, the controller's rate). Pins from the V3.0 schematic
//  (CrowPanel ESP32 Display-7.0-inch-V3.0-20240420.sch):
//   RX IO38: net IO38_D, GPIO_D connector J7 pin 1(also J4 pin 4). R5(10K,
//    NC) would pull it up, R57(10K, NC) would join it to the touch INT line
//    (INTE): R57 must be not fitted(check on the board).
//   TX IO18: net IO18_I2S_LRCLK, R12 pin 2. R12(0R) joins it to the I2S
//    amplifier U11 LRCLK: while fitted both pads are IO18, the wire goes on
//    either. The amplifier stays and only sees the UART signal(no sound).
//   GND: J7 pin 4.
//  Controller(owner's team 2026-12-30): Teensy 4.1 on the T41U5XBE, 3-pin
//  "Serial" header: IO18 TX to Teensy pin 0(RX), IO38 RX from Teensy pin 1
//  (TX), GND to GND. Serial 3.3 V on both sides.
//
//******************************************************************************

#ifndef MachineLink_h
#define MachineLink_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include "Port/PendantLogic.h"

// *****************************************************************************
// ***   MachineLink Class   ***************************************************
// *****************************************************************************
class MachineLink
{
  public:
    // grblHAL UART: UART1, Option B pins(header comment)
    static constexpr uint32_t GRBL_UART_PORT = 1u;
    static constexpr int GRBL_TX_PIN = 18;
    static constexpr int GRBL_RX_PIN = 38;

    // *************************************************************************
    // ***   Public: Start - read the settings   *******************************
    // *************************************************************************
    static void Start(void);

    // *************************************************************************
    // ***   Public: StartGrbl - transport and GrblComm task, once   **********
    // *************************************************************************
    // After Start(). The first call starts the link, later calls do nothing.
    static void StartGrbl(void);

    // *************************************************************************
    // ***   Public: IsGrblStarted - StartGrbl() was called   ****************
    // *************************************************************************
    static bool IsGrblStarted(void);

    // *************************************************************************
    // ***   Public: SetFramed - NVM TRANSPORT framed or plain   **************
    // *************************************************************************
    // Stored; applies at the next StartGrbl()(after a reboot if the link
    // runs). True if stored.
    static bool SetFramed(bool framed);

    // *************************************************************************
    // ***   Public: GetTransportText - NVM TRANSPORT as text   ***************
    // *************************************************************************
    static const char* GetTransportText(void);

    // *************************************************************************
    // ***   Public: IsFramedInUse - the link runs framed   *******************
    // *************************************************************************
    // Valid once IsGrblStarted(). Baud rate and transport change at a reboot.
    static bool IsFramedInUse(void);

    // *************************************************************************
    // ***   Public: GetBaudInUse - baud rate of the running link   ***********
    // *************************************************************************
    static uint32_t GetBaudInUse(void);

    // *************************************************************************
    // ***   Public: ApplyFrameSettings - NVM attempts, ack floor, now   ******
    // *************************************************************************
    // As SmartPendant's Settings screen: they apply without a reboot.
    static void ApplyFrameSettings(void);

    // *************************************************************************
    // ***   Public: GetNvmText - result of reading the settings   ***********
    // *************************************************************************
    static const char* GetNvmText(void);

    // *************************************************************************
    // ***   Public: GetNvmResult - storage or read result of the settings   **
    // *************************************************************************
    // As SmartPendant's nvm_result: ERR_INVALID_DATA - defaults written.
    static Result GetNvmResult(void);

    // *************************************************************************
    // ***   Public: GetGrblText - link and machine state for the screen   ***
    // *************************************************************************
    static const char* GetGrblText(void);
};

#endif
