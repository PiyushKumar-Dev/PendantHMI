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
//  Start() does what SmartPendant's AppMain does for these parts:
//   1. NVM: reads the settings(emulated EEPROM in ESP32 flash) and writes
//      the defaults of missing ones(GetReadResult());
//   2. the transport: plain or framed UART from NVM TRANSPORT, baud rate,
//      frame attempts, acknowledge timeout floor;
//   3. the GrblComm task.
//
//  The grblHAL UART pins are NOT decided yet(README, open item: Option A
//  UART0 header or Option B IO38 + IO18). Until GRBL_TX_PIN/GRBL_RX_PIN are
//  set the UART stays off: GrblComm runs, receives nothing and sends nothing,
//  the state stays Unknown.
//
//******************************************************************************

#ifndef MachineLink_h
#define MachineLink_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>

// *****************************************************************************
// ***   MachineLink Class   ***************************************************
// *****************************************************************************
class MachineLink
{
  public:
    // grblHAL UART: UART1, pins not decided(-1 = off)
    static constexpr uint32_t GRBL_UART_PORT = 1u;
    static constexpr int GRBL_TX_PIN = -1;
    static constexpr int GRBL_RX_PIN = -1;

    // *************************************************************************
    // ***   Public: Start - settings, transport, GrblComm task   *************
    // *************************************************************************
    static void Start(void);

    // *************************************************************************
    // ***   Public: GetNvmText - result of reading the settings   ***********
    // *************************************************************************
    static const char* GetNvmText(void);

    // *************************************************************************
    // ***   Public: GetGrblText - link and machine state for the screen   ***
    // *************************************************************************
    static const char* GetGrblText(void);
};

#endif
