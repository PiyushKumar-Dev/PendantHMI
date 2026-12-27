//******************************************************************************
//  @file Platform.cpp
//
//  @details ESP32 port of DevCore: STM32 functions the ported logic calls
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Platform.h"
#include <esp_system.h>

// *****************************************************************************
// ***   Global: RebootToBootloader - ESP32: restart   *************************
// *****************************************************************************
// GrblComm calls it for the host command [SMARTPENDANT:BOOTLOADER] only while
// the machine state is Idle or Unknown, after its answer was sent.
void RebootToBootloader()
{
  esp_restart();
}
