//******************************************************************************
//  @file Eeprom24.cpp
//
//  @details ESP32 port of DevCore: the 24xx EEPROM, emulated in ESP32 flash
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Eeprom24.h"
#include <cstdio>
#include <cstring>
#include <nvs.h>
#include <nvs_flash.h>

// NVS namespace of the emulated chip
static const char NVS_NAMESPACE[] = "eep24";

// *****************************************************************************
// ***   Public: Init   ********************************************************
// *****************************************************************************
Result Eeprom24::Init()
{
  Result result = Result::ERR_CANNOT_EXECUTE;
  // The Arduino core has started NVS already; again is harmless. A full or
  // old-format NVS partition is NOT erased here: settings are never thrown
  // away without the operator, NVM reports the read error instead.
  esp_err_t err = nvs_flash_init();
  if((err == ESP_OK) && (page_size_bytes <= MAX_PAGE_SIZE) && (page_size_bytes != 0u))
  {
    nvs_handle_t handle = 0u;
    if(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) == ESP_OK)
    {
      nvs = handle;
      result = Result::RESULT_OK;
    }
  }
  return result;
}

// *****************************************************************************
// ***   Private: ReadPage   ***************************************************
// *****************************************************************************
Result Eeprom24::ReadPage(uint32_t page, uint8_t* buf, uint32_t* len)
{
  Result result = Result::ERR_I2C_GENERAL;
  char key[16]; // NVS keys take up to 15 characters
  (void)snprintf(key, sizeof(key), "p%lu", (unsigned long)page);
  memset(buf, 0xFF, page_size_bytes);
  size_t size = page_size_bytes;
  esp_err_t err = nvs_get_blob((nvs_handle_t)nvs, key, buf, &size);
  if(err == ESP_OK)
  {
    *len = (uint32_t)size;
    result = Result::RESULT_OK;
  }
  else if(err == ESP_ERR_NVS_NOT_FOUND)
  {
    // Never written: erased
    *len = 0u;
    result = Result::RESULT_OK;
  }
  else
  {
    ; // Do nothing - MISRA rule: a read error
  }
  return result;
}

// *****************************************************************************
// ***   Public: Read   ********************************************************
// *****************************************************************************
Result Eeprom24::Read(uint16_t addr, uint8_t* rx_buf_ptr, uint16_t size)
{
  Result result = Result::RESULT_OK;
  if(rx_buf_ptr == nullptr) result = Result::ERR_NULL_PTR;
  else if(((uint32_t)addr + size) > size_bytes) result = Result::ERR_INVALID_SIZE;
  else if(nvs == 0u) result = Result::ERR_CANNOT_EXECUTE;
  else
  {
    uint8_t page_buf[MAX_PAGE_SIZE];
    uint32_t pos = addr;
    uint32_t left = size;
    while((left > 0u) && result.IsGood())
    {
      uint32_t offset = pos % page_size_bytes;
      uint32_t chunk = page_size_bytes - offset;
      if(chunk > left) chunk = left;
      uint32_t len = 0u;
      result = ReadPage(pos / page_size_bytes, page_buf, &len);
      if(result.IsGood())
      {
        memcpy(rx_buf_ptr, &page_buf[offset], chunk);
        rx_buf_ptr += chunk;
        pos += chunk;
        left -= chunk;
      }
    }
  }
  return result;
}

// *****************************************************************************
// ***   Public: Write   *******************************************************
// *****************************************************************************
Result Eeprom24::Write(uint16_t addr, uint8_t* tx_buf_ptr, uint16_t size)
{
  Result result = Result::RESULT_OK;
  if(tx_buf_ptr == nullptr) result = Result::ERR_NULL_PTR;
  else if(((uint32_t)addr + size) > size_bytes) result = Result::ERR_INVALID_SIZE;
  else if(nvs == 0u) result = Result::ERR_CANNOT_EXECUTE;
  else
  {
    uint8_t page_buf[MAX_PAGE_SIZE];
    uint32_t pos = addr;
    uint32_t left = size;
    while((left > 0u) && result.IsGood())
    {
      uint32_t page = pos / page_size_bytes;
      uint32_t offset = pos % page_size_bytes;
      uint32_t chunk = page_size_bytes - offset;
      if(chunk > left) chunk = left;
      uint32_t len = 0u;
      result = ReadPage(page, page_buf, &len);
      if(result.IsGood())
      {
        memcpy(&page_buf[offset], tx_buf_ptr, chunk);
        if(len < (offset + chunk)) len = offset + chunk;
        char key[16]; // NVS keys take up to 15 characters
        (void)snprintf(key, sizeof(key), "p%lu", (unsigned long)page);
        // One blob per page, committed at once: the page is written whole
        if((nvs_set_blob((nvs_handle_t)nvs, key, page_buf, len) != ESP_OK) ||
           (nvs_commit((nvs_handle_t)nvs) != ESP_OK))
        {
          result = Result::ERR_I2C_GENERAL;
        }
        tx_buf_ptr += chunk;
        pos += chunk;
        left -= chunk;
      }
    }
  }
  return result;
}
