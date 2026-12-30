//******************************************************************************
//  @file ProgramStream.h
//
//  @details Program Sender without its screen: loading a program from the SD
//           card and streaming it to the controller, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  SmartPendant Application/ProgramSender.*, line for line, with the screen
//  taken out so it can be host-tested(test/host/program_stream.cpp, against
//  the real GrblComm). Ui/SenderPage is the screen. What it keeps(see
//  SmartPendant CLAUDE.md "Program streaming"):
//   - a program is in memory if it fits(AllocateDataBuffer()), otherwise it
//     is streamed from the card line by line: refused at open if a line is
//     longer than 80 characters; open twice - one position for sending, one
//     for the text box, both only forward;
//   - one line in flight: the next one only after the controller answered
//     Status_OK for the last one; any other answer stops the program with a
//     message, and the end marker is never sent then;
//   - `;$PROGRAM=START` before the first line, `;$PROGRAM=END` after the
//     last one of a program that ended normally;
//   - the program's own N words are removed; each line is sent with its
//     position as N in front(BuildCommand());
//   - the selection follows the line the controller reports executing(`Ln:`,
//     $10 bit 2), or the line to be sent next when it doesn't report them;
//   - manual tool change: CMD_TOOL_ACK once per Tool state, not priority, and
//     no line sent while in Tool;
//   - Run only from the first line, in control, Idle, with a program, and
//     with the controller's status OK.
//  FatFs, the text box and the message box are reached through the
//  interfaces below; the arithmetic and the order of the calls are the 3.5"
//  ones.
//
//******************************************************************************

#ifndef ProgramStream_h
#define ProgramStream_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/PendantLogic.h"
#include "Logic/TextLines.h"

// *****************************************************************************
// ***   IProgramFile - a file on the card, read only(FatFs FIL)   ************
// *****************************************************************************
class IProgramFile
{
  public:
    virtual ~IProgramFile() {}
    // f_open(FA_OPEN_EXISTING | FA_READ)
    virtual bool Open(const char* name) = 0;
    // f_close: a file that isn't open is fine
    virtual void Close(void) = 0;
    virtual bool IsOpen(void) = 0;
    // f_size
    virtual uint32_t Size(void) = 0;
    // f_read: false on a read error; n bytes read, 0 at the end
    virtual bool Read(char* buf, uint32_t size, uint32_t& n) = 0;
    // f_gets: a line, at most size - 1 characters with its '\n'; false at
    // the end of the file or on a read error
    virtual bool Gets(char* buf, uint32_t size) = 0;
    // f_eof
    virtual bool Eof(void) = 0;
    // f_lseek
    virtual bool Seek(uint32_t pos) = 0;
};

// *****************************************************************************
// ***   IStreamHost - what the screen does for the stream   *****************
// *****************************************************************************
class IStreamHost
{
  public:
    virtual ~IStreamHost() {}
    // The message box(one button)
    virtual void ShowMessage(const char* title, const char* text) = 0;
    // "CHECKING PROGRAM" while a big file is checked; drawn before the check
    virtual void ShowBusy(bool on) = 0;
    // new(std::nothrow) char[size], delete[]
    virtual char* Allocate(uint32_t size) = 0;
    virtual void Free(char* p) = 0;
    // Largest free block of the heap
    virtual uint32_t LargestFreeBlock(void) = 0;
};

// *****************************************************************************
// ***   ProgramStream Class   *************************************************
// *****************************************************************************
class ProgramStream
{
  public:
    // How many lines at most are taken from the program for sending, or
    // read for the text box of a streamed program, in one Tick() call
    static const uint32_t MAX_LINES_PER_TICK = 8u;
    // The greatest line number grblHAL accepts is 10000000
    static const uint32_t MAX_LINE_NUMBER = 9999999u;
    // Menu row of a file: name and size
    static const uint32_t MENU_ITEM_LEN = 32u;

    // *************************************************************************
    // ***   Public: Constructor   *********************************************
    // *************************************************************************
    ProgramStream(GrblComm& comm, TextLines& box, IProgramFile& send, IProgramFile& disp, IStreamHost& h) :
      grbl_comm(comm), text_box(box), SDFile(send), disp_file(disp), host(h) {};

    // *************************************************************************
    // ***   Public: IsRunning - a program is being streamed   ****************
    // *************************************************************************
    inline bool IsRunning() {return run;}

    // *************************************************************************
    // ***   Public: Show - the program in memory into the text box   *********
    // *************************************************************************
    void Show();

    // *************************************************************************
    // ***   Public: Hide - stops streaming, closes the file   ****************
    // *************************************************************************
    void Hide();

    // *************************************************************************
    // ***   Public: Tick - the streaming part of TimerExpired()   ************
    // *************************************************************************
    // Returns true when nothing runs(the 3.5" "else" branch: the screen
    // enables its buttons, the knob moves the selection).
    bool Tick();

    // *************************************************************************
    // ***   Public: CanRun - the Run button is enabled   *********************
    // *************************************************************************
    bool CanRun();

    // *************************************************************************
    // ***   Public: Start - Run pressed; false if it can't run   *************
    // *************************************************************************
    bool Start();

    // *************************************************************************
    // ***   Public: Stop - Stop pressed   *************************************
    // *************************************************************************
    inline void Stop() {run = false;}

    // *************************************************************************
    // ***   Public: OnKnob - selection, or feed/speed override running   *****
    // *************************************************************************
    void OnKnob(int32_t clicks, bool feed_selected, bool speed_selected);

    // *************************************************************************
    // ***   Public: PrepareOpen - Open pressed: text and files released   ****
    // *************************************************************************
    void PrepareOpen();

    // *************************************************************************
    // ***   Public: Load - a file picked in the list   ***********************
    // *************************************************************************
    // name: the file found and checked against the list; nullptr if it
    // isn't there any more.
    void Load(const char* name);

    // *************************************************************************
    // ***   Public: LoadCancelled - Cancel in the list   **********************
    // *************************************************************************
    void LoadCancelled();

    // *************************************************************************
    // ***   Public: IsProgramFile - .nc*, .gc* or .tap, not a folder   *******
    // *************************************************************************
    static bool IsProgramFile(const char* name, bool is_dir);

    // *************************************************************************
    // ***   Public: FormatMenuItem - name and size as the list shows them   **
    // *************************************************************************
    static void FormatMenuItem(char* buf, uint32_t size, const char* name, uint32_t file_size);

    // *************************************************************************
    // ***   Public: AllocateDataBuffer - 0: the largest block   **************
    // *************************************************************************
    char* AllocateDataBuffer(uint32_t& size);

    // *************************************************************************
    // ***   Public: GetDataBufferPtr   ****************************************
    // *************************************************************************
    inline char* GetDataBufferPtr() {return p_text;}

    // *************************************************************************
    // ***   Public: ReleaseDataPointer   **************************************
    // *************************************************************************
    void ReleaseDataPointer();

    // *************************************************************************
    // ***   Public: IsStreamed - a streamed program is open   *****************
    // *************************************************************************
    inline bool IsStreamed() {return disp_file.IsOpen();}

    // *************************************************************************
    // ***   Public: StripLineNumbers   ****************************************
    // *************************************************************************
    // Removes N words from the text(one line or a whole program) in place.
    // Text of comments, system commands('$') and names in < > isn't touched.
    static void StripLineNumbers(char* text);

    // *************************************************************************
    // ***   Public: BuildCommand   ********************************************
    // *************************************************************************
    // Makes a command from the program line: comments are removed and line
    // number is added. Returns false if there is nothing to send.
    static bool BuildCommand(const char* line, uint32_t number, char* cmd, uint32_t size);

  private:
    GrblComm& grbl_comm;
    TextLines& text_box;
    // Sending position of a streamed program, and the text box's
    IProgramFile& SDFile;
    IProgramFile& disp_file;
    IStreamHost& host;

    // Run flag
    bool run = false;
    bool finished = false;
    // Current cmd ID
    uint32_t id = 0u;

    // Pointer to text buffer used if program loaded completely
    char* p_text = nullptr;

    // Number(from 1) of the last line taken from the program for sending
    uint32_t send_line = 0u;
    // Next line to send if program is in memory
    const char* p_send = nullptr;
    // Command made of that line. Kept until GrblComm accepts it. The longest
    // one is '/', 'N' with seven digits, the line itself and CR.
    char cmd[TextLines::MAX_LINE_LEN + 16u] = {0};
    bool cmd_ready = false;
    // Program start and end markers, sent before the first line and after
    // the last one. For grblHAL they are comments. A program file can't fake
    // them: BuildCommand() cuts ';' comments off.
    static constexpr char PROGRAM_START_MARKER[] = ";$PROGRAM=START";
    static constexpr char PROGRAM_END_MARKER[] = ";$PROGRAM=END";
    typedef enum : uint8_t
    {
      MARK_START,    // Start marker is the next to send
      MARK_PROGRAM,  // Program lines are sent
      MARK_END,      // Program ended normally: end marker is the next to send
      MARK_DONE      // End marker is sent
    } mark_t;
    mark_t mark = MARK_START;
    // CMD_TOOL_ACK is sent for this tool change(Tool state)
    bool tool_ack = false;
    // ID of the first command sent with a line number, zero if none yet
    uint32_t first_numbered_id = 0u;
    // Set when that command is acknowledged: line numbers controller reports
    // after that belong to this program
    bool line_number_valid = false;
    // What selection in the text box follows
    enum LineMode : uint8_t
    {
      LINE_EXECUTED, // Line that controller executes: it reports line numbers
      LINE_SENT      // Line that will be sent next: it doesn't
    };
    LineMode line_mode = LINE_SENT;
    // Number of the greatest line controller reported as executed
    uint32_t exec_line = 0u;
    // Number of the line selected in the text box
    uint32_t shown_line = 1u;
    // Nothing more to read for the text box
    bool disp_end = false;

    // Knob clicks: selection while nothing runs, overrides while it runs
    int32_t enc_val = 0;
    int32_t feed_val = 0;
    int32_t speed_val = 0;

    // *************************************************************************
    // ***   Private: GetNextLine   ********************************************
    // *************************************************************************
    bool GetNextLine(char* line, uint32_t size);

    // *************************************************************************
    // ***   Private: ShowNextLine   *******************************************
    // *************************************************************************
    bool ShowNextLine();

    // *************************************************************************
    // ***   Private: ResetSelector   ******************************************
    // *************************************************************************
    void ResetSelector();

    // *************************************************************************
    // ***   Private: UpdateShownLine   ****************************************
    // *************************************************************************
    void UpdateShownLine(uint32_t max_lines);

    // *************************************************************************
    // ***   Private: CloseFiles   *********************************************
    // *************************************************************************
    void CloseFiles();

    // *************************************************************************
    // ***   Private: ProcessSpeedFeed   ***************************************
    // *************************************************************************
    Result ProcessSpeedFeed();
};

#endif
