//******************************************************************************
//  @file DevCore.h
//
//  @details ESP32 port of DevCore: what the ported SmartPendant logic includes
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The logic of SmartPendant(GrblComm, FramedUart, NVM, ...) includes
//  "DevCore.h" and uses AppTask, the RTOS wrapper, Result, IUart and
//  Decimal32 from it. Those files are copies of SmartPendant/DevCore:
//   - byte for byte: Framework/AppTask.*, Framework/Result.h,
//     Interfaces/IUart.h, Math/Decimal32.h, Math/Crc32.*
//     (checked by SmartPendant/tools/check_shared.sh);
//   - ported to ESP-IDF: FreeRtosWrapper/*(include paths, critical
//     sections, task parameter table, stack depth in bytes).
//  The STM32 display, HAL and driver parts of DevCore are not here.
//
//******************************************************************************

#ifndef DevCore_h
#define DevCore_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "DevCfgRtos.h"
#include "DevCfg.h"
#include "DevCfgUsr.h"
#include "Framework/Result.h"
#include "Framework/AppTask.h"
#include "Interfaces/IUart.h"
#include "Math/Decimal32.h"
#include "Math/Crc32.h"
#include "Libraries/Eeprom24.h"
#include "Platform.h"

#endif
