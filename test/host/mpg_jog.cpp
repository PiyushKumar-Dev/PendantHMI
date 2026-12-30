//******************************************************************************
//  @file mpg_jog.cpp
//
//  @details Host test: Logic/MpgJog, the handwheel jog of the MPG page
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Built by run.sh under ASan/UBSan, warnings as errors. A fake machine
//  records every jog; the expected numbers are worked out from the 3.5"
//  pendant's DirectControlScr arithmetic.
//
//******************************************************************************
#include <cstdio>
#include <cstdlib>
#include "MpgJog.h"

static int failures = 0;
#define CHECK(c) do { if(!(c)) { printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while(0)

// *****************************************************************************
// ***   Fake machine   ********************************************************
// *****************************************************************************
struct Fake : public IJogMachine
{
  struct JogCall
  {
    uint8_t axis;
    int32_t distance;
    uint32_t feed_x100;
  };
  JogCall jog[64] = {};
  uint32_t jogs = 0u;
  bool fail = false;
  bool lathe = false;
  uint32_t max_feed_x100 = 0u;   // 0: not known
  int32_t scaler = 1000;
  uint8_t rotary_axis = 0xFFu;

  virtual Result Jog(uint8_t axis, int32_t distance, uint32_t feed_x100)
  {
    if(jogs < 64u)
    {
      jog[jogs].axis = axis;
      jog[jogs].distance = distance;
      jog[jogs].feed_x100 = feed_x100;
    }
    jogs++;
    return fail ? Result(Result::ERR_BUSY) : Result(Result::RESULT_OK);
  }
  virtual uint32_t GetAxisMaxFeedX100(uint8_t axis) {(void)axis; return max_feed_x100;}
  virtual int32_t GetReportUnitsScaler(uint8_t axis) {(void)axis; return scaler;}
  virtual bool IsRotaryAxis(uint8_t axis) {return axis == rotary_axis;}
  virtual bool IsLathe(void) {return lathe;}
};

static constexpr uint32_t NONE = MpgJog::AXIS_CNT;
static constexpr uint32_t T = 100u;   // timer period, ms

// *****************************************************************************
// ***   Tests   ***************************************************************
// *****************************************************************************
static void TestNoAxisNoPass(void)
{
  Fake m;
  MpgJog j;
  // No axis picked: clicks go nowhere
  CHECK(j.Tick(m, NONE, 10, false, 5, true, 50u, T).IsGood());
  CHECK(m.jogs == 0u);
  // Not passed: nothing, even with an axis
  CHECK(j.Tick(m, 2u, 10, false, 5, false, 50u, T).IsGood());
  CHECK(m.jogs == 0u);
  CHECK(j.GetPending(2u) == 0);
}

static void TestFeedAndDirection(void)
{
  Fake m;
  MpgJog j;
  // First click: new direction, 600 mm/min
  (void)j.Tick(m, 1u, 10, false, 3, true, 50u, T);
  CHECK(m.jogs == 1u);
  CHECK((m.jog[0].axis == 1u) && (m.jog[0].distance == 30) && (m.jog[0].feed_x100 == 60000u));
  CHECK(j.GetPending(1u) == 0);
  // Same direction: speed 50 clicks/s x scale 10 = 500 units/s -> x60/10
  (void)j.Tick(m, 1u, 10, false, 2, true, 50u, T);
  CHECK((m.jogs == 2u) && (m.jog[1].distance == 20) && (m.jog[1].feed_x100 == 50u * 10u * 60u / 10u));
  // Slow wheel: at least 20 clicks/s
  (void)j.Tick(m, 1u, 10, false, 1, true, 3u, T);
  CHECK((m.jogs == 3u) && (m.jog[2].feed_x100 == 20u * 10u * 60u / 10u));
  // Reverse: the fixed feed again
  (void)j.Tick(m, 1u, 10, false, -4, true, 80u, T);
  CHECK((m.jogs == 4u) && (m.jog[3].distance == -40) && (m.jog[3].feed_x100 == 60000u));
  // Rotary axis: 21600 deg/min on a new direction
  m.rotary_axis = 3u;
  (void)j.Tick(m, 3u, 100, false, 1, true, 80u, T);
  CHECK((m.jogs == 5u) && (m.jog[4].axis == 3u) && (m.jog[4].feed_x100 == 2160000u));
  // Reset forgets the directions
  j.Reset();
  (void)j.Tick(m, 1u, 10, false, -1, true, 80u, T);
  CHECK((m.jogs == 6u) && (m.jog[5].feed_x100 == 60000u));
}

static void TestLathe(void)
{
  Fake m;
  m.lathe = true;
  MpgJog j;
  (void)j.Tick(m, 0u, 10, false, 2, true, 50u, T);
  CHECK((m.jogs == 1u) && (m.jog[0].distance == -20));
  (void)j.Tick(m, 2u, 10, false, 2, true, 50u, T);
  CHECK((m.jogs == 2u) && (m.jog[1].distance == 20));
  // Not a lathe: X not inverted
  m.lathe = false;
  (void)j.Tick(m, 0u, 10, false, 2, true, 50u, T);
  CHECK((m.jogs == 3u) && (m.jog[2].distance == 20));
}

static void TestPassStops(void)
{
  Fake m;
  MpgJog j;
  // Limited, so clicks stay pending
  m.max_feed_x100 = 10000u;   // 100 mm/min: 166 um per 100 ms
  (void)j.Tick(m, 0u, 100, true, 10, true, 50u, T);
  CHECK(m.jogs == 1u);
  CHECK(j.GetPending(0u) != 0);
  // The wheel is not passed any more: pending clicks dropped, no jog
  (void)j.Tick(m, 0u, 100, true, 0, false, 50u, T);
  CHECK(m.jogs == 1u);
  CHECK(j.GetPending(0u) == 0);
  (void)j.Tick(m, 0u, 100, true, 0, true, 50u, T);
  CHECK(m.jogs == 1u);
}

static void TestMatchLimits(void)
{
  Fake m;
  MpgJog j;
  // 100 mm/min, um: 10000 * 1000 * 100 / 6000000 = 166 um per tick
  m.max_feed_x100 = 10000u;
  // 10 clicks of 100 um: allowance 166 -> 1 click; pending kept at
  // 166 / 100 + 1 = 2, the rest dropped
  (void)j.Tick(m, 0u, 100, true, 10, true, 50u, T);
  CHECK((m.jogs == 1u) && (m.jog[0].distance == 100));
  CHECK(j.GetPending(0u) == 2);
  // Allowance 66 + 166 = 232(cap 266): 2 clicks
  (void)j.Tick(m, 0u, 100, true, 0, true, 50u, T);
  CHECK((m.jogs == 2u) && (m.jog[1].distance == 200));
  CHECK(j.GetPending(0u) == 0);
  // Negative the same
  (void)j.Tick(m, 0u, 100, true, -10, true, 50u, T);
  CHECK((m.jogs == 3u) && (m.jog[2].distance == -100));
  CHECK(j.GetPending(0u) == -2);
  // Option off: everything at once
  MpgJog k;
  Fake n;
  n.max_feed_x100 = 10000u;
  (void)k.Tick(n, 0u, 100, false, 10, true, 50u, T);
  CHECK((n.jogs == 1u) && (n.jog[0].distance == 1000) && (k.GetPending(0u) == 0));
  // Rate not known yet: not limited
  MpgJog l;
  Fake o;
  (void)l.Tick(o, 0u, 100, true, 10, true, 50u, T);
  CHECK((o.jogs == 1u) && (o.jog[0].distance == 1000));
  // Big step on a slow axis still moves: allowance builds up to one click
  MpgJog q;
  Fake p;
  p.max_feed_x100 = 10000u;
  (void)q.Tick(p, 0u, 1000, true, 1, true, 50u, T);   // 166 < 1000: no jog yet
  CHECK(p.jogs == 0u);
  for(uint32_t i = 0u; i < 6u; i++) (void)q.Tick(p, 0u, 1000, true, 0, true, 50u, T);
  CHECK((p.jogs == 1u) && (p.jog[0].distance == 1000));
}

static void TestOverflow(void)
{
  // Imperial, fast axis: the product needs 64 bits
  Fake m;
  MpgJog j;
  m.max_feed_x100 = 3000000u;   // 30000 units/min
  m.scaler = 10000;
  (void)j.Tick(m, 0u, 10, true, 1000, true, 50u, T);
  // 3000000 * 10000 * 100 / 6000000 = 500000 units per tick: all 1000 clicks fit
  CHECK((m.jogs == 1u) && (m.jog[0].distance == 10000));
}

static void TestFailureDrops(void)
{
  Fake m;
  m.fail = true;
  m.max_feed_x100 = 10000u;
  MpgJog j;
  (void)j.Tick(m, 0u, 100, true, 10, true, 50u, T);
  CHECK(m.jogs == 1u);
  CHECK(j.GetPending(0u) == 0);
}

static void TestOneAxisPerTick(void)
{
  Fake m;
  m.max_feed_x100 = 10000u;
  MpgJog j;
  // X left pending, then Y picked: X goes first, Y waits a tick
  (void)j.Tick(m, 0u, 100, true, 10, true, 50u, T);
  CHECK(j.GetPending(0u) == 2);
  (void)j.Tick(m, 1u, 100, true, 1, true, 50u, T);
  CHECK((m.jogs == 2u) && (m.jog[1].axis == 0u) && (m.jog[1].distance == 200));
  CHECK(j.GetPending(1u) == 1);
  (void)j.Tick(m, 1u, 100, true, 0, true, 50u, T);
  CHECK((m.jogs == 3u) && (m.jog[2].axis == 1u));
  // Only the picked axis is limited: X left pending moves all of it even
  // when the allowance is less
  Fake n;
  n.max_feed_x100 = 10000u;
  MpgJog k;
  (void)k.Tick(n, 0u, 100, true, 10, true, 50u, T);   // 100, allowance 66
  (void)k.Tick(n, 0u, 100, true, 10, true, 50u, T);   // 200, allowance 32
  CHECK((n.jogs == 2u) && (n.jog[1].distance == 200) && (k.GetPending(0u) == 2));
  (void)k.Tick(n, 1u, 100, true, 0, true, 50u, T);    // allowance 198: 1 click
  CHECK((n.jogs == 3u) && (n.jog[2].axis == 0u) && (n.jog[2].distance == 200));
}

// The wheel standing still doesn't save up distance: one period plus one click
static void TestAllowanceCap(void)
{
  Fake m;
  m.max_feed_x100 = 10000u;   // 166 um per tick
  MpgJog j;
  for(uint32_t i = 0u; i < 10u; i++) (void)j.Tick(m, 0u, 100, true, 0, true, 50u, T);
  CHECK(m.jogs == 0u);
  (void)j.Tick(m, 0u, 100, true, 10, true, 50u, T);   // allowance 266: 2 clicks
  CHECK((m.jogs == 1u) && (m.jog[0].distance == 200));
}

static void TestClickSpeed(void)
{
  ClickSpeed s;
  s.Add(10, 1000u);    // first batch: from 0
  CHECK(s.Get() == 1000u / 100u);
  s.Add(-10, 1100u);   // 10 clicks in 100 ms
  CHECK(s.Get() == 100u);
  s.Add(0, 5000u);     // no clicks: unchanged
  CHECK(s.Get() == 100u);
  s.Add(5, 5000u);     // 3900 ms for 5 clicks: 780 ms per click
  CHECK(s.Get() == 1u);
  s.Add(5, 5000u);     // 0 ms: 1 ms per click
  CHECK(s.Get() == 1000u);
  // Wrap of the time
  ClickSpeed w;
  w.Add(1, 0xFFFFFF00u);
  w.Add(2, 0x00000064u);   // 0x164 = 356 ms for 2 clicks
  CHECK(w.Get() == 1000u / 178u);
}

// Random: pending never grows past the limit and no jog is sent while the
// wheel isn't passed or no axis is picked
static void TestRandom(uint32_t seed)
{
  srand(seed);
  Fake m;
  MpgJog j;
  for(uint32_t step = 0u; step < 20000u; step++)
  {
    m.jogs = 0u;
    m.fail = ((rand() % 20) == 0);
    m.max_feed_x100 = (rand() % 3 == 0) ? 0u : (uint32_t)(rand() % 300000);
    uint32_t axis = (uint32_t)(rand() % 7);
    int32_t scale = (rand() % 2) ? 1 : ((rand() % 2) ? 100 : 1000);
    bool match = (rand() % 2) != 0;
    bool passed = (rand() % 5) != 0;
    int32_t clicks = (rand() % 41) - 20;
    (void)j.Tick(m, axis, scale, match, clicks, passed, (uint32_t)(rand() % 500), T);
    CHECK(m.jogs <= 1u);
    if(!passed) CHECK(m.jogs == 0u);
    if(!passed)
    {
      for(uint32_t a = 0u; a < MpgJog::AXIS_CNT; a++) CHECK(j.GetPending(a) == 0);
    }
    if(m.jogs == 1u) CHECK(m.jog[0].distance != 0);
    if(m.fail && (m.jogs == 1u)) CHECK(j.GetPending(m.jog[0].axis) == 0);
  }
}

// *****************************************************************************
// ***   main   ****************************************************************
// *****************************************************************************
int main(int argc, char** argv)
{
  uint32_t seed = (argc > 1) ? (uint32_t)strtoul(argv[1], nullptr, 0) : 1u;
  TestNoAxisNoPass();
  TestFeedAndDirection();
  TestLathe();
  TestPassStops();
  TestMatchLimits();
  TestOverflow();
  TestFailureDrops();
  TestOneAxisPerTick();
  TestAllowanceCap();
  TestClickSpeed();
  TestRandom(seed);
  if(failures == 0)
  {
    printf("mpg_jog: all checks passed (seed %u)\n", (unsigned)seed);
    return 0;
  }
  printf("mpg_jog: %d checks FAILED (seed %u)\n", failures, (unsigned)seed);
  return 1;
}
