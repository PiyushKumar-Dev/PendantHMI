//******************************************************************************
//  @file keys.cpp
//
//  @details Host test: Ui/Keys, the pendant buttons P1-P7 as the 3.5"
//           pendant's button events
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Built by run.sh under ASan/UBSan, warnings as errors. Snapshots are made
//  by hand as PanelLinkCore gives them; a random test checks the event rules
//  against a model of the buttons.
//
//******************************************************************************
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Keys.h"

static int failures = 0;
#define CHECK(c) do { if(!(c)) { printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while(0)

// *****************************************************************************
// ***   Random numbers(xorshift)   ********************************************
// *****************************************************************************
static uint32_t rng = 1u;
static uint32_t Rand(uint32_t n)
{
  rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
  return rng % n;
}

// *****************************************************************************
// ***   Helpers   *************************************************************
// *****************************************************************************
static PanelLinkCore::Snapshot Up(void)
{
  PanelLinkCore::Snapshot s = {};
  s.up = true;
  s.seen = true;
  s.generation = 1u;
  return s;
}

// Sets a button level and press counter in both views
static void Set(PanelLinkCore::Snapshot& s, uint32_t key, bool level, uint8_t cnt)
{
  uint32_t bit = Keys::PanelBit(key);
  if(level)
  {
    s.confirmed.buttons |= (1u << bit);
  }
  else
  {
    s.confirmed.buttons &= ~(1u << bit);
  }
  s.confirmed.press_cnt[bit] = cnt;
  s.latest = s.confirmed;
}

struct Got
{
  Keys::Event ev[Keys::MAX_EVENTS];
  uint32_t n;
};

static Got Run(Keys& k, const PanelLinkCore::Snapshot& s)
{
  Got g = {};
  g.n = k.Update(s, g.ev, Keys::MAX_EVENTS);
  return g;
}

static bool Is(const Got& g, uint32_t i, uint32_t key, bool state, bool cancel = false)
{
  return (i < g.n) && (g.ev[i].key == key) && (g.ev[i].state == state) && (g.ev[i].cancel == cancel);
}

// *****************************************************************************
// ***   Tests   ***************************************************************
// *****************************************************************************
static void TestMap(void)
{
  static const uint32_t expect[Keys::KEY_MAX] =
  {
    PANEL_BTN_P1, PANEL_BTN_P2, PANEL_BTN_P3, PANEL_BTN_P4, PANEL_BTN_P5, PANEL_BTN_P6, PANEL_BTN_P7
  };
  for(uint32_t i = 0u; i < Keys::KEY_MAX; i++)
  {
    CHECK(Keys::PanelBit(i) == expect[i]);
    CHECK(strcmp(Keys::Name(i), "?") != 0);
  }
  CHECK(Keys::PanelBit(Keys::KEY_MAX) == PANEL_BTN_COUNT);
  CHECK(strcmp(Keys::Name(Keys::KEY_LEFT), "Face Left") == 0);
  CHECK(strcmp(Keys::Name(Keys::KEY_USR), "USR") == 0);
  CHECK(Keys::KM_ALL == 0x7Fu);
}

static void TestBaselineAndPress(void)
{
  Keys k;
  PanelLinkCore::Snapshot s = Up();
  // Held with a count at the first frame: baseline, no event
  Set(s, Keys::KEY_LEFT, true, 7u);
  CHECK(Run(k, s).n == 0u);
  // Its release gives nothing: it was never pressed for us
  Set(s, Keys::KEY_LEFT, false, 7u);
  CHECK(Run(k, s).n == 0u);
  // A press, held
  Set(s, Keys::KEY_LEFT, true, 8u);
  Got g = Run(k, s);
  CHECK((g.n == 1u) && Is(g, 0u, Keys::KEY_LEFT, true));
  CHECK(k.IsHeld(Keys::KEY_LEFT));
  // Still held: nothing
  CHECK(Run(k, s).n == 0u);
  // Released
  Set(s, Keys::KEY_LEFT, false, 8u);
  g = Run(k, s);
  CHECK((g.n == 1u) && Is(g, 0u, Keys::KEY_LEFT, false));
  CHECK(!k.IsHeld(Keys::KEY_LEFT));
}

static void TestQuickClicks(void)
{
  Keys k;
  PanelLinkCore::Snapshot s = Up();
  CHECK(Run(k, s).n == 0u);
  // Pressed and released between two reads
  Set(s, Keys::KEY_USR, false, 1u);
  Got g = Run(k, s);
  CHECK((g.n == 2u) && Is(g, 0u, Keys::KEY_USR, true) && Is(g, 1u, Keys::KEY_USR, false));
  // Two clicks
  Set(s, Keys::KEY_USR, false, 3u);
  g = Run(k, s);
  CHECK((g.n == 4u) && Is(g, 0u, Keys::KEY_USR, true) && Is(g, 1u, Keys::KEY_USR, false) &&
        Is(g, 2u, Keys::KEY_USR, true) && Is(g, 3u, Keys::KEY_USR, false));
  // Two presses, the second held
  Set(s, Keys::KEY_USR, true, 5u);
  g = Run(k, s);
  CHECK((g.n == 3u) && Is(g, 0u, Keys::KEY_USR, true) && Is(g, 1u, Keys::KEY_USR, false) &&
        Is(g, 2u, Keys::KEY_USR, true));
  CHECK(k.IsHeld(Keys::KEY_USR));
  // Released and pressed again between two reads, held
  Set(s, Keys::KEY_USR, true, 6u);
  g = Run(k, s);
  CHECK((g.n == 2u) && Is(g, 0u, Keys::KEY_USR, false) && Is(g, 1u, Keys::KEY_USR, true));
  // A counter that jumps far: at most MAX_CLICKS presses
  Set(s, Keys::KEY_USR, false, 206u);
  g = Run(k, s);
  CHECK(g.n == 1u + 2u * Keys::MAX_CLICKS);
  CHECK(Is(g, 0u, Keys::KEY_USR, false));
  // Wrap of the counter
  Set(s, Keys::KEY_USR, false, 255u);
  (void)Run(k, s);
  Set(s, Keys::KEY_USR, false, 0u);
  g = Run(k, s);
  CHECK((g.n == 2u) && Is(g, 0u, Keys::KEY_USR, true) && Is(g, 1u, Keys::KEY_USR, false));
}

// A press only in the newest frame(not confirmed yet) is no press
static void TestConfirmedOnly(void)
{
  Keys k;
  PanelLinkCore::Snapshot s = Up();
  CHECK(Run(k, s).n == 0u);
  uint32_t bit = Keys::PanelBit(Keys::KEY_LEFT);
  s.latest.buttons |= (1u << bit);
  s.latest.press_cnt[bit] = 1u;
  CHECK(Run(k, s).n == 0u);
  // Confirmed by the next frame
  s.confirmed = s.latest;
  Got g = Run(k, s);
  CHECK((g.n == 1u) && Is(g, 0u, Keys::KEY_LEFT, true));
  // Released in the newest frame only: still held
  s.latest.buttons &= ~(1u << bit);
  CHECK(Run(k, s).n == 0u);
  CHECK(k.IsHeld(Keys::KEY_LEFT));
  s.confirmed = s.latest;
  g = Run(k, s);
  CHECK((g.n == 1u) && Is(g, 0u, Keys::KEY_LEFT, false));
}

static void TestOtherButtonsIgnored(void)
{
  Keys k;
  PanelLinkCore::Snapshot s = Up();
  CHECK(Run(k, s).n == 0u);
  // Every panel button that is not P1-P7
  for(uint32_t b = 0u; b < PANEL_BTN_P1; b++)
  {
    s.confirmed.buttons |= (1u << b);
    s.confirmed.press_cnt[b] = (uint8_t)(s.confirmed.press_cnt[b] + 1u);
  }
  s.latest = s.confirmed;
  CHECK(Run(k, s).n == 0u);
}

static void TestFailClosed(void)
{
  Keys k;
  PanelLinkCore::Snapshot s = Up();
  CHECK(Run(k, s).n == 0u);
  Set(s, Keys::KEY_RIGHT, true, 1u);
  CHECK(Run(k, s).n == 1u);
  // Link lost while held: cancelled
  s.up = false;
  Got g = Run(k, s);
  CHECK((g.n == 1u) && Is(g, 0u, Keys::KEY_RIGHT, false, true));
  CHECK(!k.IsHeld(Keys::KEY_RIGHT));
  CHECK(Run(k, s).n == 0u);
  // Presses during the outage, link back: a baseline, no event
  Set(s, Keys::KEY_RIGHT, false, 9u);
  s.up = true;
  s.generation = 2u;
  CHECK(Run(k, s).n == 0u);
  Set(s, Keys::KEY_RIGHT, false, 10u);
  CHECK(Run(k, s).n == 2u);

  // Another generation without a LOST frame seen: cancel and baseline
  Set(s, Keys::KEY_LEFT_DOWN, true, 1u);
  CHECK(Run(k, s).n == 1u);
  s.generation = 3u;
  Set(s, Keys::KEY_LEFT_DOWN, true, 2u);
  g = Run(k, s);
  CHECK((g.n == 1u) && Is(g, 0u, Keys::KEY_LEFT_DOWN, false, true));
  CHECK(Run(k, s).n == 0u);

  // Settling(either view): cancel, no events
  for(uint32_t view = 0u; view < 2u; view++)
  {
    Keys kk;
    PanelLinkCore::Snapshot t = Up();
    CHECK(Run(kk, t).n == 0u);
    Set(t, Keys::KEY_RIGHT_UP, true, 1u);
    CHECK(Run(kk, t).n == 1u);
    if(view == 0u) t.latest.flags = PANEL_FLAG_STARTUP;
    else t.confirmed.flags = PANEL_FLAG_STARTUP;
    g = Run(kk, t);
    CHECK((g.n == 1u) && Is(g, 0u, Keys::KEY_RIGHT_UP, false, true));
    Set(t, Keys::KEY_RIGHT_UP, false, 3u);
    if(view == 0u) t.latest.flags = PANEL_FLAG_STARTUP;
    else t.confirmed.flags = PANEL_FLAG_STARTUP;
    CHECK(Run(kk, t).n == 0u);
    // Settled: baseline first
    t.latest.flags = 0u;
    t.confirmed.flags = 0u;
    CHECK(Run(kk, t).n == 0u);
  }

  // An input fault(the missing MCP23017) does not stop the buttons, and a
  // held button stays held through it
  Keys kf;
  PanelLinkCore::Snapshot t = Up();
  t.latest.flags = PANEL_FLAG_INPUT_FAULT;
  t.confirmed.flags = PANEL_FLAG_INPUT_FAULT;
  CHECK(Run(kf, t).n == 0u);
  Set(t, Keys::KEY_RIGHT, true, 1u);
  t.latest.flags = PANEL_FLAG_INPUT_FAULT;
  t.confirmed.flags = PANEL_FLAG_INPUT_FAULT;
  g = Run(kf, t);
  CHECK((g.n == 1u) && Is(g, 0u, Keys::KEY_RIGHT, true));
  t.latest.flags = 0u;
  t.confirmed.flags = 0u;
  CHECK(Run(kf, t).n == 0u);
  Set(t, Keys::KEY_RIGHT, false, 1u);
  g = Run(kf, t);
  CHECK((g.n == 1u) && Is(g, 0u, Keys::KEY_RIGHT, false));
}

static void TestRoom(void)
{
  Keys k;
  PanelLinkCore::Snapshot s = Up();
  CHECK(Run(k, s).n == 0u);
  for(uint32_t i = 0u; i < Keys::KEY_MAX; i++) Set(s, i, false, 2u);
  Keys::Event ev[3];
  CHECK(k.Update(s, ev, 3u) == 3u);
  CHECK(k.Update(s, nullptr, 0u) == 0u);
}

// Random: a model of seven buttons pressed and released at random, read by
// frames now and then, with link losses. Events per key must alternate
// press/release(a cancel ends a press), and with the link up and every
// change read, every real press gives exactly one press event.
static void TestRandom(uint32_t seed)
{
  rng = seed;
  Keys k;
  PanelLinkCore::Snapshot s = Up();
  bool level[Keys::KEY_MAX] = {false};
  uint8_t cnt[Keys::KEY_MAX] = {0u};
  bool shown[Keys::KEY_MAX] = {false};
  uint32_t real_presses = 0u;
  uint32_t press_events = 0u;
  bool clean = true;   // link up all the time and no change missed
  for(uint32_t step = 0u; step < 20000u; step++)
  {
    // Changes before the next read: one, or several(missed by the reader)
    uint32_t changes = (Rand(10u) == 0u) ? Rand(4u) : 1u;
    if(changes != 1u) clean = false;
    for(uint32_t c = 0u; c < changes; c++)
    {
      uint32_t key = Rand(Keys::KEY_MAX);
      level[key] = !level[key];
      if(level[key])
      {
        cnt[key]++;
        real_presses++;
      }
    }
    for(uint32_t i = 0u; i < Keys::KEY_MAX; i++) Set(s, i, level[i], cnt[i]);
    if(Rand(500u) == 0u)
    {
      s.up = !s.up;
      if(s.up) s.generation++;
      clean = false;
    }
    Got g = Run(k, s);
    for(uint32_t e = 0u; e < g.n; e++)
    {
      uint32_t key = g.ev[e].key;
      CHECK(key < Keys::KEY_MAX);
      if(key >= Keys::KEY_MAX) continue;
      if(g.ev[e].state)
      {
        CHECK(!shown[key]);
        CHECK(!g.ev[e].cancel);
        CHECK(s.up);
        shown[key] = true;
        press_events++;
      }
      else
      {
        CHECK(shown[key]);
        // A cancel only when the inputs can't be used
        if(g.ev[e].cancel) CHECK(!s.up);
        shown[key] = false;
      }
    }
    for(uint32_t i = 0u; i < Keys::KEY_MAX; i++)
    {
      CHECK(shown[i] == k.IsHeld(i));
      // Held for us only while really held
      if(shown[i]) CHECK(level[i]);
    }
  }
  if(clean) CHECK(press_events == real_presses);
  CHECK(press_events <= real_presses);
  // Presses during a link loss are dropped: only "some came through" here,
  // TestExact() checks the count
  CHECK(press_events > 0u);
}

// Every change read, link always up: presses match exactly
static void TestExact(uint32_t seed)
{
  rng = seed;
  Keys k;
  PanelLinkCore::Snapshot s = Up();
  CHECK(Run(k, s).n == 0u);
  bool level[Keys::KEY_MAX] = {false};
  uint8_t cnt[Keys::KEY_MAX] = {0u};
  uint32_t presses[Keys::KEY_MAX] = {0u};
  uint32_t events[Keys::KEY_MAX] = {0u};
  for(uint32_t step = 0u; step < 20000u; step++)
  {
    uint32_t key = Rand(Keys::KEY_MAX);
    level[key] = !level[key];
    if(level[key])
    {
      cnt[key]++;
      presses[key]++;
    }
    Set(s, key, level[key], cnt[key]);
    Got g = Run(k, s);
    CHECK(g.n == 1u);
    CHECK(Is(g, 0u, key, level[key]));
    if((g.n == 1u) && g.ev[0].state) events[g.ev[0].key]++;
  }
  for(uint32_t i = 0u; i < Keys::KEY_MAX; i++) CHECK(presses[i] == events[i]);
}

// *****************************************************************************
// ***   main   ****************************************************************
// *****************************************************************************
int main(int argc, char** argv)
{
  uint32_t seed = (argc > 1) ? (uint32_t)strtoul(argv[1], nullptr, 0) : 12345u;
  if(seed == 0u) seed = 1u;
  TestMap();
  TestBaselineAndPress();
  TestQuickClicks();
  TestConfirmedOnly();
  TestOtherButtonsIgnored();
  TestFailClosed();
  TestRoom();
  TestExact(seed);
  TestRandom(seed);
  if(failures == 0)
  {
    printf("keys: all checks passed (seed %u)\n", (unsigned)seed);
    return 0;
  }
  printf("keys: %d checks FAILED (seed %u)\n", failures, (unsigned)seed);
  return 1;
}
