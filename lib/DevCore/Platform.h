//******************************************************************************
//  @file Platform.h
//
//  @details ESP32 port of DevCore: STM32 names the ported logic still uses
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  - MPG_EN pin: GrblComm drives it in the "pin" control modes(NVM
//    TX_CONTROL = CTRL_GPIO_PIN or CTRL_PIN_AND_SW_CMD) to switch grblHAL
//    into MPG mode. The ESP32 board has no pin for it yet(see README, open
//    item), so the write does nothing and those modes can't take control:
//    use the software command mode. Nothing moves either way.
//  - RebootToBootloader(): the host command [SMARTPENDANT:BOOTLOADER]. The
//    ESP32 is flashed over its USB port, there is no bootloader to enter;
//    Platform.cpp restarts the ESP32.
//
//******************************************************************************

#ifndef Platform_h
#define Platform_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>

// *****************************************************************************
// ***   MPG_EN pin: not wired on the ESP32 board   ****************************
// *****************************************************************************
#define MPG_EN_GPIO_Port nullptr
#define MPG_EN_Pin 0u
#define GPIO_PIN_RESET 0u
#define GPIO_PIN_SET 1u

// *****************************************************************************
// ***   Global: HAL_GPIO_WritePin - no MPG_EN pin: does nothing   ************
// *****************************************************************************
static inline void HAL_GPIO_WritePin(void* port, uint32_t pin, uint32_t state)
{
  (void)port;
  (void)pin;
  (void)state;
}

#endif
