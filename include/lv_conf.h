//******************************************************************************
//  @file lv_conf.h
//
//  @details LVGL 9.1 configuration of PendantHMI
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Only the settings that differ from LVGL's defaults(lv_conf_internal.h).
//  Colour depth, memory size and log follow Elecrow's V3.0 example lv_conf.h.
//
//******************************************************************************

#ifndef LV_CONF_H
#define LV_CONF_H

// RGB565, the format of the 16 bit RGB panel
#define LV_COLOR_DEPTH 16

// LVGL's own heap for widgets and styles. 128 kB(Elecrow's example: 64 kB):
// three screens and a keyboard; main.cpp prints the use at start.
#define LV_MEM_SIZE (128 * 1024U)

// Screen refresh and input read period, ms
#define LV_DEF_REFR_PERIOD 33
#define LV_INDEV_DEF_READ_PERIOD 30

// No RTOS integration: everything runs from loop()
#define LV_USE_OS LV_OS_NONE

#define LV_USE_LOG 0

// Fonts used by the screens
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_40 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

#endif
