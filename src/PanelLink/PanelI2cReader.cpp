//******************************************************************************
//  @file PanelI2cReader.cpp
//
//  @details Operator panel link over I2C: reads the panel's frame queue
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "PanelI2cReader.h"

// *****************************************************************************
// ***   Public: Init   ********************************************************
// *****************************************************************************
void PanelI2cReader::Init(PanelLinkCore* core)
{
  link = core;
  stats = {};
  polled = false;
  last_poll_ms = 0u;
}

// *****************************************************************************
// ***   Public: Poll   ********************************************************
// *****************************************************************************
void PanelI2cReader::Poll(uint32_t now_ms, ReadFn read, void* ctx)
{
  if((link != nullptr) && (read != nullptr) && ((!polled) || ((uint32_t)(now_ms - last_poll_ms) >= POLL_MS)))
  {
    polled = true;
    last_poll_ms = now_ms;
    bool more = true;
    for(uint32_t i = 0u; (i < MAX_READS) && more; i++)
    {
      stats.reads++;
      uint32_t n = read(ctx, block, PANEL_I2C_BLOCK_SIZE);
      uint32_t len = block[0];
      if(n != PANEL_I2C_BLOCK_SIZE)
      {
        // Partly read: the panel keeps the frame for the next read
        stats.read_errors++;
        more = false;
      }
      else if(len == 0u)
      {
        more = false; // queue empty
      }
      else if(len > PANEL_PROTO_MAX_FRAME)
      {
        stats.bad_len++;
        more = false;
      }
      else
      {
        stats.frames++;
        link->Receive(&block[1], len, now_ms);
      }
    }
  }
  if(link != nullptr)
  {
    link->Check(now_ms);
  }
}
