//******************************************************************************
//  @file main.cpp
//
//  @details PendantHMI bring-up: reads the operator panel over I2C and prints
//           its state on the USB serial port
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Bench firmware for the panel link(SmartPendant docs/TEST_PLAN.md section
//  8). It does not talk to the grblHAL controller and starts nothing: it only
//  reads the panel and prints what it got.
//
//  Serial monitor: 115200 baud on the USB-C port. Once a second one line:
//   link state, frames, buttons B11..B0, selector positions, handwheel count,
//   flags and error counters. Send 's' to scan the I2C bus again.
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <Arduino.h>
#include <Wire.h>
#include "PanelLink/PanelI2cReader.h"

// *****************************************************************************
// ***   Board   ***************************************************************
// *****************************************************************************
// CrowPanel 7.0" (DIS08070H): I2C header and GT911 touch share IO19/IO20
// (Elecrow wiki; SmartPendant docs/PINMAP.md section 4). CONFIRM on the
// schematic of the board revision.
static constexpr int I2C_SDA_PIN = 19;
static constexpr int I2C_SCL_PIN = 20;
// 400 kHz: a 41 byte panel read takes about 1 ms
static constexpr uint32_t I2C_HZ = 400000u;
// A read that takes longer failed(the panel resets its side after 50 ms)
static constexpr uint16_t I2C_TIMEOUT_MS = 20u;
// Status line period
static constexpr uint32_t PRINT_MS = 1000u;

// *****************************************************************************
// ***   Variables   ***********************************************************
// *****************************************************************************
static PanelLinkCore panel_link;
static PanelI2cReader panel_reader;
static uint32_t print_ms = 0u;

// *****************************************************************************
// ***   Private: ReadPanel - one block from the panel, bytes read   *********
// *****************************************************************************
static uint32_t ReadPanel(void* ctx, uint8_t* buf, uint32_t len)
{
  (void)ctx;
  uint32_t got = 0u;
  size_t n = Wire.requestFrom((uint16_t)PANEL_I2C_ADDRESS, (size_t)len, true);
  if(n == len)
  {
    for(uint32_t i = 0u; i < len; i++)
    {
      buf[i] = (uint8_t)Wire.read();
    }
    got = len;
  }
  else
  {
    while(Wire.available() > 0)
    {
      (void)Wire.read();
    }
  }
  return got;
}

// *****************************************************************************
// ***   Private: ScanBus - print every address that answers   **************
// *****************************************************************************
static void ScanBus(void)
{
  Serial.println("I2C scan (IO19 SDA, IO20 SCL):");
  uint32_t found = 0u;
  for(uint8_t addr = 1u; addr < 127u; addr++)
  {
    Wire.beginTransmission(addr);
    if(Wire.endTransmission(true) == 0u)
    {
      char line[48];
      const char* what = "";
      if(addr == PANEL_I2C_ADDRESS) what = "  <- operator panel";
      else if((addr == 0x5Du) || (addr == 0x14u)) what = "  <- GT911 touch?";
      else
      {
        ; // Do nothing - MISRA rule
      }
      snprintf(line, sizeof(line), "  0x%02X%s", addr, what);
      Serial.println(line);
      found++;
    }
  }
  if(found == 0u) Serial.println("  nothing answers: check SDA/SCL/GND");
}

// *****************************************************************************
// ***   Private: PrintState - one status line   *****************************
// *****************************************************************************
static void PrintState(void)
{
  const PanelLinkCore::Snapshot& s = panel_link.Get();
  const PanelI2cReader::Stats& r = panel_reader.GetStats();
  char btn[PANEL_BTN_COUNT + 1u];
  for(uint32_t i = 0u; i < PANEL_BTN_COUNT; i++)
  {
    // B11 first, like a binary number
    btn[i] = ((s.latest.buttons >> (PANEL_BTN_COUNT - 1u - i)) & 1u) ? '1' : '0';
  }
  btn[PANEL_BTN_COUNT] = '\0';
  char sel[PANEL_SEL_COUNT][4];
  for(uint32_t i = 0u; i < PANEL_SEL_COUNT; i++)
  {
    if(s.latest.sel[i] == PANEL_SEL_INVALID) snprintf(sel[i], sizeof(sel[i]), "--");
    else snprintf(sel[i], sizeof(sel[i]), "%u", (unsigned)s.latest.sel[i]);
  }
  char line[200];
  snprintf(line, sizeof(line),
           "%-10s frames %lu | btn B11..B0 %s | axis %s mode %s feed %s step %s spindle %s | mpg %ld | flags 0x%02X"
           " | lost %lu crc %lu rd_err %lu",
           PanelLinkCore::StatusText(s), (unsigned long)s.status_frames, btn, sel[PANEL_SEL_AXIS],
           sel[PANEL_SEL_MODE], sel[PANEL_SEL_FEED], sel[PANEL_SEL_RAPID_STEP], sel[PANEL_SEL_SPINDLE],
           (long)s.latest.mpg_count, (unsigned)s.latest.flags, (unsigned long)s.link_losses,
           (unsigned long)s.rx.err_crc, (unsigned long)r.read_errors);
  Serial.println(line);
}

// *****************************************************************************
// ***   Global: setup   *******************************************************
// *****************************************************************************
void setup(void)
{
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("PendantHMI panel link bring-up (reads only, sends nothing to the controller)");
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_HZ);
  Wire.setTimeOut(I2C_TIMEOUT_MS);
  ScanBus();
  panel_link.Init();
  panel_reader.Init(&panel_link);
}

// *****************************************************************************
// ***   Global: loop   ********************************************************
// *****************************************************************************
void loop(void)
{
  uint32_t now = millis();
  panel_reader.Poll(now, ReadPanel, nullptr);
  if((uint32_t)(now - print_ms) >= PRINT_MS)
  {
    print_ms = now;
    PrintState();
  }
  if(Serial.available() > 0)
  {
    if(Serial.read() == 's') ScanBus();
  }
  delay(1);
}
