//******************************************************************************
//  @file SdCard.h
//
//  @details CrowPanel 7.0" (DIS08070H, revision V3.0): micro SD card slot,
//           header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Bring-up of the SD card slot(ESP32 spec, phase "ESP32 bring-up": SD card).
//  Pins from the V3.0 schematic(CrowPanel ESP32 Display-7.0-inch-V3.0-
//  20240420.sch), part SD1 HOLDER-MICROSD-9P, SPI mode:
//   CS   IO10, net IO10_TF_CS, 10K pull-up R67
//   MOSI IO11, net IO11_TF_SPI_MOSI/TP_DIN, 10K pull-up R23
//   SCLK IO12, net IO12_TF_CLK/TP_CLK
//   MISO IO13, net IO13_TF_SPI_MISO/TP_OUT, 10K pull-up R24
//  Nothing else is on these nets(the TP_ names are for a resistive touch
//  controller this board doesn't have). The display does not use IO10-IO13.
//  Clock: the SD library's default, 4 MHz.
//
//  Read only: this firmware never writes, formats or deletes anything on the
//  card(mount with format_if_empty off). Writing waits for the Program
//  Sender screen, which the owner's team decides on.
//
//******************************************************************************

#ifndef SdCard_h
#define SdCard_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <Print.h>
#include <stdint.h>

// *****************************************************************************
// ***   SdCard Class   ********************************************************
// *****************************************************************************
class SdCard
{
  public:
    static constexpr int CS_PIN = 10;
    static constexpr int MOSI_PIN = 11;
    static constexpr int SCLK_PIN = 12;
    static constexpr int MISO_PIN = 13;
    // Entries listed per folder at most(a bench listing, not a file browser)
    static constexpr uint32_t LIST_MAX = 40u;

    // *************************************************************************
    // ***   Public: Mount - mount the card, true if a card is mounted   *******
    // *************************************************************************
    // Again after a failure, so a card put in later is found(the `d` command).
    static bool Mount(void);

    // *************************************************************************
    // ***   Public: IsMounted   ***********************************************
    // *************************************************************************
    static bool IsMounted(void);

    // *************************************************************************
    // ***   Public: PrintInfo - "SD: SDHC, 15193 MB" or "SD: no card"   *******
    // *************************************************************************
    static void PrintInfo(Print& out);

    // *************************************************************************
    // ***   Public: PrintList - the root folder and /Scripts   ***************
    // *************************************************************************
    static void PrintList(Print& out);
};

#endif
