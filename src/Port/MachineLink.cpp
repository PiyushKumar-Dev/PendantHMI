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

#include <atomic>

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
// Written by the loop task once, read by the PanelTask
static std::atomic<bool> grbl_started(false);
// Transport and baud rate StartGrbl() used
static bool framed_in_use = false;
static uint32_t baud_in_use = 0u;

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
  }
}

// *****************************************************************************
// ***   Public: StartGrbl   ***************************************************
// *****************************************************************************
void MachineLink::StartGrbl(void)
{
  if(started && !grbl_started.load())
  {
    // As AppMain: the baud rate through framed_uart, which derives its
    // acknowledge timeout from it
    NVM& nvm = NVM::GetInstance();
    (void)framed_uart.SetBaudRate((uint32_t)nvm.GetValue(NVM::BAUD_RATE));
    framed_uart.SetAttempts((uint32_t)nvm.GetValue(NVM::FRAME_ATTEMPTS));
    framed_uart.SetAckTimeoutFloor((uint32_t)nvm.GetValue(NVM::ACK_MIN_MS));
    bool framed = (nvm.GetValue(NVM::TRANSPORT) == NVM::TRANSPORT_FRAMED);
    framed_in_use = framed;
    baud_in_use = (uint32_t)nvm.GetValue(NVM::BAUD_RATE);
    (void)GrblComm::GetInstance().InitTask(framed ? (IUart&)framed_uart : (IUart&)uart);
    // After InitTask(): PanelMachine may call GrblComm from now on
    grbl_started.store(true);
  }
}

// *****************************************************************************
// ***   Public: IsGrblStarted   ***********************************************
// *****************************************************************************
bool MachineLink::IsGrblStarted(void)
{
  return grbl_started.load();
}

// *****************************************************************************
// ***   Public: SetFramed   ***************************************************
// *****************************************************************************
bool MachineLink::SetFramed(bool framed)
{
  bool ok = false;
  if(started && nvm_init.IsGood())
  {
    int32_t value = framed ? (int32_t)NVM::TRANSPORT_FRAMED : (int32_t)NVM::TRANSPORT_PLAIN;
    ok = (NVM::GetInstance().SetValue(NVM::TRANSPORT, value) == Result::RESULT_OK);
  }
  return ok;
}

// *****************************************************************************
// ***   Public: IsFramedInUse   ***********************************************
// *****************************************************************************
bool MachineLink::IsFramedInUse(void)
{
  return framed_in_use;
}

// *****************************************************************************
// ***   Public: GetBaudInUse   ************************************************
// *****************************************************************************
uint32_t MachineLink::GetBaudInUse(void)
{
  return baud_in_use;
}

// *****************************************************************************
// ***   Public: ApplyFrameSettings   ******************************************
// *****************************************************************************
void MachineLink::ApplyFrameSettings(void)
{
  if(started)
  {
    NVM& nvm = NVM::GetInstance();
    framed_uart.SetAttempts((uint32_t)nvm.GetValue(NVM::FRAME_ATTEMPTS));
    framed_uart.SetAckTimeoutFloor((uint32_t)nvm.GetValue(NVM::ACK_MIN_MS));
  }
}

// *****************************************************************************
// ***   Public: GetTransportText   ********************************************
// *****************************************************************************
const char* MachineLink::GetTransportText(void)
{
  int32_t t = NVM::GetInstance().GetValue(NVM::TRANSPORT);
  const char* text = "transport: other";
  if(t == NVM::TRANSPORT_FRAMED) text = "transport: framed";
  else if(t == NVM::TRANSPORT_PLAIN) text = "transport: plain";
  else
  {
    ; // Do nothing - MISRA rule
  }
  return text;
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
  const char* text = "grbl: link off (send g)";
  if(grbl_started.load())
  {
    text = GrblComm::GetInstance().GetCurrentStateName();
  }
  return text;
}

// *****************************************************************************
// ***   Public: GetNvmResult   ************************************************
// *****************************************************************************
Result MachineLink::GetNvmResult(void)
{
  return nvm_init.IsGood() ? nvm_read : nvm_init;
}
