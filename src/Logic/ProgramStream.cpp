//******************************************************************************
//  @file ProgramStream.cpp
//
//  @details Program Sender without its screen, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Logic/ProgramStream.h"

#include <cctype>
#include <cstdio>
#include <cstring>

// *****************************************************************************
// ***   Static members   ******************************************************
// *****************************************************************************
constexpr char ProgramStream::PROGRAM_START_MARKER[];
constexpr char ProgramStream::PROGRAM_END_MARKER[];

// *****************************************************************************
// ***   Public: Show   ********************************************************
// *****************************************************************************
void ProgramStream::Show()
{
  // Generated program can have its own line numbers too: they are removed,
  // lines are numbered when they are sent
  StripLineNumbers(p_text);
  // Update text - in case it is generated, we have to count lines
  if(!text_box.SetText(p_text))
  {
    // If program contains lines longer than 80 characters - show message
    // instead, otherwise lines would be silently truncated during streaming
    (void)text_box.SetText("; Program contain lines longer\n\r; than 80 characters");
  }
  // Selector for this text
  ResetSelector();
}

// *****************************************************************************
// ***   Public: Hide   ********************************************************
// *****************************************************************************
void ProgramStream::Hide()
{
  // Stop streaming. Tick() isn't called for a hidden screen, so streaming
  // can't continue anyway, and Show() resets the text box selection to the
  // first line: leaving the run flag set would restart the program from the
  // beginning without a Run press when the user returns to the screen.
  run = false;
  finished = true;
  // We may have file open, close it
  if(p_text == nullptr)
  {
    CloseFiles();
  }
}

// *****************************************************************************
// ***   Public: Tick   ********************************************************
// *****************************************************************************
bool ProgramStream::Tick()
{
  bool idle = false;

  if(run)
  {
    // Process speed & feed change
    (void)ProcessSpeedFeed();

    // Manual tool change(M6): controller stops reading input, the line sent
    // after M6 isn't answered until cycle start. Program waits for it.
    bool tool = (grbl_comm.GetState() == GrblComm::TOOL);

    // We should stream program if state is Idle, Run, Hold or Tool and we in control
    if(((grbl_comm.GetState() == GrblComm::IDLE) || (grbl_comm.GetState() == GrblComm::RUN) ||
        (grbl_comm.GetState() == GrblComm::HOLD) || tool) && (grbl_comm.IsInControl()))
    {
      // Acknowledge the tool change once: controller's tool change modes
      // 1-3 handle cycle start(probing, return to position) only after it.
      // Input already received is put aside until cycle start, anything
      // that comes after it is executed at once. So it isn't priority: it
      // has to go after the line queued before it, and no line is sent in
      // Tool state(below).
      if(tool && !tool_ack)
      {
        tool_ack = grbl_comm.SendRealTimeCmd(GrblComm::CMD_TOOL_ACK, false).IsGood();
      }
      else if(!tool)
      {
        tool_ack = false;
      }
      else
      {
        ; // Do nothing - MISRA rule
      }

      // If we finished streaming
      if(finished)
      {
        // Wait until IDLE state
        if(grbl_comm.GetState() == GrblComm::IDLE)
        {
          // Then clear run flag
          run = false;
          // Everything is executed, including the last lines without motion:
          // controller may not report line numbers for those
          exec_line = send_line;
          // And selector shows the executed line in any mode
          text_box.SetSelectorFill(0u);
        }
      }
      else
      {
        // If ID is zero - we didn't send any commands yet
        GrblComm::status_t result = (id != 0u) ? grbl_comm.GetCmdResult(id) : GrblComm::Status_OK;
        // Only an acknowledged command permits the next line. A superseded
        // result is unknown, including commands invalidated by Stop or reset.
        // Nothing is sent in Tool state: after CMD_TOOL_ACK controller would
        // execute it at once, during the tool change.
        if((result == GrblComm::Status_OK) && !tool)
        {
          // The first numbered line is acknowledged: every line number the
          // controller reports from now on belongs to this program. Forget
          // the number we have - it can be left by the previous program.
          if(!line_number_valid && (id != 0u) && (id == first_numbered_id))
          {
            grbl_comm.ClearLineNumber();
            line_number_valid = true;
          }
          // Take lines from the program until there is something to send:
          // a line with nothing but a comment isn't sent(but it is counted,
          // line numbers are positions in the program). Limited per call.
          for(uint32_t i = 0u; !cmd_ready && !finished && (i < MAX_LINES_PER_TICK); i++)
          {
            if(mark == MARK_PROGRAM)
            {
              // Buffer for line: 80 + CR + LF + \0
              char line[128] = {0};
              // Get next line, it also handles the end of program and errors
              if(GetNextLine(line, sizeof(line)))
              {
                send_line++;
                cmd_ready = BuildCommand(line, send_line, cmd, sizeof(cmd));
              }
            }
            else if(mark == MARK_DONE)
            {
              // End marker is acknowledged: everything is sent
              finished = true;
            }
            else
            {
              // Start marker before the first line, end marker after the
              // last. Not numbered, sent as they are. Only a program that
              // ended normally gets the end marker.
              (void)snprintf(cmd, sizeof(cmd), "%s\r", (mark == MARK_START) ? PROGRAM_START_MARKER : PROGRAM_END_MARKER);
              cmd_ready = true;
              mark = (mark == MARK_START) ? MARK_PROGRAM : MARK_DONE;
            }
          }
          // Send command. It is kept until accepted: the line is already
          // taken from the program and can't be taken again.
          if(cmd_ready && (grbl_comm.SendCmd(cmd, id) == Result::RESULT_OK))
          {
            cmd_ready = false;
            // Is it the first line that carries a number? A line with block
            // delete character doesn't count: controller may skip it.
            if((first_numbered_id == 0u) && (cmd[0] == 'N')) first_numbered_id = id;
          }
        }
        else if((result == GrblComm::Status_Cmd_Not_Executed_Yet) || (result == GrblComm::Status_OK))
        {
          ; // Wait until command will be executed or tool change ends
        }
        else // In case of any error - stop executing program
        {
          // Clear run flag
          run = false;
          // Set finished flag to prevent further streaming attempts
          finished = true;
          // The operator has to know the rest was skipped, and that the last
          // line's fate is unknown - the controller may have executed it and
          // lost the acknowledgement.
          host.ShowMessage("PROGRAM STOPPED", "Command was not acknowledged\nby the controller. Remaining\n"
                                              "program was skipped.\nCheck machine position\nbefore resuming.");
        }
      }
      // Move selection to the line that is executed. A streamed program is
      // read from SD card for every line, so it goes a few lines per call -
      // unless program has just ended: there will be no other call. Program
      // in memory goes all the way.
      UpdateShownLine((run && (text_box.GetText() == nullptr)) ? MAX_LINES_PER_TICK : 0xFFFFu);
    }
    else
    {
      // In case of any unexpected error - stop the program
      run = false;
    }
  }
  else if(grbl_comm.GetState() == GrblComm::RUN) // Program finished, controller still running
  {
    // Process speed & feed change
    (void)ProcessSpeedFeed();
  }
  else
  {
    idle = true;
    // If encoder turned and we have program in memory
    if((enc_val != 0) && (p_text != nullptr))
    {
      // Select line
      (void)text_box.Select(text_box.GetSelect() + enc_val);
      // Clear encoder value
      enc_val = 0;
    }
  }
  return idle;
}

// *****************************************************************************
// ***   Public: CanRun   ******************************************************
// *****************************************************************************
bool ProgramStream::CanRun()
{
  // Safety measure: allow run program only from the beginning and only if
  // there is a program to run. Error of the previous command has to be
  // cleared first(Stop/Reset/Unlock): until then controller gets nothing.
  // A message in line mode isn't a program: streamed program has the file
  // for the text box open.
  return (text_box.GetSelect() == 0) && (text_box.GetNumberOfLines() > 0) &&
         ((text_box.GetText() != nullptr) || disp_file.IsOpen()) && (grbl_comm.GetStatusCode() == GrblComm::Status_OK);
}

// *****************************************************************************
// ***   Public: Start   *******************************************************
// *****************************************************************************
bool ProgramStream::Start()
{
  bool started = false;
  // We should run program only if it doesn't already run, we in control,
  // state is Idle and there is a program to run. Error of the previous
  // command must be cleared: the first line would fail with it.
  if(!run && grbl_comm.IsInControl() && (grbl_comm.GetState() == GrblComm::IDLE) &&
     (text_box.GetNumberOfLines() > 0) && (text_box.GetSelect() == 0) &&
     ((text_box.GetText() != nullptr) || disp_file.IsOpen()) && (grbl_comm.GetStatusCode() == GrblComm::Status_OK))
  {
    // Clear id to run program
    id = 0u;
    // Start sending from the first line. Text is taken from the text box:
    // if program can't be run, it is a message that is there.
    send_line = 0u;
    p_send = text_box.GetText();
    cmd_ready = false;
    // Start marker goes first
    mark = MARK_START;
    // No tool change yet
    tool_ack = false;
    // Nothing is known about line numbers from controller yet
    first_numbered_id = 0u;
    line_number_valid = false;
    // Follow the line controller executes if it reports line numbers,
    // otherwise the line that is sent
    line_mode = grbl_comm.IsLineNumberReportEnabled() ? LINE_EXECUTED : LINE_SENT;
    // Selector is filled when it shows the line that is executed and it is
    // a frame when it shows the line that will be sent next
    text_box.SetSelectorFill((line_mode == LINE_SENT) ? 2u : 0u);
    exec_line = 0u;
    // Selected line is the first one(Run isn't enabled otherwise)
    shown_line = 1u;
    // Set run flag to start program streaming
    run = true;
    finished = false;
    started = true;
  }
  return started;
}

// *****************************************************************************
// ***   Public: OnKnob   ******************************************************
// *****************************************************************************
void ProgramStream::OnKnob(int32_t clicks, bool feed_selected, bool speed_selected)
{
  // If program isn't running - scroll text
  if(!run)
  {
    enc_val += clicks;
  }
  else if(feed_selected)
  {
    feed_val += clicks;
  }
  else if(speed_selected)
  {
    speed_val += clicks;
  }
  else
  {
    ; // Do nothing - MISRA rule
  }
}

// *****************************************************************************
// ***   Private: GetNextLine   ************************************************
// *****************************************************************************
bool ProgramStream::GetNextLine(char* line, uint32_t size)
{
  bool result = false;

  // Program is streamed from SD card
  if(text_box.GetText() == nullptr)
  {
    // Read line from file
    if(SDFile.Gets(line, size))
    {
      // Null-terminate just in case
      line[size - 1u] = '\0';
      // If we read line longer than the limit + possible CR & LF characters
      if(strlen(line) > TextLines::MAX_LINE_LEN + 2u)
      {
        // Stop streaming - silently skipping the rest of the program is
        // dangerous on a CNC, operator must know.
        run = false;
        // Set finished flag to prevent further streaming attempts
        finished = true;
        // Move to the end of file so program can't be continued
        (void)SDFile.Seek(SDFile.Size());
        // And in the message box
        host.ShowMessage("PROGRAM STOPPED", "Line longer than 80 characters\nencountered during streaming.\n"
                                            "Remaining program was skipped.");
      }
      else
      {
        // The same line is shown without its own line number
        StripLineNumbers(line);
        result = true;
      }
    }
    else if(SDFile.Eof())
    {
      // End of program: end marker is sent next
      mark = MARK_END;
    }
    else
    {
      // Read failed but end of file isn't reached: SD error or file isn't
      // open anymore. Stop streaming.
      run = false;
      // Set finished flag to prevent further streaming attempts
      finished = true;
      // And in the message box
      host.ShowMessage("PROGRAM STOPPED", "File read error encountered\nduring streaming.\n"
                                          "Remaining program was skipped.");
    }
  }
  else // Program is in memory
  {
    // Lines are counted the way text box does it: empty lines don't exist
    while((p_send != nullptr) && ((*p_send == '\n') || (*p_send == '\r'))) p_send++;
    // Check end of program: end marker is sent next
    if((p_send == nullptr) || (*p_send == '\0'))
    {
      mark = MARK_END;
    }
    else
    {
      uint32_t i = 0u;
      // Copy line
      for(; (*p_send != '\n') && (*p_send != '\r') && (*p_send != '\0'); p_send++)
      {
        if(i < size - 1u) line[i++] = *p_send;
      }
      // Null-terminate it
      line[i] = '\0';
      result = true;
    }
  }

  return result;
}

// *****************************************************************************
// ***   Private: ShowNextLine   ***********************************************
// *****************************************************************************
bool ProgramStream::ShowNextLine()
{
  int32_t select = text_box.GetSelect();
  int32_t scroll = text_box.GetScroll();

  // Program is streamed from SD card: text box holds visible lines only
  if(text_box.GetText() == nullptr)
  {
    // Buffer to read string 80 + 2 + 1
    char str[128] = {0};
    // If we did not passed half the screen or if there is nothing to add
    // and we need to go through remaining lines
    if((select < text_box.GetNumberOfVisibleLines() / 2) || disp_end)
    {
      // Go to next line
      (void)text_box.Select(select + 1);
    }
    // Otherwise selection stays in place and lines move: read the next one.
    // File is open twice: SDFile is read for sending and runs ahead by as
    // many lines as controller holds; this position follows the line that
    // is shown. Both only go forward.
    else if(disp_file.IsOpen() && disp_file.Gets(str, sizeof(str)))
    {
      // Null-terminate just in case
      str[sizeof(str) - 1u] = '\0';
      // Show it without its own line number
      StripLineNumbers(str);
      // Set this line to text_box
      (void)text_box.AddLine(str);
      // Selection stays on the same row, but it is the next line now
      select--;
    }
    else
    {
      // End of file. Read error ends here as well: it is only the picture,
      // program must not be stopped because of it.
      disp_end = true;
      // Go to next line
      (void)text_box.Select(select + 1);
    }
  }
  else // Program is in memory
  {
    // If we half past screen
    if(select - scroll >= text_box.GetNumberOfVisibleLines() / 2)
    {
      // Scroll to to see next lines to see what will send next
      (void)text_box.Scroll(scroll + 1);
    }
    // Go to next line
    (void)text_box.Select(select + 1);
  }

  // Can't go further - end of program
  bool moved = (select != text_box.GetSelect());
  // Count line
  if(moved) shown_line++;

  return moved;
}

// *****************************************************************************
// ***   Private: ResetSelector   **********************************************
// *****************************************************************************
void ProgramStream::ResetSelector()
{
  // Blue for a program in memory, red for a streamed one
  text_box.SetSelectorColor((text_box.GetText() == nullptr) ? TextLines::COLOR_RED : TextLines::COLOR_BLUE);
  // Filled: nothing is running yet
  text_box.SetSelectorFill(0u);
}

// *****************************************************************************
// ***   Private: UpdateShownLine   ********************************************
// *****************************************************************************
void ProgramStream::UpdateShownLine(uint32_t max_lines)
{
  // Line to show. By default - the one that is shown already.
  uint32_t target = shown_line;

  // Controller executes lines later than it receives them. Lines are sent
  // with N word and controller reports the number of the line it executes
  // if $10 bit 2 is on - line_mode is set from it when Run is pressed.
  if(line_mode == LINE_EXECUTED)
  {
    // Number is used only after the first numbered line is acknowledged. A
    // report without number changes nothing.
    uint32_t line_number = line_number_valid ? grbl_comm.GetLineNumber() : 0u;
    // Number has to be one of ours. Never go back.
    if((line_number <= send_line) && (line_number > exec_line)) exec_line = line_number;
    // Show the line that is executed
    target = exec_line;
  }
  else // line_mode == LINE_SENT
  {
    // No line numbers from controller - show the line that will be sent next
    target = send_line + 1u;
  }

  // Go to the line, but not too many at once: for a streamed program every
  // line is read from SD card
  for(; (shown_line < target) && (max_lines != 0u); max_lines--)
  {
    if(!ShowNextLine()) break;
  }
}

// *****************************************************************************
// ***   Public: StripLineNumbers   ********************************************
// *****************************************************************************
void ProgramStream::StripLineNumbers(char* text)
{
  const char* src = text;
  char* dst = text;
  // State of the current line
  bool line_start = true;   // Nothing but spaces so far
  bool keep_line = false;   // Not a g-code - leave it as it is
  bool semicolon = false;   // Inside of ; comment
  bool parentheses = false; // Inside of ( ) comment
  bool name = false;        // Inside of < > name of parameter or subroutine

  if(text != nullptr)
  {
    while(*src != '\0')
    {
      char c = *src;
      // End of line - new line starts from scratch
      if((c == '\n') || (c == '\r'))
      {
        line_start = true;
        keep_line = semicolon = parentheses = name = false;
      }
      else
      {
        // First character of the line. System commands are '$' and '[':
        // "$N0=G54" is a startup line, not a line number.
        if(line_start && (c != ' ') && (c != '\t'))
        {
          line_start = false;
          keep_line = (c == '$') || (c == '[');
        }
        if(keep_line || semicolon)
        {
          ; // Nothing to look for till the end of line
        }
        else if(parentheses)
        {
          if(c == ')') parentheses = false;
        }
        else if(name)
        {
          if(c == '>') name = false;
        }
        else if(c == ';')
        {
          semicolon = true;
        }
        else if(c == '(')
        {
          parentheses = true;
        }
        else if(c == '<')
        {
          name = true;
        }
        else if(((c == 'N') || (c == 'n')) && (src[1] >= '0') && (src[1] <= '9'))
        {
          // Line number: skip the letter and all digits
          src++;
          while((*src >= '0') && (*src <= '9')) src++;
          // Skip the space after it too if there is nothing or a space before
          if((*src == ' ') && ((dst == text) || (dst[-1] == ' ') || (dst[-1] == '/') || (dst[-1] == '\n') || (dst[-1] == '\r'))) src++;
          // Nothing to copy
          continue;
        }
        else
        {
          ; // Do nothing - MISRA rule
        }
      }
      // Copy character
      *dst++ = c;
      src++;
    }
    // Null-terminate result
    *dst = '\0';
  }
}

// *****************************************************************************
// ***   Public: BuildCommand   ************************************************
// *****************************************************************************
bool ProgramStream::BuildCommand(const char* line, uint32_t number, char* cmd, uint32_t size)
{
  bool result = false;
  uint32_t n = 0u;

  // Skip leading spaces
  while((*line == ' ') || (*line == '\t')) line++;

  // System commands and program start/end mark aren't g-code: send as is
  if((*line == '$') || (*line == '[') || (*line == '%'))
  {
    for(; (*line != '\0') && (*line != '\n') && (*line != '\r') && (n < size - 2u); line++) cmd[n++] = *line;
    result = true;
  }
  else
  {
    // Block delete character have to stay first: controller skips the line
    // if block delete switch is on
    if(*line == '/')
    {
      cmd[n++] = '/';
      line++;
    }
    // Line number goes first: it is the only place where controller takes
    // it for every kind of line. Controller refuses numbers above its limit:
    // lines after that go without.
    if(number <= MAX_LINE_NUMBER) n += (uint32_t)snprintf(&cmd[n], size - n, "N%lu", (unsigned long)number);
    // Position where the line itself starts
    uint32_t start = n;
    bool parentheses = false;
    // Copy line without ';' comment: controller only cuts it off. Comments in
    // parentheses stay: controller handles them.
    for(; (*line != '\0') && (*line != '\n') && (*line != '\r') && (n < size - 2u); line++)
    {
      // Comment till the end of line, but ';' inside parentheses is a text
      if((*line == ';') && !parentheses) break;
      // Track comment in parentheses
      if(*line == '(')
      {
        parentheses = true;
      }
      else if(*line == ')')
      {
        parentheses = false;
      }
      else
      {
        ; // Do nothing - MISRA rule
      }
      cmd[n++] = *line;
    }
    // Remove trailing spaces
    while((n > start) && ((cmd[n - 1u] == ' ') || (cmd[n - 1u] == '\t'))) n--;
    // If nothing left - there is nothing to send
    result = (n > start);
  }
  // Since CR and LF are stripped out, we have to add it
  cmd[n++] = '\r';
  cmd[n] = '\0';

  return result;
}

// *****************************************************************************
// ***   Private: ProcessSpeedFeed   *******************************************
// *****************************************************************************
Result ProgramStream::ProcessSpeedFeed()
{
  Result result = Result::RESULT_OK;

  // Update feed if necessary. One step at a timer tick.
  if(feed_val > 0)
  {
    if(feed_val > 10)
    {
      result = grbl_comm.FeedCoarsePlus();
      feed_val -= 10;
    }
    else
    {
      result = grbl_comm.FeedFinePlus();
      feed_val--;
    }
  }
  else if(feed_val < 0)
  {
    if(feed_val < -10)
    {
      result = grbl_comm.FeedCoarseMinus();
      feed_val += 10;
    }
    else
    {
      result = grbl_comm.FeedFineMinus();
      feed_val++;
    }
  }
  else
  {
    ; // Do nothing - MISRA rule
  }

  // Update speed if necessary. One step at a timer tick.
  if(speed_val > 0)
  {
    if(speed_val > 10)
    {
      result = grbl_comm.SpeedCoarsePlus();
      speed_val -= 10;
    }
    else
    {
      result = grbl_comm.SpeedFinePlus();
      speed_val--;
    }
  }
  else if(speed_val < 0)
  {
    if(speed_val < -10)
    {
      result = grbl_comm.SpeedCoarseMinus();
      speed_val += 10;
    }
    else
    {
      result = grbl_comm.SpeedFineMinus();
      speed_val++;
    }
  }
  else
  {
    ; // Do nothing - MISRA rule
  }

  // As a code: Result has no copy constructor of its own
  return Result((Result::ResultCode)result);
}

// *****************************************************************************
// ***   Public: IsProgramFile   ***********************************************
// *****************************************************************************
bool ProgramStream::IsProgramFile(const char* name, bool is_dir)
{
  // Check extension - we want .gc* or .nc* or .tap
  bool add_file = false;
  uint32_t i = (uint32_t)strlen(name);
  // Check extension (only if the name is long enough, otherwise i -= 3u underflows)
  for(i -= ((i >= 3u) ? 3u : 0u); i > 0u; i--)
  {
    // Find first '.' from the end to find extension
    if(name[i] == '.')
    {
      // Check if extension is .nc* or .gc*
      if(((tolower(name[i + 1u]) == 'g') || (tolower(name[i + 1u]) == 'n')) && (tolower(name[i + 2u]) == 'c'))
      {
        add_file = true;
      }
      // Check if extension is .tap
      else if((tolower(name[i + 1u]) == 't') && (tolower(name[i + 2u]) == 'a') && (tolower(name[i + 3u]) == 'p'))
      {
        add_file = true;
      }
      else
      {
        ; // Do nothing - MISRA rule
      }
      // Extension can be only after the last point
      break;
    }
  }
  // It should be a file with the proper extension, not a directory
  return (add_file && !is_dir);
}

// *****************************************************************************
// ***   Public: FormatMenuItem   **********************************************
// *****************************************************************************
void ProgramStream::FormatMenuItem(char* buf, uint32_t size, const char* name, uint32_t file_size)
{
  (void)snprintf(buf, size, "%-19.19s%12lub", name, (unsigned long)file_size);
}

// *****************************************************************************
// ***   Public: PrepareOpen   *************************************************
// *****************************************************************************
void ProgramStream::PrepareOpen()
{
  // Clear text box
  (void)text_box.SetText(nullptr);
  // We may have file open - close it
  CloseFiles();
  // Clear current data to show available memory
  ReleaseDataPointer();
}

// *****************************************************************************
// ***   Public: Load   ********************************************************
// *****************************************************************************
void ProgramStream::Load(const char* name)
{
  // Open file
  bool opened = (name != nullptr) && SDFile.Open(name);
  if(opened)
  {
    // Get file size
    uint32_t fsize = SDFile.Size() + 1u;
    // Allocate memory for data
    (void)AllocateDataBuffer(fsize);
    // Check if allocation was successful
    if(p_text != nullptr)
    {
      // Read bytes
      uint32_t wbytes = 0u;
      // Read text
      bool read_ok = SDFile.Read(p_text, fsize, wbytes);
      // More than the size read: the file changed, refused(the 3.5" would
      // write the terminator past the buffer)
      if(wbytes >= fsize)
      {
        wbytes = fsize - 1u;
        read_ok = false;
      }
      // And null-terminator to it
      p_text[wbytes] = 0x00;
      // Program is kept and shown without its own line numbers
      StripLineNumbers(p_text);
      // Check read result: on SD error a partial read would be displayed and
      // runnable as a valid program with the tail missing
      if(!read_ok || (wbytes != fsize - 1u))
      {
        // Release partially read data
        ReleaseDataPointer();
        // Show an error message instead of the partially read program
        (void)text_box.SetText("; File read error!");
      }
      // Set text to text box
      else if(!text_box.SetText(p_text))
      {
        // If program contains lines longer than 80 characters - show message
        (void)text_box.SetText("; Program contain lines longer\n\r; than 80 characters");
      }
      else
      {
        ; // Do nothing - MISRA rule
      }
      // Close file
      SDFile.Close();
    }
    else
    {
      // Show message before the check: file is big(it doesn't fit into
      // memory) and check can take a few seconds
      host.ShowBusy(true);

      // Current line number(1-based) for error reporting
      uint32_t line_n = 1u;
      // Current line length(line ending characters aren't counted)
      uint32_t line_len = 0u;
      // Number of the first line that is too long(0 - all lines are ok)
      uint32_t long_line_n = 0u;
      // Read bytes count
      uint32_t rb = 0u;
      // Read result: an error mid-scan leaves the tail of the file unchecked
      // and must not pass the check
      bool check_ok = true;
      // Chunk buffer
      char chunk[256u];

      // Walk through the whole file to find lines longer than the line
      // buffer: discovering such line mid-run would stop the program, so it
      // is better to refuse the file at open.
      while((check_ok = SDFile.Read(chunk, sizeof(chunk), rb)) && (rb > 0u))
      {
        for(uint32_t i = 0u; i < rb; i++)
        {
          if(chunk[i] == '\n')
          {
            // End of line - count it and reset length
            line_n++;
            line_len = 0u;
          }
          else if(chunk[i] != '\r')
          {
            // Count content character and check the limit
            line_len++;
            if(line_len > TextLines::MAX_LINE_LEN)
            {
              long_line_n = line_n;
              break;
            }
          }
          else
          {
            ; // Do nothing - MISRA rule
          }
        }
        // Break outer cycle if too long line is found
        if(long_line_n != 0u) break;
      }

      host.ShowBusy(false);

      // If read failed mid-scan: the unchecked tail can still contain a long
      // line, so the file must be refused, not treated as checked.
      if(!check_ok)
      {
        // Close file - program can't be streamed safely
        SDFile.Close();
        // Clear text buffer
        (void)text_box.SetText(nullptr);
        // Show the reason
        (void)text_box.AddLine("; File read error");
      }
      // If program contains a line that is too long
      else if(long_line_n != 0u)
      {
        // Close file - program can't be streamed safely
        SDFile.Close();
        // Clear text buffer to switch into line mode
        (void)text_box.SetText(nullptr);
        // Show the reason with the line number
        char err_str[32u];
        (void)snprintf(err_str, sizeof(err_str), "; Line %lu is longer", (unsigned long)long_line_n);
        (void)text_box.AddLine(err_str);
        (void)text_box.AddLine("; than 80 characters!");
      }
      else
      {
        // Back to the beginning after the check: lines for sending are read
        // from there
        (void)SDFile.Seek(0u);

        // Clear text buffer to switch into line mode
        (void)text_box.SetText(nullptr);

        // Open the same file once more to have the second position in it:
        // text box shows the line that is executed, which is far behind the
        // line that is sent. Both are opened for reading only.
        disp_end = false;
        if(!disp_file.Open(name))
        {
          // Close file - we can't continue
          CloseFiles();
          // Show message
          (void)text_box.SetText("; File read error");
        }
        else
        {
          // Buffer to read string
          char str[128] = {0};
          // Fill all visible lines
          for(int32_t i = 0; i < text_box.GetNumberOfVisibleLines(); i++)
          {
            // Read line from file, break the cycle at the end of file
            if(!disp_file.Gets(str, sizeof(str)))
            {
              // Close file - we can't continue
              CloseFiles();
              // Show message
              (void)text_box.SetText("; File read error");
              // Break the cycle
              break;
            }
            // Null-terminate just in case
            str[sizeof(str) - 1u] = '\0';
            // A line longer than the limit + CR & LF: should never happen
            // after the check above - kept as a backstop.
            if(strlen(str) > TextLines::MAX_LINE_LEN + 2u)
            {
              // Close file - we can't continue
              CloseFiles();
              // Show message
              (void)text_box.SetText("; Program contain lines longer\n\r; than 80 characters");
              // Break the cycle
              break;
            }
            else
            {
              // Program is shown without its own line numbers
              StripLineNumbers(str);
              // Set this line to text_box
              (void)text_box.AddLine(str);
            }
          }
        }
      }
    }
  }
  else
  {
    // If the file can't be opened
    (void)text_box.SetText("; Error open file!");
  }

  // Selector for this text
  ResetSelector();
}

// *****************************************************************************
// ***   Public: LoadCancelled   ***********************************************
// *****************************************************************************
void ProgramStream::LoadCancelled()
{
  // Set cancel text
  (void)text_box.SetText("; Cancel pressed in open dialog");
  // Selector for this text
  ResetSelector();
}

// *****************************************************************************
// ***   Private: CloseFiles   *************************************************
// *****************************************************************************
void ProgramStream::CloseFiles()
{
  // File that isn't open is fine
  SDFile.Close();
  // Second position in the same file, if there is one
  disp_file.Close();
}

// *****************************************************************************
// ***   Public: AllocateDataBuffer   ******************************************
// *****************************************************************************
char* ProgramStream::AllocateDataBuffer(uint32_t& size)
{
  // Always release data buffer before allocate it again
  ReleaseDataPointer();

  // If size is zero
  if(size == 0u)
  {
    // Largest available block, with the heap block overhead reserved
    uint32_t largest = host.LargestFreeBlock();
    size = (largest > 32u) ? (largest - 32u) : 0u;
  }

  // Allocate memory for data. Zero size is degenerate - nothing can be
  // stored in such buffer.
  p_text = (size != 0u) ? host.Allocate(size) : nullptr;
  // If allocation is successful
  if(p_text != nullptr)
  {
    // Add null-terminator to the first element
    p_text[0] = '\0';
  }
  else
  {
    // If allocation unsuccessful - clear size
    size = 0u;
  }
  // Set buffer(or nullptr) to textbox
  (void)text_box.SetText(p_text);
  // Return result
  return p_text;
}

// *****************************************************************************
// ***   Public: ReleaseDataPointer   ******************************************
// *****************************************************************************
void ProgramStream::ReleaseDataPointer()
{
  // Set null data pointer before the buffer goes
  (void)text_box.SetText(nullptr);
  // If buffer was previously allocated
  if(p_text != nullptr)
  {
    host.Free(p_text);
    p_text = nullptr;
  }
}
