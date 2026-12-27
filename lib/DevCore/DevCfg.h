//******************************************************************************
//  @file DevCfg.h
//
//  @details ESP32 port of DevCore: configuration and common macros
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The part of DevCore's DevCfg.h the ported logic needs. No display or HAL
//  settings: the screen is LVGL, the drivers are the ESP32's.
//
//******************************************************************************

#ifndef DevCfg_h
#define DevCfg_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include <stddef.h>
#include <new> // for std::nothrow_t
#include "Framework/Result.h"
#include "DevCfgUsr.h"
#include "freertos/FreeRTOS.h"
#include "DevCfgRtos.h"

// *****************************************************************************
// ***   Common macros   *******************************************************
// *****************************************************************************
#define NumberOf(x) (sizeof(x)/sizeof((x)[0]))
#if !defined(MIN)
  #define MIN(x, y) (((x) < (y)) ? (x) : (y))
#endif
#if !defined(MAX)
  #define MAX(x, y) (((x) > (y)) ? (x) : (y))
#endif
#if !defined(Break)
  #define Break()
#endif
// ESP-IDF's name for it: portYIELD_FROM_ISR()
#if !defined(portEND_SWITCHING_ISR)
  #define portEND_SWITCHING_ISR(woken) do { if((woken) != pdFALSE) { portYIELD_FROM_ISR(); } } while(0)
#endif

#endif
