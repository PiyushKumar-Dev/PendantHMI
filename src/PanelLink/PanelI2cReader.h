//******************************************************************************
//  @file PanelI2cReader.h
//
//  @details Operator panel link over I2C: reads the panel's frame queue
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The ESP32 side of the I2C transport(SmartPendant docs/PROTOCOL.md section
//  8, panel pin map P5). The panel is an I2C target at PANEL_I2C_ADDRESS; each
//  read returns PANEL_I2C_BLOCK_SIZE bytes: [LEN][frame, LEN bytes][zeros].
//
//  Rules kept here:
//   - only a complete read counts: a short or failed read is dropped whole;
//   - a LEN above PANEL_PROTO_MAX_FRAME is dropped(not a block of the panel);
//   - after a frame, read again at once(drain the panel queue), at most
//     MAX_READS times per poll, then wait POLL_MS.
//  The frame bytes go to PanelLinkCore, which does the rest: CRC, sequence,
//  link state and the confirmed view.
//
//  No hardware and no RTOS: the bus read is a function given to Poll(), so
//  the host tests run this class against the real panel queue code.
//
//******************************************************************************
#ifndef PanelI2cReader_h
#define PanelI2cReader_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "PanelLinkCore.h"

// *****************************************************************************
// ***   PanelI2cReader Class   ************************************************
// *****************************************************************************
class PanelI2cReader
{
  public:
    // Time between polls. The panel sends a frame at most every 5 ms
    // (PANEL_STATUS_MIN_INTERVAL_MS), so a 5 ms poll keeps up.
    static constexpr uint32_t POLL_MS = 5u;
    // Reads per poll at most: the panel queue holds 4 frames, one more read
    // sees it empty
    static constexpr uint32_t MAX_READS = 5u;
    // Bus read of `len` bytes from the panel. Returns the bytes read: `len`
    // only if the whole read succeeded.
    typedef uint32_t (*ReadFn)(void* ctx, uint8_t* buf, uint32_t len);
    // Statistics, uint32_t: read by another task without a lock
    struct Stats
    {
      uint32_t reads;        // bus reads made
      uint32_t frames;       // blocks with a frame passed to PanelLinkCore
      uint32_t read_errors;  // reads that failed or came back short
      uint32_t bad_len;      // blocks with a LEN above PANEL_PROTO_MAX_FRAME
    };

    // *************************************************************************
    // ***   Public: Init - statistics zero, poll at the next call   ***********
    // *************************************************************************
    void Init(PanelLinkCore* core);

    // *************************************************************************
    // ***   Public: Poll - call every tick; reads when POLL_MS has passed   ***
    // *************************************************************************
    // Always calls PanelLinkCore::Check(), so the link timeout runs also while
    // the bus fails.
    void Poll(uint32_t now_ms, ReadFn read, void* ctx);

    // *************************************************************************
    // ***   Public: GetStats   ************************************************
    // *************************************************************************
    inline const Stats& GetStats(void) const {return stats;}

  private:
    // Link state the frames go to
    PanelLinkCore* link = nullptr;
    // One block as read from the bus
    uint8_t block[PANEL_I2C_BLOCK_SIZE] = {};
    // Time of the last poll
    uint32_t last_poll_ms = 0u;
    // No poll made yet: the first Poll() reads at once
    bool polled = false;
    // Statistics
    Stats stats = {};
};

#endif
