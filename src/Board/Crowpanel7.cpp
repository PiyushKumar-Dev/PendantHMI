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
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
// ESP-IDF headers are not held to our warning flags
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#pragma GCC diagnostic pop

// *****************************************************************************
// ***   Board values   ********************************************************
// *****************************************************************************
// Backlight: plain GPIO, high = on(example: #define TFT_BL 2)
static constexpr uint8_t BACKLIGHT_PIN = 2u;
// RGB pixel clock. The V3.0 example uses 24 MHz, Elecrow's README 15 MHz.
// At 24 MHz without a bounce buffer the picture drifted and wrapped(bench
// 2026-12-26): the DMA reading the PSRAM frame buffer falls behind. 15 MHz
// gives 31 frames/s with these porches.
static constexpr uint32_t PCLK_HZ = 15000000u;
// Bounce buffer: the driver copies the frame buffer into two internal RAM
// buffers of this many pixels and the DMA reads those - Espressif's fix
// for PSRAM bandwidth. 10 lines; the screen must be a whole multiple.
static constexpr uint32_t BOUNCE_PX = (uint32_t)Crowpanel7::WIDTH * 10u;
static_assert((((uint32_t)Crowpanel7::WIDTH * (uint32_t)Crowpanel7::HEIGHT) % BOUNCE_PX) == 0u, "bounce buffer must divide the frame");
// RGB bus of the V3.0 example: B0-B4, G0-G5, R0-R4
static constexpr int RGB_DATA_PINS[16] = {15, 7, 6, 5, 4, 9, 46, 3, 8, 16, 1, 14, 21, 47, 48, 45};
static constexpr int RGB_DE_PIN = 41;
static constexpr int RGB_VSYNC_PIN = 40;
static constexpr int RGB_HSYNC_PIN = 39;
static constexpr int RGB_PCLK_PIN = 0;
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
// ***   Variables   ***********************************************************
// *****************************************************************************
static esp_lcd_panel_handle_t panel = nullptr;
// Touch state kept between reads that find no new data
static bool touch_down = false;
static int32_t touch_x = 0;
static int32_t touch_y = 0;
// I2C bus lock(BusLock()), created by the first call
static StaticSemaphore_t bus_lock_buf;
static SemaphoreHandle_t bus_lock = nullptr;

// *****************************************************************************
// ***   Public: BusLock   *****************************************************
// *****************************************************************************
void Crowpanel7::BusLock(void)
{
  if(bus_lock == nullptr)
  {
    bus_lock = xSemaphoreCreateMutexStatic(&bus_lock_buf);
  }
  (void)xSemaphoreTake(bus_lock, portMAX_DELAY);
}

// *****************************************************************************
// ***   Public: BusUnlock   ***************************************************
// *****************************************************************************
void Crowpanel7::BusUnlock(void)
{
  if(bus_lock != nullptr)
  {
    (void)xSemaphoreGive(bus_lock);
  }
}

// *****************************************************************************
// ***   Private: TouchReadRegs - read GT911 registers, true on success   *****
// *****************************************************************************
static bool TouchReadRegs(uint16_t reg, uint8_t* buf, uint32_t len)
{
  bool ok = false;
  Crowpanel7::BusLock();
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
  Crowpanel7::BusUnlock();
  return ok;
}

// *****************************************************************************
// ***   Private: TouchClearStatus - tell the GT911 the data was read   *******
// *****************************************************************************
static void TouchClearStatus(void)
{
  Crowpanel7::BusLock();
  Wire.beginTransmission(TOUCH_ADDRESS);
  (void)Wire.write((uint8_t)(TOUCH_REG_STATUS >> 8));
  (void)Wire.write((uint8_t)(TOUCH_REG_STATUS & 0xFFu));
  (void)Wire.write((uint8_t)0u);
  (void)Wire.endTransmission(true);
  Crowpanel7::BusUnlock();
}

// *****************************************************************************
// ***   Private: ExpanderWrite - one register, true if acknowledged   ********
// *****************************************************************************
static bool ExpanderWrite(uint8_t reg, uint8_t value)
{
  Crowpanel7::BusLock();
  Wire.beginTransmission(Crowpanel7::EXPANDER_ADDRESS);
  (void)Wire.write(reg);
  (void)Wire.write(value);
  bool ok = (Wire.endTransmission(true) == 0u);
  Crowpanel7::BusUnlock();
  return ok;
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

  esp_lcd_rgb_panel_config_t cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.clk_src = LCD_CLK_SRC_DEFAULT;
  cfg.timings.pclk_hz = PCLK_HZ;
  cfg.timings.h_res = (uint32_t)WIDTH;
  cfg.timings.v_res = (uint32_t)HEIGHT;
  // Porches and pulses of the V3.0 example
  cfg.timings.hsync_pulse_width = 48u;
  cfg.timings.hsync_back_porch = 40u;
  cfg.timings.hsync_front_porch = 40u;
  cfg.timings.vsync_pulse_width = 31u;
  cfg.timings.vsync_back_porch = 13u;
  cfg.timings.vsync_front_porch = 1u;
  // The example's hsync/vsync_polarity 0 is the idle level LovyanGFX writes
  // to lcd_hsync/vsync_idle_pol: idle low. LovyanGFX writes pclk_idle_high
  // (0) to the clock edge bit and ignores pclk_active_neg, so the picture
  // that rendered on this board used edge 0: kept here.
  cfg.timings.flags.hsync_idle_low = 1u;
  cfg.timings.flags.vsync_idle_low = 1u;
  cfg.timings.flags.de_idle_high = 0u;
  cfg.timings.flags.pclk_active_neg = 0u;
  cfg.timings.flags.pclk_idle_high = 0u;
  cfg.data_width = 16u;
  cfg.in_color_format = LCD_COLOR_FMT_RGB565;
  cfg.out_color_format = LCD_COLOR_FMT_RGB565;
  cfg.num_fbs = 1u;
  cfg.bounce_buffer_size_px = BOUNCE_PX;
  cfg.hsync_gpio_num = (gpio_num_t)RGB_HSYNC_PIN;
  cfg.vsync_gpio_num = (gpio_num_t)RGB_VSYNC_PIN;
  cfg.de_gpio_num = (gpio_num_t)RGB_DE_PIN;
  cfg.pclk_gpio_num = (gpio_num_t)RGB_PCLK_PIN;
  cfg.disp_gpio_num = GPIO_NUM_NC;
  for(uint32_t i = 0u; i < 16u; i++)
  {
    cfg.data_gpio_nums[i] = (gpio_num_t)RGB_DATA_PINS[i];
  }
  cfg.flags.fb_in_psram = 1u;

  bool ok = (esp_lcd_new_rgb_panel(&cfg, &panel) == ESP_OK);
  ok = ok && (esp_lcd_panel_reset(panel) == ESP_OK);
  ok = ok && (esp_lcd_panel_init(panel) == ESP_OK);
  return ok;
}

// *****************************************************************************
// ***   Public: DisplayPush   *************************************************
// *****************************************************************************
void Crowpanel7::DisplayPush(int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t* rgb565)
{
  // The driver copies into its frame buffer before it returns, so the
  // caller's buffer is free again. End coordinates are exclusive.
  if(panel != nullptr)
  {
    (void)esp_lcd_panel_draw_bitmap(panel, (int)x, (int)y, (int)(x + w), (int)(y + h), rgb565);
  }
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
