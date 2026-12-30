//******************************************************************************
//  @file SdCard.cpp
//
//  @details CrowPanel 7.0" (DIS08070H, revision V3.0): micro SD card slot,
//           source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Board/SdCard.h"
#include <SD.h>
#include <SPI.h>

// *****************************************************************************
// ***   Local data   **********************************************************
// *****************************************************************************
// The FSPI host: nothing else on the board uses it
static SPIClass sd_spi(FSPI);
static bool spi_started = false;
static bool mounted = false;

// *****************************************************************************
// ***   Public: Mount   *******************************************************
// *****************************************************************************
bool SdCard::Mount(void)
{
  if(!spi_started)
  {
    sd_spi.begin(SCLK_PIN, MISO_PIN, MOSI_PIN, CS_PIN);
    spi_started = true;
  }
  if(mounted && (SD.cardType() == CARD_NONE))
  {
    // The card was taken out
    SD.end();
    mounted = false;
  }
  if(!mounted)
  {
    // Library defaults: 4 MHz, mount point /sd, 5 files. Never format.
    mounted = SD.begin((uint8_t)CS_PIN, sd_spi, 4000000u, "/sd", 5u, false);
    if(mounted && (SD.cardType() == CARD_NONE))
    {
      SD.end();
      mounted = false;
    }
  }
  return mounted;
}

// *****************************************************************************
// ***   Public: IsMounted   ***************************************************
// *****************************************************************************
bool SdCard::IsMounted(void)
{
  return mounted;
}

// *****************************************************************************
// ***   Public: PrintInfo   ***************************************************
// *****************************************************************************
void SdCard::PrintInfo(Print& out)
{
  if(!mounted)
  {
    out.println("SD: no card(or not readable)");
  }
  else
  {
    const char* type = "unknown";
    sdcard_type_t t = SD.cardType();
    if(t == CARD_MMC) type = "MMC";
    else if(t == CARD_SD) type = "SD";
    else if(t == CARD_SDHC) type = "SDHC";
    else
    {
      ; // Do nothing - MISRA rule
    }
    out.printf("SD: %s, %lu MB, %lu MB used\n", type, (unsigned long)(SD.cardSize() / (1024u * 1024u)),
               (unsigned long)(SD.usedBytes() / (1024u * 1024u)));
  }
}

// *****************************************************************************
// ***   Private: list one folder   ********************************************
// *****************************************************************************
static void ListFolder(Print& out, const char* path)
{
  File dir = SD.open(path);
  if(!dir || !dir.isDirectory())
  {
    out.printf("  %s: not found\n", path);
  }
  else
  {
    out.printf("  %s:\n", path);
    uint32_t n = 0u;
    File f = dir.openNextFile();
    while(f && (n < SdCard::LIST_MAX))
    {
      if(f.isDirectory()) out.printf("    %s/\n", f.name());
      else out.printf("    %-32s %lu bytes\n", f.name(), (unsigned long)f.size());
      n++;
      f.close();
      f = dir.openNextFile();
    }
    if(f)
    {
      out.printf("    ... more than %lu entries\n", (unsigned long)SdCard::LIST_MAX);
      f.close();
    }
    else if(n == 0u)
    {
      out.println("    (empty)");
    }
    else
    {
      ; // Do nothing - MISRA rule
    }
  }
  if(dir) dir.close();
}

// *****************************************************************************
// ***   Public: PrintList   ***************************************************
// *****************************************************************************
void SdCard::PrintList(Print& out)
{
  (void)Mount();
  PrintInfo(out);
  if(mounted)
  {
    ListFolder(out, "/");
    // The pendant's scripts folder(SmartPendant: Scripts, .ms mill, .ls lathe)
    ListFolder(out, "/Scripts");
  }
}
