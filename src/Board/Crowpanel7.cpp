//******************************************************************************
//  @file Crowpanel7.cpp
//
//  @details CrowPanel 7.0" (DIS08070H, revision V3.0): display, touch and the
//           board's I2C expander
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Source of every value: Elecrow's V3.0 example, see Crowpanel7.h.
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Crowpanel7.h"
#include <Arduino.h>
#include <Wire.h>
#include <string.h>
// Library and ESP-IDF headers are not held to our warning flags
// (spi_ll.h shadows Arduino's `word`)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#pragma GCC diagnostic pop

// *****************************************************************************
// ***   Board values   ********************************************************
// *****************************************************************************
// Backlight: plain GPIO, high = on(example: #define TFT_BL 2)
static constexpr uint8_t BACKLIGHT_PIN = 2u;
// RGB pixel clock. The V3.0 example uses 24 MHz; Elecrow's older README
// uses 15 MHz - the value to try if the picture drifts or flickers.
static constexpr uint32_t PCLK_HZ = 24000000u;
// GT911 touch controller. Address 0x5D: the expander sequence holds INT low
// while it releases reset. The example reads it with TAMC_GT911(ROTATION_
// NORMAL: x = 800 - raw) and maps 800..0 to 0..799, so the screen point is
// the raw point. This reader does the same reads; unlike TAMC_GT911 it
// never writes the GT911 configuration(TAMC writes an uninitialised
// checksum and the "new config" flag at every start).
static constexpr uint8_t TOUCH_ADDRESS = 0x5Du;
static constexpr uint16_t TOUCH_REG_STATUS = 0x814Eu;  // bit 7 data ready, bits 0-3 points
static constexpr uint16_t TOUCH_REG_POINT1 = 0x814Fu;  // id, x lo, x hi, y lo, y hi, size lo, size hi
static constexpr uint8_t TOUCH_READY = 0x80u;
static constexpr uint8_t TOUCH_POINTS_MASK = 0x0Fu;
static constexpr uint32_t TOUCH_POINT_SIZE = 7u;
// PCA9557 registers
static constexpr uint8_t EXP_REG_OUTPUT = 1u;
static constexpr uint8_t EXP_REG_POLARITY = 2u;
static constexpr uint8_t EXP_REG_CONFIG = 3u;

// *****************************************************************************
// ***   Lgfx Class - RGB bus and panel, values of the V3.0 example   *********
// *****************************************************************************
class Lgfx : public lgfx::LGFX_Device
{
  public:
    lgfx::Bus_RGB bus;
    lgfx::Panel_RGB panel;

    // *************************************************************************
    // ***   Public: Lgfx   ****************************************************
    // *************************************************************************
    Lgfx(void)
    {
      auto bus_cfg = bus.config();
      bus_cfg.panel = &panel;
      // B0-B4, G0-G5, R0-R4
      const int8_t data_pins[16] = {15, 7, 6, 5, 4, 9, 46, 3, 8, 16, 1, 14, 21, 47, 48, 45};
      memcpy(bus_cfg.pin_data, data_pins, sizeof(data_pins));
      bus_cfg.pin_henable = 41;
      bus_cfg.pin_vsync = 40;
      bus_cfg.pin_hsync = 39;
      bus_cfg.pin_pclk = 0;
      bus_cfg.freq_write = PCLK_HZ;
      bus_cfg.hsync_polarity = 0;
      bus_cfg.hsync_front_porch = 40;
      bus_cfg.hsync_pulse_width = 48;
      bus_cfg.hsync_back_porch = 40;
      bus_cfg.vsync_polarity = 0;
      bus_cfg.vsync_front_porch = 1;
      bus_cfg.vsync_pulse_width = 31;
      bus_cfg.vsync_back_porch = 13;
      bus_cfg.pclk_active_neg = 1;
      bus_cfg.de_idle_high = 0;
      bus_cfg.pclk_idle_high = 0;
      bus.config(bus_cfg);

      auto panel_cfg = panel.config();
      panel_cfg.memory_width = Crowpanel7::WIDTH;
      panel_cfg.memory_height = Crowpanel7::HEIGHT;
      panel_cfg.panel_width = Crowpanel7::WIDTH;
      panel_cfg.panel_height = Crowpanel7::HEIGHT;
      panel.config(panel_cfg);
      panel.setBus(&bus);
      setPanel(&panel);
    }
};

// *****************************************************************************
// ***   Variables   ***********************************************************
// *****************************************************************************
static Lgfx lcd;
// Touch state kept between reads that find no new data
static bool touch_down = false;
static int32_t touch_x = 0;
static int32_t touch_y = 0;

// *****************************************************************************
// ***   Private: TouchReadRegs - read GT911 registers, true on success   *****
// *****************************************************************************
static bool TouchReadRegs(uint16_t reg, uint8_t* buf, uint32_t len)
{
  bool ok = false;
  Wire.beginTransmission(TOUCH_ADDRESS);
  (void)Wire.write((uint8_t)(reg >> 8));
  (void)Wire.write((uint8_t)(reg & 0xFFu));
  if(Wire.endTransmission(true) == 0u)
  {
    size_t n = Wire.requestFrom(TOUCH_ADDRESS, (size_t)len, true);
    if(n == len)
    {
      for(uint32_t i = 0u; i < len; i++)
      {
        buf[i] = (uint8_t)Wire.read();
      }
      ok = true;
    }
    while(Wire.available() > 0)
    {
      (void)Wire.read();
    }
  }
  return ok;
}

// *****************************************************************************
// ***   Private: TouchClearStatus - tell the GT911 the data was read   *******
// *****************************************************************************
static void TouchClearStatus(void)
{
  Wire.beginTransmission(TOUCH_ADDRESS);
  (void)Wire.write((uint8_t)(TOUCH_REG_STATUS >> 8));
  (void)Wire.write((uint8_t)(TOUCH_REG_STATUS & 0xFFu));
  (void)Wire.write((uint8_t)0u);
  (void)Wire.endTransmission(true);
}

// *****************************************************************************
// ***   Private: ExpanderWrite - one register, true if acknowledged   ********
// *****************************************************************************
static bool ExpanderWrite(uint8_t reg, uint8_t value)
{
  Wire.beginTransmission(Crowpanel7::EXPANDER_ADDRESS);
  (void)Wire.write(reg);
  (void)Wire.write(value);
  return (Wire.endTransmission(true) == 0u);
}

// *****************************************************************************
// ***   Public: ExpanderInit   ************************************************
// *****************************************************************************
// The register values the example's PCA9557 calls produce:
//  Out.reset()                  config 0xFF, output 0xFF, polarity 0x00
//  Out.setMode(IO_OUTPUT)       config 0x00
//  setState(IO0/IO1, IO_LOW)    output 0xFC
//  delay(20)
//  setState(IO0, IO_HIGH)       output 0xFD
//  delay(100)
//  setMode(IO1, IO_INPUT)       config 0x02
bool Crowpanel7::ExpanderInit(void)
{
  bool ok = ExpanderWrite(EXP_REG_CONFIG, 0xFFu);
  ok = ExpanderWrite(EXP_REG_OUTPUT, 0xFFu) && ok;
  ok = ExpanderWrite(EXP_REG_POLARITY, 0x00u) && ok;
  ok = ExpanderWrite(EXP_REG_CONFIG, 0x00u) && ok;
  ok = ExpanderWrite(EXP_REG_OUTPUT, 0xFCu) && ok;
  delay(20);
  ok = ExpanderWrite(EXP_REG_OUTPUT, 0xFDu) && ok;
  delay(100);
  ok = ExpanderWrite(EXP_REG_CONFIG, 0x02u) && ok;
  return ok;
}

// *****************************************************************************
// ***   Public: DisplayInit   *************************************************
// *****************************************************************************
bool Crowpanel7::DisplayInit(void)
{
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, LOW);
  return lcd.begin();
}

// *****************************************************************************
// ***   Public: DisplayPush   *************************************************
// *****************************************************************************
void Crowpanel7::DisplayPush(int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t* rgb565)
{
  // LVGL's RGB565 is the native little-endian 16 bit value: lgfx::rgb565_t
  lcd.pushImage(x, y, w, h, reinterpret_cast<const lgfx::rgb565_t*>(rgb565));
}

// *****************************************************************************
// ***   Public: BacklightOn   *************************************************
// *****************************************************************************
void Crowpanel7::BacklightOn(void)
{
  digitalWrite(BACKLIGHT_PIN, HIGH);
}

// *****************************************************************************
// ***   Public: TouchInit   ***************************************************
// *****************************************************************************
// ExpanderInit() already reset the GT911: nothing is written to it here
void Crowpanel7::TouchInit(void)
{
  touch_down = false;
  TouchClearStatus();
}

// *****************************************************************************
// ***   Public: TouchRead   ***************************************************
// *****************************************************************************
bool Crowpanel7::TouchRead(int32_t* x, int32_t* y)
{
  uint8_t status = 0u;
  if(!TouchReadRegs(TOUCH_REG_STATUS, &status, 1u))
  {
    // Bus error: report no touch rather than a stale one
    touch_down = false;
  }
  else if((status & TOUCH_READY) != 0u)
  {
    // New data: touched with its first point, or released
    uint8_t point[TOUCH_POINT_SIZE];
    touch_down = false;
    if(((status & TOUCH_POINTS_MASK) != 0u) && TouchReadRegs(TOUCH_REG_POINT1, point, TOUCH_POINT_SIZE))
    {
      int32_t raw_x = (int32_t)((uint32_t)point[1] | ((uint32_t)point[2] << 8));
      int32_t raw_y = (int32_t)((uint32_t)point[3] | ((uint32_t)point[4] << 8));
      touch_x = (raw_x < WIDTH) ? raw_x : (WIDTH - 1);
      touch_y = (raw_y < HEIGHT) ? raw_y : (HEIGHT - 1);
      touch_down = true;
    }
    TouchClearStatus();
  }
  else
  {
    ; // Do nothing - MISRA rule: no new data, the last state stands
  }
  *x = touch_x;
  *y = touch_y;
  return touch_down;
}
