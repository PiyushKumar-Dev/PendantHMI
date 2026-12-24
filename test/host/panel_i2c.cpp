//******************************************************************************
//  @file panel_i2c.cpp
//
//  @details Host test: the panel's real sender and I2C queue(PanelMCU
//           link.c, i2c_queue.c) -> simulated bus -> PanelI2cReader ->
//           PanelLinkCore
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Built by run.sh under ASan/UBSan, warnings as errors. The bus simulation
//  follows the panel target(PanelMCU board.c): a frame leaves the queue only
//  with a complete read; a read the ESP32 cuts short leaves it; a read the
//  panel completed can still fail on the ESP32 side(the frame is then lost).
//
//******************************************************************************
#include <cstdio>
#include <cstring>
extern "C"
{
#include "link.h"
#include "i2c_queue.h"
}
#include "PanelI2cReader.h"

static int failures = 0;
#define CHECK(c) do { if(!(c)) { printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while(0)

// *****************************************************************************
// ***   Random numbers(xorshift, own seed per test)   *************************
// *****************************************************************************
static uint32_t rng = 1u;
static uint32_t Rand(uint32_t n)
{
  rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
  return rng % n;
}

// *****************************************************************************
// ***   Simulated panel and bus   *********************************************
// *****************************************************************************
struct Bus
{
  i2cq_t queue;
  bool dead;              // nothing answers(wire pulled)
  uint32_t short_pct;     // reads the ESP32 cuts short, %
  uint32_t lost_pct;      // reads the panel completed, failed at the ESP32, %
  uint32_t lost;          // such reads made
  bool garbage_next;      // the next block has a LEN above the maximum
};

static uint32_t BusRead(void* ctx, uint8_t* buf, uint32_t len)
{
  Bus* b = static_cast<Bus*>(ctx);
  uint32_t got = 0u;
  if(!b->dead)
  {
    const uint8_t* block = i2cq_begin(&b->queue);
    uint32_t r = Rand(100u);
    if(b->garbage_next)
    {
      b->garbage_next = false;
      memset(buf, 0xFF, len);
      i2cq_end(&b->queue, 0u);
      got = len;
    }
    else if(r < b->short_pct)
    {
      i2cq_end(&b->queue, Rand(PANEL_I2C_BLOCK_SIZE));
    }
    else if(r < b->short_pct + b->lost_pct)
    {
      i2cq_end(&b->queue, PANEL_I2C_BLOCK_SIZE);
      b->lost++;
    }
    else
    {
      memcpy(buf, block, len);
      i2cq_end(&b->queue, PANEL_I2C_BLOCK_SIZE);
      got = len;
    }
  }
  return got;
}

// *****************************************************************************
// ***   Panel inputs: valid positions, a change now and then   *************
// *****************************************************************************
static void RandomInputs(panel_status_t* s)
{
  s->buttons = (uint16_t)(Rand(1u << PANEL_BTN_COUNT) & PANEL_BUTTONS_MASK);
  for(uint32_t i = 0u; i < PANEL_SEL_COUNT; i++)
  {
    s->sel[i] = (uint8_t)(1u + Rand(panel_sel_positions((uint8_t)i)));
  }
}

static bool SameInputs(const panel_status_t& a, const panel_status_t& b)
{
  return (a.buttons == b.buttons) && (memcmp(a.sel, b.sel, sizeof(a.sel)) == 0);
}

// *****************************************************************************
// ***   One run: the panel and the reader for `ms`, checking as it goes   ****
// *****************************************************************************
struct Result
{
  uint32_t up_ms;           // time the link was UP
  uint32_t settled_checks;  // checks of confirmed == input after a stable time
  uint32_t settled_bad;     // ... that failed
  uint32_t wrong_confirmed; // confirmed inputs the panel never had
};

static Result Run(uint32_t seed, uint32_t ms, Bus& bus, uint32_t change_ms, uint32_t stall_from, uint32_t stall_ms,
                  uint32_t dead_from, uint32_t dead_ms)
{
  Result res = {};
  link_t l;
  panel_status_t in = {};
  panel_hello_t h = {PANEL_PROTO_REVISION, 0u, 1u, 0u, 0x1234u, 0u};
  PanelLinkCore core;
  PanelI2cReader reader;
  uint8_t frame[PANEL_PROTO_MAX_FRAME];
  // Inputs the panel had, newest last(for "never had")
  static panel_status_t history[4096];
  uint32_t hist_n = 0u;
  uint32_t changed_ms = 0u;
  rng = seed;
  link_init(&l);
  i2cq_init(&bus.queue);
  core.Init();
  reader.Init(&core);
  RandomInputs(&in);
  history[hist_n++] = in;
  for(uint32_t t = 0u; t < ms; t++)
  {
    if((change_ms != 0u) && (Rand(change_ms) == 0u) && (hist_n < 4096u))
    {
      RandomInputs(&in);
      history[hist_n++] = in;
      changed_ms = t;
    }
    in.mpg_count = (int32_t)(t / 3u);
    // The panel: a frame whenever link_poll() gives one(board_tx_ready() is
    // always true under P5)
    size_t size = link_poll(&l, t, &in, &h, frame, sizeof(frame));
    if(size != 0u) (void)i2cq_push(&bus.queue, frame, size);
    bus.dead = (t >= dead_from) && (t < dead_from + dead_ms);
    // The ESP32: polls every tick unless stalled
    bool stalled = (t >= stall_from) && (t < stall_from + stall_ms);
    if(!stalled) reader.Poll(t, BusRead, &bus);
    const PanelLinkCore::Snapshot& s = core.Get();
    if(s.up)
    {
      res.up_ms++;
      // Each confirmed field: a value the panel had for it(PanelLinkCore
      // confirms field by field and buttons bit by bit, PROTOCOL.md 6.3, so the
      // set as a whole can mix two inputs during a fast change)
      // Buttons: per bit, as PanelLinkCore::Confirm() takes them
      for(uint32_t b = 0u; b < PANEL_BTN_COUNT; b++)
      {
        bool had = false;
        unsigned bit = ((unsigned)s.confirmed.buttons >> b) & 1u;
        for(uint32_t i = hist_n; (i > 0u) && !had; i--) had = ((((unsigned)history[i - 1u].buttons >> b) & 1u) == bit);
        if(!had) res.wrong_confirmed++;
      }
      for(uint32_t f = 0u; f < PANEL_SEL_COUNT; f++)
      {
        bool had = false;
        for(uint32_t i = hist_n; (i > 0u) && !had; i--) had = (s.confirmed.sel[f] == history[i - 1u].sel[f]);
        if(!had) res.wrong_confirmed++;
      }
      // Inputs stable for 60 ms: confirmed is the input
      if((uint32_t)(t - changed_ms) >= 60u && !stalled && !bus.dead)
      {
        res.settled_checks++;
        if(!SameInputs(s.confirmed, in)) res.settled_bad++;
      }
    }
  }
  CHECK(core.Get().rx.err_crc == 0u);
  CHECK(core.Get().rx.err_header == 0u);
  CHECK(core.Get().rx.bytes_skipped == 0u);
  return res;
}

// *****************************************************************************
// ***   Tests   ***************************************************************
// *****************************************************************************
static void CleanBus(void)
{
  Bus bus = {};
  Result r = Run(11u, 30000u, bus, 50u, 0u, 0u, 0u, 0u);
  // UP within the first 100 ms and from then on
  CHECK(r.up_ms >= 30000u - 100u);
  CHECK(r.settled_checks > 1000u && r.settled_bad == 0u);
  CHECK(r.wrong_confirmed == 0u);
  CHECK(bus.queue.dropped == 0u);
  printf("clean bus: UP %u of 30000 ms, %u settled checks, queue dropped %u\n", r.up_ms, r.settled_checks,
         (unsigned)bus.queue.dropped);
}

static void FaultyBus(void)
{
  for(uint32_t seed = 1u; seed <= 5u; seed++)
  {
    Bus bus = {};
    bus.short_pct = 5u;
    bus.lost_pct = 2u;
    Result r = Run(seed * 77u, 30000u, bus, 50u, 0u, 0u, 0u, 0u);
    CHECK(r.wrong_confirmed == 0u);
    CHECK(r.settled_bad == 0u);
    CHECK(r.up_ms >= 29000u);
    printf("faulty bus seed %u: UP %u ms, %u lost reads, settled %u, bad %u\n", seed, r.up_ms, bus.lost,
           r.settled_checks, r.settled_bad);
  }
}

static void DeadBusAndStall(void)
{
  // Wire pulled for 500 ms at 5 s: LOST, then UP again
  Bus bus = {};
  PanelLinkCore probe;
  Result r = Run(5u, 10000u, bus, 200u, 0u, 0u, 5000u, 500u);
  CHECK(r.up_ms <= 10000u - 500u + PanelLinkCore::TIMEOUT_MS);
  CHECK(r.up_ms >= 10000u - 500u - 300u);
  CHECK(r.wrong_confirmed == 0u);
  CHECK(r.settled_bad == 0u);
  printf("dead bus 500 ms: UP %u of 10000 ms\n", r.up_ms);
  // The ESP32 stalls 300 ms(a long screen redraw): the panel queue drops the
  // oldest frames, the link recovers
  Bus bus2 = {};
  Result r2 = Run(6u, 10000u, bus2, 200u, 5000u, 300u, 0u, 0u);
  CHECK(bus2.queue.dropped > 0u);
  CHECK(r2.wrong_confirmed == 0u && r2.settled_bad == 0u);
  CHECK(r2.up_ms >= 10000u - 300u - 300u);
  printf("reader stall 300 ms: UP %u of 10000 ms, queue dropped %u\n", r2.up_ms, (unsigned)bus2.queue.dropped);
  (void)probe;
}

static void BadBlocks(void)
{
  PanelLinkCore core;
  PanelI2cReader reader;
  Bus bus = {};
  core.Init();
  reader.Init(&core);
  i2cq_init(&bus.queue);
  // A block with LEN 0xFF: dropped, counted, nothing reaches the link
  bus.garbage_next = true;
  reader.Poll(0u, BusRead, &bus);
  CHECK(reader.GetStats().bad_len == 1u && reader.GetStats().frames == 0u);
  CHECK(core.Get().rx.err_crc == 0u && !core.Get().seen);
  // Empty queue: one read per poll, no more
  uint32_t before = reader.GetStats().reads;
  reader.Poll(PanelI2cReader::POLL_MS, BusRead, &bus);
  CHECK(reader.GetStats().reads == before + 1u);
  // Not due yet: no read
  reader.Poll(PanelI2cReader::POLL_MS + 1u, BusRead, &bus);
  CHECK(reader.GetStats().reads == before + 1u);
  // Dead bus: one failed read, counted
  bus.dead = true;
  reader.Poll(2u * PanelI2cReader::POLL_MS, BusRead, &bus);
  CHECK(reader.GetStats().read_errors == 1u);
  // A full queue is drained in one poll
  bus.dead = false;
  uint8_t f[10] = {0};
  for(uint32_t i = 0u; i < I2CQ_SLOTS; i++) CHECK(i2cq_push(&bus.queue, f, sizeof(f)));
  reader.Poll(3u * PanelI2cReader::POLL_MS, BusRead, &bus);
  CHECK(bus.queue.count == 0u && reader.GetStats().frames == I2CQ_SLOTS);
  CHECK(PanelI2cReader::MAX_READS > I2CQ_SLOTS);
  // No link or no read function: nothing happens
  PanelI2cReader idle;
  idle.Init(nullptr);
  idle.Poll(0u, BusRead, &bus);
  CHECK(idle.GetStats().reads == 0u);
  printf("bad blocks: ok\n");
}

int main(void)
{
  BadBlocks();
  CleanBus();
  FaultyBus();
  DeadBusAndStall();
  if(failures != 0)
  {
    printf("PendantHMI panel I2C tests: %d FAILED\n", failures);
    return 1;
  }
  printf("PendantHMI panel I2C tests passed\n");
  return 0;
}
