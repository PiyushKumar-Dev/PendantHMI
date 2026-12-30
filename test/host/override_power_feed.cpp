//******************************************************************************
//  @file override_power_feed.cpp
//
//  @details Host test: Logic/OverrideKnob and Logic/PowerFeed, the OVERRIDE
//           and POWER FEED pages of the 7" pendant, against the real GrblComm
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Built by run.sh with SmartPendant's host stubs and the real GrblComm.cpp,
//  as program_stream.cpp. What goes to the controller is checked on the wire:
//  the real-time override bytes and the jog line.
//
//******************************************************************************
#include <cassert>
#include <cstdio>
#include <deque>
#include <string>
#include <vector>
#include "GrblComm.h"
#include "Logic/OverrideKnob.h"
#include "Logic/PowerFeed.h"

static int failures = 0;
#define CHECK(c) do { if(!(c)) { printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while(0)

// *****************************************************************************
// ***   Controller wire   *****************************************************
// *****************************************************************************
struct FakeUart : IUart {
  std::deque<uint8_t> incoming;
  std::vector<std::string> outgoing;
  Result Init() override { return Result::RESULT_OK; }
  Result SetBaudRate(uint32_t) override { return Result::RESULT_OK; }
  Result Read(uint8_t& byte) override {
    if(incoming.empty()) return Result::ERR_UART_EMPTY;
    byte = incoming.front(); incoming.pop_front(); return Result::RESULT_OK;
  }
  Result Write(uint8_t* data, uint32_t size) override {
    outgoing.emplace_back((const char*)data, size);
    return Result::RESULT_OK;
  }
  void line(const std::string& text) { incoming.insert(incoming.end(), text.begin(), text.end()); }
};

// *****************************************************************************
// ***   Rig: controller in control, Idle   ************************************
// *****************************************************************************
struct Rig {
  FakeUart wire;
  GrblComm comm;
  Rig() {
    comm.uart = &wire;
    comm.grbl_state = GrblComm::IDLE;
    comm.grbl_status = GrblComm::Status_OK;
    comm.grbl_mpgMode = true;
    comm.request_settings = false;
  }
  // Everything queued goes out; returns what was written
  std::vector<std::string> drain() {
    size_t first = wire.outgoing.size();
    while(!comm.messages.empty()) {
      memcpy(&comm.rcv_msg, comm.messages.front().data(), sizeof(comm.rcv_msg));
      comm.messages.pop_front();
      assert(comm.ProcessMessage().IsGood());
      wire.line("ok\n"); comm.PollSerial();
    }
    return std::vector<std::string>(wire.outgoing.begin() + (long)first, wire.outgoing.end());
  }
  void report(const std::string& fields) {
    RtosTick::now += 1u; comm.status_tx_timestamp = RtosTick::now;
    RtosTick::now += 1u; wire.line("<" + fields + ">\n"); comm.PollSerial();
  }
};

static std::string rt(uint8_t c) { return std::string(1, (char)c); }

// *****************************************************************************
// ***   OverrideKnob   ********************************************************
// *****************************************************************************
static void TestOverrideKnob(void) {
  // Nothing selected: clicks are not taken
  {
    Rig r;
    OverrideKnob k;
    k.Add(5, false, false);
    CHECK(k.GetFeed() == 0 && k.GetSpeed() == 0 && k.Tick(r.comm).IsGood() && r.drain().empty());
  }
  // Feed: coarse while more than 10 are left, then fine, one per tick
  {
    Rig r;
    OverrideKnob k;
    k.Add(23, true, false);
    std::vector<std::string> sent;
    for(int i = 0; i < 10; i++) { (void)k.Tick(r.comm); for(auto& s : r.drain()) sent.push_back(s); }
    CHECK((sent == std::vector<std::string>{rt(GrblComm::CMD_OVERRIDE_FEED_COARSE_PLUS), rt(GrblComm::CMD_OVERRIDE_FEED_COARSE_PLUS),
                                            rt(GrblComm::CMD_OVERRIDE_FEED_FINE_PLUS), rt(GrblComm::CMD_OVERRIDE_FEED_FINE_PLUS),
                                            rt(GrblComm::CMD_OVERRIDE_FEED_FINE_PLUS)}));
    CHECK(k.GetFeed() == 0);
    // Exactly 10: all fine
    k.Add(-10, true, false);
    (void)k.Tick(r.comm);
    CHECK(r.drain() == std::vector<std::string>{rt(GrblComm::CMD_OVERRIDE_FEED_FINE_MINUS)} && k.GetFeed() == -9);
    k.Add(-2, true, false);
    (void)k.Tick(r.comm);
    CHECK(r.drain() == std::vector<std::string>{rt(GrblComm::CMD_OVERRIDE_FEED_COARSE_MINUS)} && k.GetFeed() == -1);
    // Exactly +10: fine too
    k.Clear();
    k.Add(10, true, false);
    (void)k.Tick(r.comm);
    CHECK(r.drain() == std::vector<std::string>{rt(GrblComm::CMD_OVERRIDE_FEED_FINE_PLUS)} && k.GetFeed() == 9);
  }
  // Speed, and both in one tick
  {
    Rig r;
    OverrideKnob k;
    k.Add(11, false, true);
    (void)k.Tick(r.comm);
    CHECK(r.drain() == std::vector<std::string>{rt(GrblComm::CMD_OVERRIDE_SPINDLE_COARSE_PLUS)} && k.GetSpeed() == 1);
    (void)k.Tick(r.comm);
    CHECK(r.drain() == std::vector<std::string>{rt(GrblComm::CMD_OVERRIDE_SPINDLE_FINE_PLUS)} && k.GetSpeed() == 0);
    k.Add(-12, false, true);
    (void)k.Tick(r.comm);
    CHECK(r.drain() == std::vector<std::string>{rt(GrblComm::CMD_OVERRIDE_SPINDLE_COARSE_MINUS)} && k.GetSpeed() == -2);
    (void)k.Tick(r.comm);
    CHECK(r.drain() == std::vector<std::string>{rt(GrblComm::CMD_OVERRIDE_SPINDLE_FINE_MINUS)} && k.GetSpeed() == -1);
    k.Clear();
    k.Add(3, true, true);
    (void)k.Tick(r.comm);
    // Real-time commands go to the front of the queue: the later one first
    CHECK((r.drain() == std::vector<std::string>{rt(GrblComm::CMD_OVERRIDE_SPINDLE_FINE_PLUS), rt(GrblComm::CMD_OVERRIDE_FEED_FINE_PLUS)}));
    // Clear drops what is left
    k.Clear();
    (void)k.Tick(r.comm);
    CHECK(r.drain().empty() && k.GetFeed() == 0 && k.GetSpeed() == 0);
  }
}

// *****************************************************************************
// ***   PowerFeed   ***********************************************************
// *****************************************************************************
static void TestPowerFeed(void) {
  // Setup: targets at the positions, feed 300, scale 0.01 mm
  {
    Rig r;
    r.report("Idle|WPos:1.000,-2.500,3.250");
    PowerFeed p;
    p.OnKnob(50);
    p.SetScale(2u);
    p.Setup(r.comm);
    CHECK(p.GetTarget(0) == 1000 && p.GetTarget(1) == -2500 && p.GetTarget(2) == 3250 && p.GetFeed() == 300 && p.GetScale() == 10);
    CHECK(p.GetDifference(r.comm, 0) == 0 && p.GetDifference(r.comm, 2) == 0 && p.GetAxis() == PowerFeed::AXIS_CNT);
    // Knob with nothing selected: the feed, 1..10000
    p.OnKnob(-1000);
    CHECK(p.GetFeed() == 1);
    p.OnKnob(20000);
    CHECK(p.GetFeed() == 10000);
    p.OnKnob(-9700);
    CHECK(p.GetFeed() == 300 && p.GetTarget(0) == 1000);
    // Axis selected: its target by the scale
    p.SelectAxis(0u);
    p.OnKnob(3);
    CHECK(p.GetTarget(0) == 1030 && p.GetDifference(r.comm, 0) == 30 && p.GetFeed() == 300);
    p.SetScale(0u);
    p.OnKnob(-5);
    CHECK(p.GetTarget(0) == 1025 && p.GetScale() == 1);
    p.SetScale(2u);
    p.OnKnob(1);
    CHECK(p.GetTarget(0) == 1125 && p.GetScale() == 100);
    p.SetScale(7u);
    CHECK(p.GetScale() == 100);
    p.SelectAxis(2u);
    p.OnKnob(-10);
    CHECK(p.GetTarget(2) == 2250 && p.GetTarget(0) == 1125);
    // Go: one absolute jog to X, Y, Z at the feed
    p.SelectAxis(99u);
    CHECK(p.GetAxis() == PowerFeed::AXIS_CNT);
    p.OnKnob(-50);
    CHECK(p.Go(r.comm).IsGood());
    CHECK(r.drain() == std::vector<std::string>{"$J=G21G90X1.125Y-2.500Z2.250F250.00\r"});
    // Current in IDLE: the selected target only
    p.SelectAxis(0u);
    CHECK(p.Current(r.comm).IsGood() && p.GetTarget(0) == 1000 && p.GetTarget(2) == 2250);
    // Nothing selected: Current changes nothing
    p.SelectAxis(PowerFeed::AXIS_CNT);
    CHECK(p.Current(r.comm).IsGood() && p.GetTarget(2) == 2250);
    // Not IDLE: neither is handled(the frame's buttons)
    r.report("Run|WPos:1.000,-2.500,3.250");
    p.SelectAxis(2u);
    CHECK(p.Go(r.comm) == Result::ERR_UNHANDLED_REQUEST && p.Current(r.comm) == Result::ERR_UNHANDLED_REQUEST);
    CHECK(r.drain().empty() && p.GetTarget(2) == 2250);
  }
  // Not in control: Go sends nothing(GrblComm refuses)
  {
    Rig r;
    r.report("Idle|WPos:0,0,0");
    r.comm.grbl_mpgMode = false;
    PowerFeed p;
    p.Setup(r.comm);
    p.SelectAxis(0u);
    p.OnKnob(10);
    (void)p.Go(r.comm);
    CHECK(r.drain().empty());
  }
  // The end of a jog sets every target to its position; other changes don't
  {
    Rig r;
    r.report("Idle|WPos:0,0,0");
    PowerFeed p;
    p.Setup(r.comm);
    p.Tick(r.comm);
    p.SelectAxis(1u);
    p.OnKnob(7);
    r.report("Jog|WPos:0,0.050,0");
    p.Tick(r.comm);
    CHECK(p.GetTarget(1) == 70);
    r.report("Idle|WPos:0,0.069,0");
    p.Tick(r.comm);
    CHECK(p.GetTarget(1) == 69 && p.GetDifference(r.comm, 1) == 0);
    // Run to Idle isn't the end of a jog
    p.OnKnob(1);
    r.report("Run|WPos:0,0.069,0");
    p.Tick(r.comm);
    r.report("Idle|WPos:0,0.069,0");
    p.Tick(r.comm);
    CHECK(p.GetTarget(1) == 79);
    // Jog to Hold to Idle neither
    r.report("Jog|WPos:0,0.069,0");
    p.Tick(r.comm);
    r.report("Hold:0|WPos:0,0.070,0");
    p.Tick(r.comm);
    r.report("Idle|WPos:0,0.070,0");
    p.Tick(r.comm);
    CHECK(p.GetTarget(1) == 79);
  }
  // Two axes: only those words, the third target not taken
  {
    Rig r;
    r.comm.number_of_axis = 2;
    r.report("Idle|WPos:1.000,2.000");
    PowerFeed p;
    p.Setup(r.comm);
    CHECK(p.GetTarget(0) == 1000 && p.GetTarget(1) == 2000 && p.GetTarget(2) == 0);
    (void)p.Go(r.comm);
    CHECK(r.drain() == std::vector<std::string>{"$J=G21G90X1.000Y2.000F300.00\r"});
    // Current on an axis the controller doesn't have: nothing
    p.SelectAxis(2u);
    p.OnKnob(5);
    CHECK(p.Current(r.comm).IsGood() && p.GetTarget(2) == 50);
    // The end of a jog sets only the axes it has
    p.Tick(r.comm);
    r.report("Jog|WPos:1.000,2.000");
    p.Tick(r.comm);
    r.report("Idle|WPos:1.500,2.000");
    p.Tick(r.comm);
    CHECK(p.GetTarget(0) == 1500 && p.GetTarget(2) == 50);
  }
  // Imperial: 0.0001 inch units
  {
    Rig r;
    r.comm.measurement_system = GrblComm::MEASUREMENT_SYSTEM_IMPERIAL;
    r.report("Idle|WPos:1.0000,0.5000,0.0000");
    PowerFeed p;
    p.Setup(r.comm);
    p.SelectAxis(0u);
    p.OnKnob(2);
    (void)p.Go(r.comm);
    CHECK(r.drain() == std::vector<std::string>{"$J=G20G90X1.0020Y0.5000Z0.0000F300.00\r"});
  }
  // A target stays within int32_t
  {
    Rig r;
    PowerFeed p;
    p.SelectAxis(0u);
    p.SetScale(2u);
    p.OnKnob(INT32_MAX);
    CHECK(p.GetTarget(0) == INT32_MAX);
    p.OnKnob(INT32_MIN);
    p.OnKnob(INT32_MIN);
    CHECK(p.GetTarget(0) == INT32_MIN);
    CHECK(p.GetTarget(99u) == 0 && p.GetDifference(r.comm, 99u) == 0);
  }
}

// *****************************************************************************
// ***   main   ****************************************************************
// *****************************************************************************
int main() {
  TestOverrideKnob();
  TestPowerFeed();
  if(failures == 0) {
    printf("override_power_feed: all checks passed\n");
    return 0;
  }
  printf("override_power_feed: %d checks FAILED\n", failures);
  return 1;
}
