//******************************************************************************
//  @file Eeprom24.h
//
//  @details ESP32 port of DevCore: the 24xx EEPROM, emulated in ESP32 flash
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  SmartPendant's NVM keeps the settings in a 24xx256(32 kB, 64 byte pages)
//  with its own bank and record scheme(SmartPendant CLAUDE.md, "Settings /
//  NVM"). This class gives NVM.cpp the same Read/Write/GetSize/GetPageSize
//  over ESP-IDF's NVS, so NVM.cpp is used unchanged and keeps its tests.
//
//  Each EEPROM page that was ever written is one NVS blob("p<page>"), as
//  long as the highest byte written to it; the rest reads as 0xFF, like an
//  erased chip. NVM writes a 12 byte record at the start of a page, so a
//  blob is 12 bytes and the default 20 kB NVS partition holds all settings.
//  NVS commits a blob atomically: a power loss during a write leaves the old
//  or the new page, never a torn one(the real chip can tear; NVM handles
//  both).
//
//******************************************************************************

#ifndef Eeprom24_h
#define Eeprom24_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include "Framework/Result.h"

// *****************************************************************************
// ***   Eeprom24 Class - NVS backed   *****************************************
// *****************************************************************************
class Eeprom24
{
  public:
    // *************************************************************************
    // ***   Public: Constructor   *********************************************
    // *************************************************************************
    // The size and page of the chip SmartPendant uses(24xx256)
    explicit Eeprom24(uint32_t size = 0x8000u, uint32_t page_size = 64u) : size_bytes(size), page_size_bytes(page_size) {}

    // *************************************************************************
    // ***   Public: Init - open the NVS namespace   ***************************
    // *************************************************************************
    Result Init();

    // *************************************************************************
    // ***   Public: Read   ****************************************************
    // *************************************************************************
    Result Read(uint16_t addr, uint8_t* rx_buf_ptr, uint16_t size);

    // *************************************************************************
    // ***   Public: Write   ***************************************************
    // *************************************************************************
    Result Write(uint16_t addr, uint8_t* tx_buf_ptr, uint16_t size);

    // *************************************************************************
    // ***   Public: GetSize   *************************************************
    // *************************************************************************
    uint32_t GetSize() {return size_bytes;}

    // *************************************************************************
    // ***   Public: GetPageSize   *********************************************
    // *************************************************************************
    uint32_t GetPageSize() {return page_size_bytes;}

  private:
    // Largest page this class handles
    static constexpr uint32_t MAX_PAGE_SIZE = 64u;
    // Size of the emulated chip in bytes
    uint32_t size_bytes;
    // Page size in bytes
    uint32_t page_size_bytes;
    // NVS handle, 0 until Init() succeeded
    uint32_t nvs = 0u;

    // *************************************************************************
    // ***   Private: ReadPage - a whole page, 0xFF where never written   ******
    // *************************************************************************
    Result ReadPage(uint32_t page, uint8_t* buf, uint32_t* len);

    // *************************************************************************
    // ***   Private: Constructors and assign operator - prevent copying   *****
    // *************************************************************************
    Eeprom24(const Eeprom24&);
    Eeprom24& operator=(const Eeprom24);
};

#endif
