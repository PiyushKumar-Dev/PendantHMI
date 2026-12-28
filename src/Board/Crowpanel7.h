//******************************************************************************
//  @file Crowpanel7.h
//
//  @details CrowPanel 7.0" (DIS08070H, revision V3.0): display, touch and the
//           board's I2C expander, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Every pin and value comes from Elecrow's example for this board revision:
//  github.com/Elecrow-RD/CrowPanel-7.0-HMI-ESP32-Display-800x480,
//  example/V3.0/Arduino/Course/LVGL_Arduino7.0 (LVGL_Arduino7.0.ino, touch.h)
//  and libraries/PCA9557. The board silkscreen confirms I2C = IO19/IO20.
//
//  Order of use: Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN), ExpanderInit(),
//  DisplayInit(), TouchInit(), first frame drawn, BacklightOn().
//
//******************************************************************************

#ifndef Crowpanel7_h
#define Crowpanel7_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>

// *****************************************************************************
// ***   Crowpanel7 Class   ****************************************************
// *****************************************************************************
class Crowpanel7
{
  public:
    // Panel resolution
    static constexpr int32_t WIDTH = 800;
    static constexpr int32_t HEIGHT = 480;
    // I2C header, GT911 touch and PCA9557 expander share this bus
    static constexpr int I2C_SDA_PIN = 19;
    static constexpr int I2C_SCL_PIN = 20;
    // PCA9557 address(Elecrow PCA9557 library: DEV_ADDR 0x18)
    static constexpr uint8_t EXPANDER_ADDRESS = 0x18u;

    // *************************************************************************
    // ***   Public: ExpanderInit - V3.0 start sequence, true if it answered  **
    // *************************************************************************
    // Elecrow runs it before the display and the touch start("touch timing
    // control" of V3.0). Needs Wire started.
    static bool ExpanderInit(void);

    // *************************************************************************
    // ***   Public: DisplayInit - start the RGB panel, true on success   ******
    // *************************************************************************
    // Fails when the frame buffer can't be allocated(PSRAM not enabled).
    // The backlight stays off.
    static bool DisplayInit(void);

    // *************************************************************************
    // ***   Public: DisplayPush - RGB565 pixels into the frame buffer   *******
    // *************************************************************************
    static void DisplayPush(int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t* rgb565);

    // *************************************************************************
    // ***   Public: BacklightOn   *********************************************
    // *************************************************************************
    static void BacklightOn(void);

    // *************************************************************************
    // ***   Public: TouchInit - GT911 at 0x5D   *******************************
    // *************************************************************************
    static void TouchInit(void);

    // *************************************************************************
    // ***   Public: TouchRead - true and the point while touched   ************
    // *************************************************************************
    static bool TouchRead(int32_t* x, int32_t* y);

    // *************************************************************************
    // ***   Public: BusLock - take the I2C bus for one whole transaction   ****
    // *************************************************************************
    // Wire's own lock covers a transfer, not the Wire.read() calls after it:
    // every task that uses Wire(touch, panel reads, bus scan) holds this from
    // beginTransmission()/requestFrom() to its last Wire.read(). Not
    // recursive. The first call creates the lock: make it in setup(), before
    // other tasks start(ExpanderInit() does).
    static void BusLock(void);

    // *************************************************************************
    // ***   Public: BusUnlock   ***********************************************
    // *************************************************************************
    static void BusUnlock(void);
};

#endif
