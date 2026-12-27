//******************************************************************************
//  @file DevCfgRtos.h
//
//  @details ESP32 port of DevCore: the RTOS wrapper(FreeRTOS of ESP-IDF)
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

#ifndef DevCfgRtosWrapper_h
#define DevCfgRtosWrapper_h

#include "DevCfgUsr.h"

#if !defined(FREERTOS_WRAPPER)
  #error "The ESP32 port has the FreeRTOS wrapper only"
#endif

// Defines
#define RTOS_MINIMAL_STACK_SIZE  configMINIMAL_STACK_SIZE
#define RTOS_IDLE_TASK_PRIORITY  tskIDLE_PRIORITY
#define RTOS_TIMER_TASK_PRIORITY configTIMER_TASK_PRIORITY
#define RTOS_MAX_PRIORITIES      configMAX_PRIORITIES
// Includes
#include "FreeRtosWrapper/Rtos.h"
#include "FreeRtosWrapper/RtosMutex.h"
#include "FreeRtosWrapper/RtosQueue.h"
#include "FreeRtosWrapper/RtosSemaphore.h"
#include "FreeRtosWrapper/RtosTick.h"
#include "FreeRtosWrapper/RtosTimer.h"

#endif
