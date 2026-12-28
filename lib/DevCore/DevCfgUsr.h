//******************************************************************************
//  @file DevCfgUsr.h
//
//  @details ESP32 port of DevCore: task settings of the PendantHMI tasks
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The SmartPendant file of the same name with the values of the ESP32. Stack
//  sizes are in BYTES on ESP-IDF(words on the STM32): the STM32 values times
//  four, rounded up, plus room for the ESP32's larger interrupt frames.
//
//******************************************************************************

#ifndef DevCfgUsr_h
#define DevCfgUsr_h

// DevCore's FreeRTOS wrapper, ported to ESP-IDF(FreeRtosWrapper/)
#define FREERTOS_WRAPPER

// Core of the AppTask tasks: 0. The Arduino loop(LVGL, the screen) runs on
// core 1(CONFIG_ARDUINO_RUNNING_CORE).
#define APP_TASK_CORE 0

// grblHAL link task(STM32: 512 words)
#define GRBLCOMM_TASK_PRIORITY (RTOS_IDLE_TASK_PRIORITY + 3u)
#define GRBLCOMM_TASK_STACK_SIZE 4096u

// Operator panel task: I2C reads, PanelCtrl(STM32: PanelLink, 384 words)
#define PANEL_TASK_PRIORITY (RTOS_IDLE_TASK_PRIORITY + 3u)
#define PANEL_TASK_STACK_SIZE 4096u

// No DevCore watchdog task: ESP-IDF's task watchdog takes its place
//#define WATCHDOG_STRICT

// A DevCore check that failed: stop here with a message(ESP32 port)
#define Break() abort()

#endif
