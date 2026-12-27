//******************************************************************************
//  @file WatchdogTask.h
//
//  @details ESP32 port of DevCore: no DevCore watchdog task
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  AppTask.cpp includes this file. It uses the watchdog only with
//  WATCHDOG_STRICT, which the ESP32 port doesn't define: ESP-IDF's own task
//  watchdog watches the tasks.
//
//******************************************************************************

#ifndef WatchdogTask_h
#define WatchdogTask_h

#if defined(WATCHDOG_STRICT)
  #error "No DevCore watchdog task in the ESP32 port"
#endif

#endif
