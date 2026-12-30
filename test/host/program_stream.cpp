//******************************************************************************
//  @file program_stream.cpp
//
//  @details Host test: Logic/ProgramStream and Logic/TextLines, Program
//           Sender of the 7" pendant, against the real GrblComm
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Built by run.sh under ASan/UBSan with SmartPendant's host stubs
//  (Tests/host/stubs) and the real GrblComm.cpp of lib/PendantLogic. The
//  streaming scenarios are SmartPendant's(Tests/host/regression.cpp:
//  sender_tests, line_number_tests, tool_change_tests) with the same
//  expected commands; here they run through the real flow - a program loaded
//  from a simulated SD card or put in memory, Run, then timer ticks - and
//  with the real text box logic instead of a model. Then the loading of a
//  file: in memory, streamed, refused.
//
//******************************************************************************
#include <cassert>
#include <cstdio>
#include <deque>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include "GrblComm.h"
#include "Logic/ProgramStream.h"

static int failures = 0;
#define CHECK(c) do { if(!(c)) { printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while(0)

// *****************************************************************************
// ***   Controller wire, as SmartPendant's regression test   *****************
// *****************************************************************************
struct FakeUart : IUart {
  std::deque<uint8_t> incoming;
  std::vector<std::vector<uint8_t>> outgoing;
  Result Init() override { return Result::RESULT_OK; }
  Result SetBaudRate(uint32_t) override { return Result::RESULT_OK; }
  Result Read(uint8_t& byte) override {
    if(incoming.empty()) return Result::ERR_UART_EMPTY;
    byte = incoming.front(); incoming.pop_front(); return Result::RESULT_OK;
  }
  Result Write(uint8_t* data, uint32_t size) override {
    outgoing.emplace_back(data, data + size);
    return Result::RESULT_OK;
  }
  void line(const std::string& text) { incoming.insert(incoming.end(), text.begin(), text.end()); }
};

static void setup(GrblComm& comm, IUart& uart) {
  comm.uart = &uart;
  comm.grbl_state = GrblComm::IDLE;
  comm.grbl_status = GrblComm::Status_OK;
  comm.grbl_mpgMode = true;
  comm.request_settings = false;
  // $10 bit 2: the controller reports line numbers(grblHAL's default)
  comm.status_report_options |= (1u << 2u);
}
static void dispatch(GrblComm& comm) {
  assert(!comm.messages.empty());
  memcpy(&comm.rcv_msg, comm.messages.front().data(), sizeof(comm.rcv_msg));
  comm.messages.pop_front();
  assert(comm.ProcessMessage().IsGood());
}

// *****************************************************************************
// ***   SD card: files by name, read errors   ********************************
// *****************************************************************************
struct Card {
  std::map<std::string, std::string> files;
};
struct FakeFile : IProgramFile {
  Card& card;
  std::string data;
  size_t pos = 0;
  bool open = false;
  // Gets() calls that succeed before the card fails(-1: never)
  int gets_fail_after = -1;
  // Read() calls that succeed before the card fails(-1: never)
  int read_fail_after = -1;
  // Size() this much short of the data(the file changed)
  uint32_t size_short = 0;
  explicit FakeFile(Card& c) : card(c) {}
  bool Open(const char* name) override {
    auto it = card.files.find(name);
    if(it == card.files.end()) return false;
    data = it->second; pos = 0; open = true;
    return true;
  }
  void Close() override { open = false; }
  bool IsOpen() override { return open; }
  uint32_t Size() override { return (uint32_t)data.size() - size_short; }
  bool Read(char* buf, uint32_t size, uint32_t& n) override {
    n = 0;
    if(!open || read_fail_after == 0) return false;
    if(read_fail_after > 0) read_fail_after--;
    while(n < size && pos < data.size()) buf[n++] = data[pos++];
    return true;
  }
  bool Gets(char* buf, uint32_t size) override {
    if(!open || Eof() || gets_fail_after == 0) return false;
    if(gets_fail_after > 0) gets_fail_after--;
    uint32_t n = 0;
    while(n < size - 1 && pos < data.size()) {
      buf[n++] = data[pos++];
      if(buf[n - 1] == '\n') break;
    }
    buf[n] = '\0';
    return true;
  }
  bool Eof() override { return pos >= data.size(); }
  bool Seek(uint32_t p) override { pos = p; return open; }
};

// *****************************************************************************
// ***   Screen side: message box, busy box, heap   ***************************
// *****************************************************************************
struct Host : IStreamHost {
  int shown = 0;
  std::string title, text;
  int busy_on = 0, busy_off = 0;
  bool alloc_fail = false;
  int allocated = 0;
  void ShowMessage(const char* t, const char* x) override { shown++; title = t; text = x; }
  void ShowBusy(bool on) override { if(on) busy_on++; else busy_off++; }
  char* Allocate(uint32_t size) override {
    if(alloc_fail) return nullptr;
    allocated++;
    return new(std::nothrow) char[size];
  }
  void Free(char* p) override { allocated--; delete[] p; }
  uint32_t LargestFreeBlock() override { return 4096u; }
};

// *****************************************************************************
// ***   Rig: a program loaded, Run pressed, the start marker sent   *********
// *****************************************************************************
struct Rig {
  FakeUart wire;
  GrblComm comm;
  TextLines box;
  Card card;
  FakeFile send{card}, disp{card};
  Host host;
  ProgramStream sender{comm, box, send, disp, host};
  std::vector<std::string> sent;
  // program: put in memory; streamed: loaded from the card, too big for
  // memory. line_numbers: the controller reports them.
  explicit Rig(const char* program, bool streamed = false, bool line_numbers = true, bool start = true) {
    setup(comm, wire);
    if(!line_numbers) comm.status_report_options &= ~(1u << 2u);
    box.Setup(4);
    if(streamed) {
      card.files["P.NC"] = program;
      host.alloc_fail = true;
      sender.Load("P.NC");
    } else {
      uint32_t size = (uint32_t)strlen(program) + 1u;
      char* p = sender.AllocateDataBuffer(size);
      assert(p != nullptr);
      memcpy(p, program, size);
      sender.Show();
    }
    if(start) {
      assert(sender.Start());
      // Start marker before the first line: not numbered, nothing taken
      assert(tick() && sent.back() == ";$PROGRAM=START\r" && sender.send_line == 0 && sender.mark == ProgramStream::MARK_PROGRAM);
      sent.clear();
    }
  }
  ~Rig() { sender.ReleaseDataPointer(); }
  std::string Selected() { return box.GetRow(box.GetSelectorRow()); }
  // End marker after the last line, then everything is sent
  bool end() {
    return tick() && (sent.back() == ";$PROGRAM=END\r") && !sender.finished && !tick() && sender.finished;
  }
  // One timer tick. If a command went out it is recorded and acknowledged.
  bool tick() {
    (void)sender.Tick();
    if(comm.messages.empty()) return false;
    dispatch(comm);
    sent.emplace_back(wire.outgoing.back().begin(), wire.outgoing.back().end());
    wire.line("ok\n"); comm.PollSerial();
    return true;
  }
  void request(uint32_t ms = 1u) { RtosTick::now += ms; comm.status_tx_timestamp = RtosTick::now; }
  void answer(const std::string& fields, uint32_t ms = 1u) { RtosTick::now += ms; wire.line("<" + fields + ">\n"); comm.PollSerial(); }
  void report(const std::string& fields) { request(); answer(fields); }
};

static std::string strip_numbers(const std::string& text) {
  std::vector<char> buf(text.begin(), text.end()); buf.push_back(0);
  ProgramStream::StripLineNumbers(buf.data());
  return buf.data();
}

// *****************************************************************************
// ***   Acknowledgement and Run enable(SmartPendant sender_tests)   *********
// *****************************************************************************
static void TestAcknowledge(void) {
  for(auto status : {GrblComm::Status_OK, GrblComm::Status_Comm_Error,
                     GrblComm::Status_Next_Cmd_Executed, GrblComm::Status_Cmd_Not_Executed_Yet}) {
    Rig r("G0 X1\nG0 X2\nM2");
    // The start marker was acknowledged; now the answer to it is this one
    uint32_t id = r.sender.id;
    r.comm.grbl_status = status;
    if(status == GrblComm::Status_Next_Cmd_Executed) r.comm.send_id = id + 1u;
    if(status == GrblComm::Status_Cmd_Not_Executed_Yet) r.comm.respond_pending = true;
    if(status == GrblComm::Status_Comm_Error) r.comm.grbl_status = GrblComm::Status_Comm_Error;
    size_t before = r.wire.outgoing.size();
    bool sent = r.tick();
    if(status == GrblComm::Status_OK) {
      CHECK(r.sender.run && sent && r.sent.back() == "N1G0 X1\r" && r.sender.send_line == 1);
    } else {
      CHECK(!sent && r.wire.outgoing.size() == before && r.sender.send_line == 0);
      CHECK(r.sender.run == (status == GrblComm::Status_Cmd_Not_Executed_Yet));
      // Any other answer: stopped with the message
      CHECK(r.host.shown == ((status == GrblComm::Status_Cmd_Not_Executed_Yet) ? 0 : 1));
    }
    // Selection follows what controller reports, not what is sent
    CHECK(r.box.GetSelect() == 0);
  }
  // Run is enabled only after an error of the previous command is cleared
  {
    Rig r("G0 X1\nG0 X2\nM2", false, true, false);
    r.comm.grbl_status = GrblComm::Status_GcodeUnsupportedCommand;
    CHECK(!r.sender.CanRun() && !r.sender.Start());
    r.comm.Stop();
    CHECK(r.sender.CanRun());
    // Not in control, not Idle: no Run
    r.comm.grbl_mpgMode = false;
    CHECK(!r.sender.Start());
    r.comm.grbl_mpgMode = true;
    r.comm.grbl_state = GrblComm::RUN;
    CHECK(!r.sender.Start());
    r.comm.grbl_state = GrblComm::IDLE;
    // Not from the first line
    CHECK(r.box.Select(1).IsGood() && !r.sender.CanRun() && !r.sender.Start());
    CHECK(r.box.Select(0).IsGood() && r.sender.CanRun());
    // A message added line by line(file was refused) isn't a program
    r.sender.ReleaseDataPointer();
    r.box.AddLine("; Line 7 is longer");
    CHECK(!r.sender.CanRun() && !r.sender.Start());
    // Nothing loaded
    (void)r.box.SetText(nullptr);
    CHECK(!r.sender.CanRun() && !r.sender.Start());
  }
}

// *****************************************************************************
// ***   Line numbers(SmartPendant line_number_tests)   ***********************
// *****************************************************************************
static void TestStripBuild(void) {
  // Program's own line numbers are removed, nothing else is
  CHECK(strip_numbers("N10 G1 X1") == "G1 X1" && strip_numbers("n5G0X0") == "G0X0");
  CHECK(strip_numbers("G1 X1 N20 Y2") == "G1 X1 Y2" && strip_numbers("G1X1N20Y2") == "G1X1Y2");
  CHECK(strip_numbers("/N5 G1 X1") == "/G1 X1");
  for(const char* same : {"G1 X1 ; N5 stays", "(N5) G1 (N7)", "G1 X1 (unclosed N5", "$N0=G54", "  $N1=G20", "#<n1>=5 o<pin2> call",
                          "RETURN ENDIF LN[2] N", "G1 X1 Y2", ""})
    CHECK(strip_numbers(same) == same);
  CHECK(strip_numbers("(N5) N6 G1 (N7)") == "(N5) G1 (N7)");
  CHECK(strip_numbers("N1 G0\r\nN2 G1 ; N3\nN4\n$N1=G20\n(a\nN5 M2") == "G0\r\nG1 ; N3\n\n$N1=G20\n(a\nM2");
  ProgramStream::StripLineNumbers(nullptr);

  // Command is the line without comments, with its number in front
  auto build = [](const std::string& line, uint32_t number) {
    char cmd[TextLines::MAX_LINE_LEN + 16u];
    return std::string(ProgramStream::BuildCommand(line.c_str(), number, cmd, sizeof(cmd)) ? cmd : "nothing");
  };
  CHECK(build("G1 X1 F100", 7) == "N7G1 X1 F100\r" && build("G1 X1\r\n", 9) == "N9G1 X1\r");
  CHECK(build("  G1 X1 ; comment", 7) == "N7G1 X1\r" && build("M70; Save modal state", 1) == "N1M70\r");
  CHECK(build("G1 (a) X1 (b ; c) Y2 ; d", 12345) == "N12345G1 (a) X1 (b ; c) Y2\r");
  CHECK(build("G1 X1 (unclosed", 4) == "N4G1 X1 (unclosed\r");
  CHECK(build("(MSG, Insert tool 3)", 8) == "N8(MSG, Insert tool 3)\r" && build("(only) ", 3) == "N3(only)\r");
  CHECK(build("/G1 X1", 3) == "/N3G1 X1\r");
  for(const char* empty : {"; only comment", "", "   ", "/", "/ ; x", "\r\n"}) CHECK(build(empty, 3) == "nothing");
  CHECK(build("$H ; text", 5) == "$H ; text\r" && build("%", 5) == "%\r" && build("[ESP800]", 5) == "[ESP800]\r");
  CHECK(build("/" + std::string(79, 'X'), 9999999u) == "/N9999999" + std::string(79, 'X') + "\r");
  CHECK(build("(" + std::string(78, 'X') + ")", 9999999u) == "N9999999(" + std::string(78, 'X') + ")\r");
  CHECK(build("G1 X1", 10000000u) == "G1 X1\r" && build("; x", 10000000u) == "nothing");
}

static void TestLineNumbersMemory(void) {
  // Program in memory, controller reports line numbers. Its own N words are
  // removed when it is shown(Show()).
  {
    Rig r("N10 G21 ; metric\n; setup\nN30 G1 X1 F100\n\nG1 X2\n$G\nG1 X3 (last)\n");
    CHECK(r.tick() && r.tick() && r.box.GetSelect() == 0);
    r.report("Run|WPos:0,0,0|Ln:1");
    CHECK(r.tick() && r.box.GetSelect() == 0);
    r.report("Run|WPos:0,0,0|Ln:3");
    CHECK(r.tick() && r.box.GetSelect() == 2);           // Over the line that wasn't sent
    r.report("Run|WPos:0,0,0|Ln:99");                     // Not a line of this program
    CHECK(r.tick() && r.box.GetSelect() == 2);
    r.report("Run|WPos:0,0,0|Ln:2");                      // Never back
    CHECK(r.end() && r.sender.run && r.box.GetSelect() == 2);
    r.report("Run|WPos:0,0,0");                           // A report without the number changes nothing
    CHECK(!r.tick() && r.box.GetSelect() == 2);
    r.report("Run|WPos:0,0,0|Ln:6");
    CHECK(!r.tick() && r.sender.run && r.box.GetSelect() == 5);
    r.report("Idle|WPos:0,0,0|Ln:6");
    CHECK(!r.tick() && !r.sender.run && r.Selected() == "G1 X3 (last)");
    CHECK((r.sent == std::vector<std::string>{"N1G21\r", "N3G1 X1 F100\r", "N4G1 X2\r", "$G\r", "N6G1 X3 (last)\r", ";$PROGRAM=END\r"}));
  }
  // Selection goes to the executed line at once, there is nothing to read
  {
    std::string program;
    for(int i = 1; i <= 20; i++) program += "G1 X" + std::to_string(i) + "\n";
    Rig r(program.c_str());
    for(int i = 0; i < 16; i++) CHECK(r.tick());
    r.report("Run|WPos:0,0,0|Ln:15");
    CHECK(r.tick() && r.box.GetSelect() == 14 && r.Selected() == "G1 X15");
  }
  // Controller reports the number only while something moves: selection waits
  {
    Rig r("G21\nG90\nG1 X1\nG1 X2");
    CHECK(r.tick());
    r.report("Idle|WPos:0,0,0");
    CHECK(r.tick() && r.tick() && r.box.GetSelect() == 0);
    r.report("Run|WPos:0,0,0|Ln:3");
    CHECK(r.tick() && r.sender.line_mode == ProgramStream::LINE_EXECUTED && r.box.GetSelect() == 2);
    r.report("Run|WPos:0,0,0|Ln:4");
    CHECK(r.end() && r.box.GetSelect() == 3);
  }
  {
    Rig r("G1 X1\nG1 X2\nM5\nM30");
    CHECK(r.tick() && r.tick());
    r.report("Run|WPos:0,0,0|Ln:2");
    CHECK(r.tick() && r.tick() && r.end() && r.box.GetSelect() == 1);
    r.report("Idle|WPos:0,0,0");
    CHECK(!r.tick() && !r.sender.run && r.Selected() == "M30");
  }
  // Controller doesn't report line numbers: selection is the line to send
  // next, the selector a frame until the program has ended
  {
    Rig r("G0 X1\nG0 X2\nG0 X3\nM2", false, false);
    CHECK(r.sender.line_mode == ProgramStream::LINE_SENT && r.box.GetSelectorFill() == 2u);
    CHECK(r.tick() && r.box.GetSelect() == 1);
    r.report("Run|WPos:0,0,0|Ln:1");                      // Whatever it says
    CHECK(r.tick() && r.box.GetSelect() == 2 && r.tick() && r.box.GetSelect() == 3);
    CHECK(r.tick() && r.box.GetSelect() == 3 && r.end());
    r.report("Idle|WPos:0,0,0");
    CHECK(!r.tick() && !r.sender.run && r.box.GetSelectorFill() == 0u);
    CHECK((r.sent == std::vector<std::string>{"N1G0 X1\r", "N2G0 X2\r", "N3G0 X3\r", "N4M2\r", ";$PROGRAM=END\r"}));
  }
  // Number left by a program that ran before isn't taken for this one
  {
    Rig r("G0 X1\nG0 X2\nG0 X3\nG0 X4\nG0 X5");
    r.report("Idle|WPos:0,0,0|Ln:3");
    CHECK(r.tick() && r.tick() && r.tick() && r.tick() && r.sender.send_line == 4 && r.box.GetSelect() == 0);
    r.report("Run|WPos:0,0,0|Ln:1");
    CHECK(r.tick() && r.box.GetSelect() == 0 && r.sender.exec_line == 1);
    r.report("Run|WPos:0,0,0|Ln:3");
    CHECK(r.end() && r.box.GetSelect() == 2);
  }
  // A line with block delete doesn't count as the first numbered line: the
  // controller may skip it, a number seen after its ok can be the old one
  {
    Rig r("/G0 X1\nG0 X2\nG0 X3\nG0 X4");
    CHECK(r.tick() && r.sent.back() == "/N1G0 X1\r");
    r.report("Idle|WPos:0,0,0|Ln:2");
    CHECK(r.tick() && r.sent.back() == "N2G0 X2\r" && r.box.GetSelect() == 0);
    // Its ok: from now on the numbers are this program's
    CHECK(r.tick() && r.box.GetSelect() == 0);
    r.report("Run|WPos:0,0,0|Ln:2");
    CHECK(r.tick() && r.box.GetSelect() == 1);
  }
  // Nor before the first line of this one is acknowledged
  {
    Rig r("; a\n; b\nG0 X1\nG0 X2");
    r.report("Idle|WPos:0,0,0|Ln:2");
    CHECK(r.tick() && r.sender.send_line == 3 && r.box.GetSelect() == 0);
  }
  // Program markers: one pair around every program; a marker written in the
  // program is a ';' comment, never sent
  {
    Rig r("%\nG0 X1\n;$PROGRAM=END\nG0 X2 ;$PROGRAM=START\n % \n");
    for(int guard = 0; !r.sender.finished && guard < 20; guard++) r.tick();
    CHECK((r.sent == std::vector<std::string>{"%\r", "N2G0 X1\r", "N4G0 X2\r", "% \r", ";$PROGRAM=END\r"}));
    CHECK(r.sender.send_line == 5);
    r.report("Idle|WPos:0,0,0|Ln:4");
    CHECK(!r.tick() && !r.sender.run && r.sender.exec_line == 5 && r.Selected() == " % ");
  }
  // Empty program: still exactly one pair
  {
    Rig r("; nothing\n");
    CHECK(r.end() && r.sent == std::vector<std::string>{";$PROGRAM=END\r"});
  }
  // Stopped by an error: no end marker
  {
    Rig r("G0 X1\nG0 X2\nG0 X3\n");
    CHECK(r.tick());
    (void)r.sender.Tick();
    dispatch(r.comm);
    r.wire.line("error:20\n"); r.comm.PollSerial();
    for(int i = 0; i < 5; i++) (void)r.sender.Tick();
    CHECK(!r.sender.run && r.sender.finished && r.comm.messages.empty() && r.host.shown == 1 && r.host.title == "PROGRAM STOPPED");
    std::string last(r.wire.outgoing.back().begin(), r.wire.outgoing.back().end());
    CHECK(last == "N2G0 X2\r");
  }
  // The only numbered line is the last one
  {
    Rig r("$H\n$G\nG0 X1\n");
    CHECK(r.tick() && r.tick() && r.tick() && r.end() && r.box.GetSelect() == 0);
    r.report("Idle|WPos:0,0,0|Ln:3");
    CHECK(!r.tick() && !r.sender.run && r.sender.line_mode == ProgramStream::LINE_EXECUTED && r.Selected() == "G0 X1");
  }
}

static void TestLineNumbersStreamed(void) {
  // Streamed from SD card: "%" lines and names go out the same
  {
    Rig r("%\nO1000 (name)\nG0 X1\n%\n", true);
    CHECK(r.sender.IsStreamed() && r.box.GetText() == nullptr);
    for(int guard = 0; !r.sender.finished && guard < 20; guard++) r.tick();
    CHECK((r.sent == std::vector<std::string>{"%\r", "N2O1000 (name)\r", "N3G0 X1\r", "%\r", ";$PROGRAM=END\r"}) && r.sender.send_line == 4);
  }
  // Text box holds only the visible lines and is fed from the second
  // position in the file, which follows the executed line
  const std::string file = "N1 G21\nG0 X0\n\n; note\nG1 X1\nG1 X2\nN70 G1 X3\nG1 X4\nG1 X5\nG1 X6\nG1 X7\nM2\n";
  const std::vector<std::string> shown = {"G21", "G0 X0", "", "; note", "G1 X1", "G1 X2", "G1 X3", "G1 X4", "G1 X5", "G1 X6", "G1 X7", "M2"};
  const std::vector<std::string> commands = {"N1G21\r", "N2G0 X0\r", "N5G1 X1\r", "N6G1 X2\r", "N7G1 X3\r", "N8G1 X4\r", "N9G1 X5\r",
                                             "N10G1 X6\r", "N11G1 X7\r", "N12M2\r", ";$PROGRAM=END\r"};
  // Run the program with controller executing the line sent three commands ago
  auto run = [&](Rig& r) {
    for(int guard = 0; r.sender.run && guard < 100; guard++) {
      bool sent = r.tick();
      if(r.sender.line_mode == ProgramStream::LINE_EXECUTED && r.sender.exec_line != 0 && !r.sender.disp_end)
        CHECK(r.sender.shown_line == r.sender.exec_line && r.Selected() == shown[r.sender.exec_line - 1]);
      uint32_t executed = (r.sent.size() > 3) ? (uint32_t)strtoul(r.sent[r.sent.size() - 3].c_str() + 1, nullptr, 10) : 1;
      if(!sent) executed = 12;
      r.report(std::string(sent ? "Run" : "Idle") + "|WPos:0,0,0|Ln:" + std::to_string(executed));
    }
    CHECK(!r.sender.run);
  };
  {
    Rig r(file.c_str(), true);
    run(r);
    CHECK(r.sent == commands && r.sender.exec_line == 12 && r.Selected() == "M2" && r.host.shown == 0);
  }
  // SD card fails on the position that feeds the text box: only the picture
  {
    Rig r(file.c_str(), true);
    r.disp.gets_fail_after = 3;
    run(r);
    CHECK(r.sent == commands && r.sender.disp_end && r.host.shown == 0);
  }
  // It fails on the position lines are sent from: stopped, operator told
  {
    Rig r(file.c_str(), true);
    r.send.gets_fail_after = 6;
    run(r);
    CHECK(r.sent.size() == 4 && r.sent.back() == "N6G1 X2\r" && r.sender.finished && r.host.shown == 1);
    CHECK(r.sender.exec_line != 0 && r.Selected() == shown[r.sender.exec_line - 1]);
  }
  // It fails on the very first line
  {
    Rig r(file.c_str(), true, true, false);
    r.send.gets_fail_after = 0;
    CHECK(r.sender.Start());
    CHECK(r.tick() && r.sent.back() == ";$PROGRAM=START\r");
    CHECK(!r.tick() && r.sender.finished && r.host.shown == 1);
    CHECK(r.box.GetSelect() == 0 && r.Selected() == shown[0]);
  }
  // A line too long found while streaming(the file changed after the check)
  {
    Rig r("G0 X1\nG0 X2\nG0 X3\nG0 X4\nG0 X5\n", true);
    r.send.data = "G0 X1\n" + std::string(90, 'X') + "\nG0 X3\n";
    CHECK(r.tick() && r.sent.back() == "N1G0 X1\r");
    CHECK(!r.tick() && !r.sender.run && r.sender.finished && r.host.shown == 1 && r.send.Eof());
  }
}

// *****************************************************************************
// ***   Tool change(SmartPendant tool_change_tests)   ************************
// *****************************************************************************
static void TestToolChange(void) {
  const std::vector<uint8_t> ack{GrblComm::CMD_TOOL_ACK};
  auto step = [](Rig& r) {
    (void)r.sender.Tick();
    while(!r.comm.messages.empty()) dispatch(r.comm);
  };
  auto ok = [](Rig& r) { r.wire.line("ok\n"); r.comm.PollSerial(); };
  auto last = [](Rig& r) { return std::string(r.wire.outgoing.back().begin(), r.wire.outgoing.back().end()); };
  {
    Rig r("G0 X1\nM6 T2\nG0 X2\nM6 T3\nG0 X3");
    CHECK(r.tick() && r.tick() && r.sent.back() == "N2M6 T2\r");
    r.report("Run|WPos:0,0,0");
    step(r);
    CHECK(last(r) == "N3G0 X2\r");
    size_t count = r.wire.outgoing.size();
    r.report("Tool|WPos:0,0,0");
    step(r);
    CHECK(r.wire.outgoing.size() == count + 1 && r.wire.outgoing.back() == ack);
    for(int i = 0; i < 5; i++) { r.report("Tool|WPos:0,0,0"); step(r); }
    CHECK(r.wire.outgoing.size() == count + 1 && r.sender.run);
    r.report("Run|WPos:0,0,0");
    step(r);
    CHECK(r.wire.outgoing.size() == count + 1);
    ok(r);
    step(r);
    CHECK(last(r) == "N4M6 T3\r");
    count = r.wire.outgoing.size();
    r.report("Tool|WPos:0,0,0");
    step(r);
    CHECK(r.wire.outgoing.size() == count + 1 && r.wire.outgoing.back() == ack);
    ok(r);
    for(int i = 0; i < 5; i++) { r.report("Tool|WPos:0,0,0"); step(r); }
    CHECK(r.wire.outgoing.size() == count + 1 && r.sender.run && r.sender.send_line == 4);
    r.report("Idle|WPos:0,0,0");
    step(r);
    CHECK(last(r) == "N5G0 X3\r");
    ok(r);
    CHECK(r.end());
    r.report("Idle|WPos:0,0,0");
    CHECK(!r.tick() && !r.sender.run);
  }
  // Line queued before Tool is seen goes out before the ack
  {
    Rig r("M6 T2\nG0 X2");
    CHECK(r.tick() && r.sent.back() == "N1M6 T2\r");
    r.report("Run|WPos:0,0,0");
    (void)r.sender.Tick();
    r.report("Tool|WPos:0,0,0");
    (void)r.sender.Tick();
    CHECK(r.comm.messages.size() == 2);
    size_t count = r.wire.outgoing.size();
    while(!r.comm.messages.empty()) dispatch(r.comm);
    CHECK(r.wire.outgoing.size() == count + 2 && r.wire.outgoing[count] == std::vector<uint8_t>({'N','2','G','0',' ','X','2','\r'}) && r.wire.outgoing.back() == ack);
  }
  // M6 is the last line: the end marker waits like a line
  {
    Rig r("G0 X1\nM6 T2");
    CHECK(r.tick() && r.tick() && r.sent.back() == "N2M6 T2\r");
    r.report("Tool|WPos:0,0,0");
    step(r);
    CHECK(r.wire.outgoing.back() == ack && !r.sender.finished);
    r.report("Idle|WPos:0,0,0");
    CHECK(r.end());
    r.report("Idle|WPos:0,0,0");
    CHECK(!r.tick() && !r.sender.run);
  }
  // Stop during the tool change ends the program
  {
    Rig r("M6 T2\nG0 X2\nG0 X3");
    CHECK(r.tick());
    r.report("Run|WPos:0,0,0");
    step(r);
    r.report("Tool|WPos:0,0,0");
    step(r);
    CHECK(r.wire.outgoing.back() == ack);
    r.comm.Stop();
    dispatch(r.comm);
    size_t count = r.wire.outgoing.size();
    r.report("Idle|WPos:0,0,0");
    step(r);
    CHECK(!r.sender.run && r.wire.outgoing.size() == count);
  }
  // Not in control: no ack, the program is stopped
  {
    Rig r("M6 T2\nG0 X2");
    CHECK(r.tick());
    r.comm.grbl_mpgMode = false;
    r.report("Tool|WPos:0,0,0");
    size_t count = r.wire.outgoing.size();
    (void)r.sender.Tick();
    CHECK(r.comm.messages.empty() && r.wire.outgoing.size() == count && !r.sender.run);
  }
  // Run starts without a tool change acknowledged
  {
    Rig r("M6 T2");
    CHECK(!r.sender.tool_ack);
  }
}

// *****************************************************************************
// ***   Loading a file   ******************************************************
// *****************************************************************************
static void TestLoad(void) {
  // Fits in memory: its N words removed, blue selector, can run
  {
    Rig r("N10 G21\nN20 G0 X1\n\nN30 M2\n", true, true, false);
    r.host.alloc_fail = false;
    r.sender.PrepareOpen();
    r.sender.Load("P.NC");
    CHECK(r.box.GetText() != nullptr && r.box.GetNumberOfLines() == 3 && r.Selected() == "G21");
    CHECK(r.box.GetSelectorColor() == TextLines::COLOR_BLUE && !r.sender.IsStreamed() && !r.send.open && r.sender.CanRun());
    CHECK(r.host.busy_on == 1);   // From the streamed load of the rig
  }
  // In memory with a line too long: the message, not runnable as program
  {
    Rig r("G0 X1\n", false, true, false);
    r.card.files["L.NC"] = "G0 X1\n" + std::string(81, 'X') + "\nM2\n";
    r.sender.PrepareOpen();
    r.sender.Load("L.NC");
    CHECK(r.Selected() == "; Program contain lines longer");
    // A line of exactly 80 fits
    r.card.files["E.NC"] = std::string(80, 'X') + "\r\n\r\nM2";
    r.sender.PrepareOpen();
    r.sender.Load("E.NC");
    CHECK(r.box.GetNumberOfLines() == 2 && r.box.GetRow(0) == std::string(80, 'X'));
  }
  // In memory, read error: released, message
  {
    Rig r("G0 X1\n", false, true, false);
    r.card.files["R.NC"] = "G0 X1\nG0 X2\n";
    r.sender.PrepareOpen();
    CHECK(r.host.allocated == 0);
    r.send.read_fail_after = 0;
    r.sender.Load("R.NC");
    CHECK(r.Selected() == "; File read error!" && r.sender.GetDataBufferPtr() == nullptr && r.host.allocated == 0);
  }
  // Can't open, or not found in the list any more
  {
    Rig r("G0 X1\n", false, true, false);
    r.sender.PrepareOpen();
    r.sender.Load("NONE.NC");
    CHECK(r.Selected() == "; Error open file!");
    // A message in the text box is runnable as on the 3.5": nothing but
    // comments, only the markers go out
    CHECK(r.sender.Start() && r.tick() && r.end() && r.sent == std::vector<std::string>({";$PROGRAM=START\r", ";$PROGRAM=END\r"}));
    r.report("Idle|WPos:0,0,0");
    CHECK(!r.tick() && !r.sender.run);
    r.sender.Load(nullptr);
    CHECK(r.Selected() == "; Error open file!");
    r.sender.LoadCancelled();
    CHECK(r.Selected() == "; Cancel pressed in open dialog");
  }
  // Too big for memory: streamed, checked first(busy box), red selector,
  // visible lines without their N words
  {
    Rig r("N1 G21\nG0 X1\nG0 X2\nG0 X3\nG0 X4\nM2\n", true, true, false);
    CHECK(r.host.busy_on == 1 && r.host.busy_off == 1 && r.sender.IsStreamed() && r.send.open && r.send.pos == 0);
    CHECK(r.box.GetSelectorColor() == TextLines::COLOR_RED && r.box.GetRow(0) == std::string("G21") && r.box.GetRow(3) == std::string("G0 X3"));
    CHECK(r.sender.CanRun());
    // Leaving the page closes both positions; Show() then has nothing
    r.sender.Hide();
    CHECK(!r.send.open && !r.disp.open && !r.sender.CanRun());
    r.sender.Show();
    CHECK(r.box.GetNumberOfLines() == 0 && !r.sender.Start());
  }
  // Streamed with a line too long: refused with its number
  {
    const std::string program = "G0 X1\nG0 X2\nG0 X3\n" + std::string(81, 'Y') + "\nM2\n";
    Rig r(program.c_str(), true, true, false);
    CHECK(r.box.GetRow(0) == std::string("; Line 4 is longer") && r.box.GetRow(1) == std::string("; than 80 characters!"));
    CHECK(!r.send.open && !r.disp.open && !r.sender.CanRun());
  }
  // Streamed, read error during the check: refused
  {
    Rig r("G0 X1\n", false, true, false);
    std::string big;
    for(int i = 0; i < 200; i++) big += "G1 X" + std::to_string(i) + "\n";
    r.card.files["B.NC"] = big;
    r.sender.PrepareOpen();
    r.host.alloc_fail = true;
    r.send.read_fail_after = 2;
    r.sender.Load("B.NC");
    CHECK(r.box.GetRow(0) == std::string("; File read error") && !r.send.open && !r.sender.CanRun());
  }
  // The file grew after its size was taken: more read than the size, refused
  {
    Rig r("G0 X1\n", false, true, false);
    r.card.files["G.NC"] = "G0 X1\nG0 X2\nG0 X3\n";
    r.sender.PrepareOpen();
    r.send.size_short = 4;
    r.sender.Load("G.NC");
    CHECK(r.Selected() == "; File read error!" && r.sender.GetDataBufferPtr() == nullptr && r.host.allocated == 0);
  }
  // Streamed: line endings don't count, a line of exactly 80 characters fits
  {
    const std::string program = std::string(80, 'X') + "\r\n" + std::string(80, 'Y') + "\r\nG0 X1\r\nG0 X2\r\nM2\r\n";
    Rig r(program.c_str(), true, true, false);
    CHECK(r.sender.IsStreamed() && r.sender.CanRun() && r.box.GetRow(1) == std::string(80, 'Y'));
  }
  // Leaving the page while a program runs stops it: it never goes on, nor
  // starts again, by itself
  {
    Rig r("G0 X1\nG0 X2\nG0 X3\nG0 X4");
    CHECK(r.tick());
    r.sender.Hide();
    CHECK(!r.sender.IsRunning());
    r.sender.Show();
    CHECK(!r.tick() && !r.tick() && !r.sender.IsRunning() && r.box.GetSelect() == 0);
  }
  // In memory: the program stays when the page is left
  {
    Rig r("G0 X1\nG0 X2\n", false, true, false);
    r.sender.Hide();
    r.sender.Show();
    CHECK(r.box.GetNumberOfLines() == 2 && r.sender.CanRun());
  }
  // Largest block for a generated program
  {
    Rig r("G0 X1\n", false, true, false);
    uint32_t size = 0u;
    CHECK(r.sender.AllocateDataBuffer(size) != nullptr && size == 4096u - 32u && r.host.allocated == 1);
    r.host.alloc_fail = true;
    size = 100u;
    CHECK(r.sender.AllocateDataBuffer(size) == nullptr && size == 0u && r.host.allocated == 0);
  }
  // File names of the list
  CHECK(ProgramStream::IsProgramFile("PART.NC", false) && ProgramStream::IsProgramFile("a.gcode", false));
  CHECK(ProgramStream::IsProgramFile("x.TAP", false) && ProgramStream::IsProgramFile("b.ngc", false) == false);
  CHECK(!ProgramStream::IsProgramFile("x.tab", false) && !ProgramStream::IsProgramFile("x.ta", false));
  CHECK(!ProgramStream::IsProgramFile("PART.NC", true) && !ProgramStream::IsProgramFile("readme.txt", false));
  CHECK(!ProgramStream::IsProgramFile("nc", false) && !ProgramStream::IsProgramFile("", false) && !ProgramStream::IsProgramFile(".nc", false));
  char item[ProgramStream::MENU_ITEM_LEN + 1u];
  ProgramStream::FormatMenuItem(item, sizeof(item), "PART.NC", 1234u);
  CHECK(std::string(item) == "PART.NC" + std::string(12 + 8, ' ') + "1234b" && strlen(item) == 32u);
  ProgramStream::FormatMenuItem(item, sizeof(item), "A_VERY_LONG_FILE_NAME_OF_A_PROGRAM.NC", 7u);
  CHECK(std::string(item) == "A_VERY_LONG_FILE_NA" + std::string(11, ' ') + "7b" && strlen(item) == 32u);
}

// *****************************************************************************
// ***   Knob: selection while idle, overrides while running   ***************
// *****************************************************************************
static void TestKnob(void) {
  {
    Rig r("G0 X1\nG0 X2\nG0 X3\nG0 X4\nG0 X5\nG0 X6\n", false, true, false);
    r.sender.OnKnob(2, false, false);
    CHECK(r.sender.Tick() && r.box.GetSelect() == 2 && !r.sender.CanRun());
    r.sender.OnKnob(-5, false, false);   // Out of range: nothing
    CHECK(r.sender.Tick() && r.box.GetSelect() == 2);
    r.sender.OnKnob(-2, false, false);
    CHECK(r.sender.Tick() && r.box.GetSelect() == 0 && r.sender.CanRun());
  }
  // Streamed: the knob doesn't move the selection
  {
    Rig r("G0 X1\nG0 X2\nG0 X3\nG0 X4\nG0 X5\nG0 X6\n", true, true, false);
    r.sender.OnKnob(2, false, false);
    CHECK(r.sender.Tick() && r.box.GetSelect() == 0);
  }
  // Running: feed override, coarse for more than 10 clicks, one per tick
  {
    Rig r("G0 X1\nG0 X2\n");
    r.comm.respond_pending = true;   // Nothing more is sent
    r.sender.OnKnob(12, true, false);
    size_t count = r.wire.outgoing.size();
    (void)r.sender.Tick();
    while(!r.comm.messages.empty()) dispatch(r.comm);
    CHECK(r.wire.outgoing.size() == count + 1 && r.wire.outgoing.back() == std::vector<uint8_t>{GrblComm::CMD_OVERRIDE_FEED_COARSE_PLUS});
    (void)r.sender.Tick();
    while(!r.comm.messages.empty()) dispatch(r.comm);
    CHECK(r.wire.outgoing.back() == std::vector<uint8_t>{GrblComm::CMD_OVERRIDE_FEED_FINE_PLUS});
    (void)r.sender.Tick();
    while(!r.comm.messages.empty()) dispatch(r.comm);
    CHECK(r.wire.outgoing.back() == std::vector<uint8_t>{GrblComm::CMD_OVERRIDE_FEED_FINE_PLUS} && r.wire.outgoing.size() == count + 3);
    (void)r.sender.Tick();
    CHECK(r.comm.messages.empty());
    r.sender.OnKnob(-1, false, true);
    (void)r.sender.Tick();
    while(!r.comm.messages.empty()) dispatch(r.comm);
    CHECK(r.wire.outgoing.back() == std::vector<uint8_t>{GrblComm::CMD_OVERRIDE_SPINDLE_FINE_MINUS});
    // Stop
    r.sender.Stop();
    CHECK(!r.sender.IsRunning());
  }
}

// *****************************************************************************
// ***   Text box rules   ******************************************************
// *****************************************************************************
static void TestTextLines(void) {
  TextLines t;
  uint32_t setup_cnt = t.GetChangeCount();
  t.Setup(3);
  CHECK(t.GetChangeCount() != setup_cnt);
  CHECK(t.SetText("\n\nA\r\n\r\nB\nC\nD\n") && t.GetNumberOfLines() == 4);
  CHECK(t.GetRow(0) == std::string("A") && t.GetRow(2) == std::string("C"));
  CHECK(t.Select(3).IsGood() && t.GetScroll() == 1 && t.GetRow(0) == std::string("B") && t.GetSelectorRow() == 2);
  CHECK(t.Select(4).IsBad() && t.GetSelect() == 3);
  CHECK(t.Select(0).IsGood() && t.GetScroll() == 0 && t.GetRow(0) == std::string("A"));
  CHECK(t.Scroll(5).IsGood() && t.GetScroll() == 1);
  uint32_t c = t.GetChangeCount();
  t.SetSelectorFill(2u);
  CHECK(t.GetChangeCount() != c && t.GetSelectorFill() == 2u);
  // Line mode: the last rows only; AddLine with text set is refused
  CHECK(t.AddLine("x").IsBad());
  (void)t.SetText(nullptr);
  c = t.GetChangeCount();
  CHECK(t.AddLine("1").IsGood() && t.GetChangeCount() != c);
  CHECK(t.AddLine("2\r\n").IsGood() && t.AddLine("3").IsGood() && t.AddLine("4").IsGood());
  CHECK(t.GetRow(0) == std::string("2") && t.GetRow(2) == std::string("4") && t.GetNumberOfLines() == 4);
  CHECK(t.Select(2).IsGood() && t.Select(3).IsBad());
  // Rows keep 80 characters
  (void)t.SetText(nullptr);
  CHECK(t.AddLine(std::string(100, 'Z').c_str()).IsGood() && strlen(t.GetRow(0)) == TextLines::VISIBLE_LEN);
  CHECK(t.GetRow(-1) == std::string("") && t.GetRow(3) == std::string(""));
  // Rows limited
  t.Setup(100);
  CHECK(t.GetNumberOfVisibleLines() == (int32_t)TextLines::MAX_ROWS);
  t.Setup(0);
  CHECK(t.GetNumberOfVisibleLines() == 1);
}

// *****************************************************************************
// ***   main   ****************************************************************
// *****************************************************************************
int main() {
  TestStripBuild();
  TestAcknowledge();
  TestLineNumbersMemory();
  TestLineNumbersStreamed();
  TestToolChange();
  TestLoad();
  TestKnob();
  TestTextLines();
  if(failures == 0) {
    printf("program_stream: all checks passed\n");
    return 0;
  }
  printf("program_stream: %d checks FAILED\n", failures);
  return 1;
}
