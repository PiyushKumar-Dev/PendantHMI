//******************************************************************************
//  @file MachineLink.cpp
//
//  @details Settings and the grblHAL link: what SmartPendant's AppMain starts
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/MachineLink.h"
#include "Port/EspUart.h"
#include "Port/PendantLogic.h"

// *****************************************************************************
// ***   Variables   ***********************************************************
// *****************************************************************************
// Settings chip of SmartPendant(24xx256: 32 kB, 64 byte pages), emulated
static Eeprom24 eep(0x8000u, 64u);
// grblHAL UART; the baud rate comes from NVM in Start()
static EspUart uart(MachineLink::GRBL_UART_PORT, MachineLink::GRBL_TX_PIN, MachineLink::GRBL_RX_PIN, 115200u);
static FramedUart framed_uart(uart);
static Result nvm_init = Result::ERR_CANNOT_EXECUTE;
static Result nvm_read = Result::ERR_CANNOT_EXECUTE;
static bool started = false;

// *****************************************************************************
// ***   Public: Start   *******************************************************
// *****************************************************************************
void MachineLink::Start(void)
{
  if(!started)
  {
    started = true;
    nvm_init = eep.Init();
    if(nvm_init.IsGood())
    {
      nvm_init = NVM::GetInstance().Init(eep);
    }
    // Writes the defaults of missing settings: once, after Init()
    nvm_read = NVM::GetInstance().GetReadResult();
    // As AppMain: the baud rate through framed_uart, which derives its
    // acknowledge timeout from it
    NVM& nvm = NVM::GetInstance();
    (void)framed_uart.SetBaudRate((uint32_t)nvm.GetValue(NVM::BAUD_RATE));
    framed_uart.SetAttempts((uint32_t)nvm.GetValue(NVM::FRAME_ATTEMPTS));
    framed_uart.SetAckTimeoutFloor((uint32_t)nvm.GetValue(NVM::ACK_MIN_MS));
    bool framed = (nvm.GetValue(NVM::TRANSPORT) == NVM::TRANSPORT_FRAMED);
    (void)GrblComm::GetInstance().InitTask(framed ? (IUart&)framed_uart : (IUart&)uart);
  }
}

// *****************************************************************************
// ***   Public: GetNvmText   **************************************************
// *****************************************************************************
const char* MachineLink::GetNvmText(void)
{
  const char* text = "settings: not read";
  if(!nvm_init.IsGood()) text = "settings: storage FAILED";
  else if(nvm_read == Result::RESULT_OK) text = "settings: OK";
  else if(nvm_read == Result::ERR_INVALID_DATA) text = "settings: defaults written";
  else text = "settings: read error";
  return text;
}

// *****************************************************************************
// ***   Public: GetGrblText   *************************************************
// *****************************************************************************
const char* MachineLink::GetGrblText(void)
{
  const char* text = "grbl: no UART pins";
  if((GRBL_TX_PIN >= 0) && (GRBL_RX_PIN >= 0))
  {
    text = GrblComm::GetInstance().GetCurrentStateName();
  }
  return text;
}
