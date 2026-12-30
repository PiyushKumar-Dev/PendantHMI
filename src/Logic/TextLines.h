//******************************************************************************
//  @file TextLines.h
//
//  @details The 3.5" pendant's TextBox without its drawing: the lines of a
//           program and the selection, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  SmartPendant Application/TextBox.*, line for line, with the drawing taken
//  out so Program Sender's streaming can be host-tested with the real
//  selection rules(test/host/program_stream.cpp). Ui/TextView draws it.
//   - SetText(): a whole program in memory. Empty lines don't exist for the
//     text box; false if a line is longer than MAX_LINE_LEN.
//   - AddLine(): line mode(SetText(nullptr) first): only the visible lines,
//     a new one goes at the bottom and the top one is lost - a program
//     streamed from the SD card.
//   - Select()/Scroll() as the 3.5" box; the selector has a colour and a
//     fill(0 filled, otherwise a frame that wide).
//  Differences: a row keeps VISIBLE_LEN characters(the whole line; the 3.5"
//  screen showed 32), there are at most MAX_ROWS rows, GetChangeCount()
//  tells the drawing that something changed, and scrolling of a text that
//  starts with empty lines(the 3.5" rows lag the selection by one there).
//
//******************************************************************************

#ifndef TextLines_h
#define TextLines_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include "Framework/Result.h"

// *****************************************************************************
// ***   TextLines Class   *****************************************************
// *****************************************************************************
class TextLines
{
  public:
    // Maximum length of a line content in characters, without line ending
    // (classic grbl line buffer limit). All checks use this number.
    static const uint32_t MAX_LINE_LEN = 80u;
    // Characters a row keeps
    static const uint32_t VISIBLE_LEN = MAX_LINE_LEN;
    // Rows at most
    static const uint32_t MAX_ROWS = 16u;
    // Selector colours(RGB, as UiKit's COLOR_RED and COLOR_BLUE)
    static const uint32_t COLOR_RED = 0xE53935u;
    static const uint32_t COLOR_BLUE = 0x1E5AA8u;

    // *************************************************************************
    // ***   Public: Setup - rows shown   **************************************
    // *************************************************************************
    void Setup(int32_t rows);

    // *************************************************************************
    // ***   Public: SetText   *************************************************
    // *************************************************************************
    bool SetText(const char* text);

    // *************************************************************************
    // ***   Public: AddLine   *************************************************
    // *************************************************************************
    Result AddLine(const char* text);

    // *************************************************************************
    // ***   Public: GetText - nullptr if lines are added one by one   *******
    // *************************************************************************
    inline const char* GetText() {return p_text;}

    // *************************************************************************
    // ***   Public: GetNumberOfLines   ****************************************
    // *************************************************************************
    inline int32_t GetNumberOfLines() {return lines_cnt;}

    // *************************************************************************
    // ***   Public: GetNumberOfVisibleLines   *********************************
    // *************************************************************************
    inline int32_t GetNumberOfVisibleLines() {return visible_cnt;}

    // *************************************************************************
    // ***   Public: GetSelect   ***********************************************
    // *************************************************************************
    inline int32_t GetSelect() {return select_pos;}

    // *************************************************************************
    // ***   Public: Select   **************************************************
    // *************************************************************************
    Result Select(int32_t n = 0);

    // *************************************************************************
    // ***   Public: GetScroll   ***********************************************
    // *************************************************************************
    inline int32_t GetScroll() {return scroll_pos;}

    // *************************************************************************
    // ***   Public: Scroll   **************************************************
    // *************************************************************************
    Result Scroll(int32_t n = 0);

    // *************************************************************************
    // ***   Public: SetSelectorColor   ****************************************
    // *************************************************************************
    void SetSelectorColor(uint32_t color);

    // *************************************************************************
    // ***   Public: SetSelectorFill - 0 filled, otherwise frame width   *****
    // *************************************************************************
    void SetSelectorFill(uint8_t fill);

    // *************************************************************************
    // ***   Public: drawing: rows, selector, change counter   ***************
    // *************************************************************************
    // Text of a visible row(0 at the top)
    const char* GetRow(int32_t row) const;
    // Row of the selector
    inline int32_t GetSelectorRow() const {return select_pos - scroll_pos;}
    inline uint32_t GetSelectorColor() const {return selector_color;}
    inline uint8_t GetSelectorFill() const {return selector_fill;}
    // Incremented by every change of what is shown
    inline uint32_t GetChangeCount() const {return change_cnt;}

  private:
    // Pointer to text
    const char* p_text = nullptr;
    // Pointer to current scroll position
    const char* p_scroll = nullptr;

    // Rows: visible part of a line + \0. In line mode row_idx[] gives the
    // order(the 3.5" box moves the string pointers).
    char str_text[MAX_ROWS][VISIBLE_LEN + 1u] = {{0}};
    uint8_t row_idx[MAX_ROWS] = {0u};
    // Visible lines count
    int32_t visible_cnt = 0;

    // Current selector color
    uint32_t selector_color = COLOR_RED;
    // Indicate if selector filled or width of the border
    uint8_t selector_fill = 0u;
    // Current TextBox scroll position
    int32_t scroll_pos = 0;
    // Current TextBox select position
    int32_t select_pos = 0;
    // Number of lines in text
    int32_t lines_cnt = 0;
    // What is shown changed
    uint32_t change_cnt = 0u;

    // *************************************************************************
    // ***   Private: Strncpy function   ***************************************
    // *************************************************************************
    static uint32_t Strncpy(char *dst, const char *src, uint32_t n);
};

#endif
