//******************************************************************************
//  @file TextLines.cpp
//
//  @details The 3.5" pendant's TextBox without its drawing, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "TextLines.h"

// *****************************************************************************
// ***   Public: Setup   *******************************************************
// *****************************************************************************
void TextLines::Setup(int32_t rows)
{
  // Can't have more visible lines than rows
  visible_cnt = (rows < 1) ? 1 : rows;
  if(visible_cnt > (int32_t)MAX_ROWS) visible_cnt = (int32_t)MAX_ROWS;
  for(uint32_t i = 0u; i < MAX_ROWS; i++)
  {
    row_idx[i] = (uint8_t)i;
  }
  change_cnt++;
}

// *****************************************************************************
// ***   Public: SetText   *****************************************************
// *****************************************************************************
bool TextLines::SetText(const char* text)
{
  bool lines_fit = true;
  // Clear lines counter
  lines_cnt = 0;
  // Save text pointer
  p_text = text;
  // Clear scroll counter
  scroll_pos = 0;
  // Set scroll pointer
  p_scroll = text;
  // Rows in their order again
  for(uint32_t i = 0u; i < MAX_ROWS; i++)
  {
    row_idx[i] = (uint8_t)i;
  }
  // If pointer isn't nullptr
  if(text != nullptr)
  {
    // Pointer to text
    const char *ptr = p_text;
    // Empty lines at the beginning aren't shown, as any other empty line
    while((*ptr == '\n') || (*ptr == '\r')) ptr++;
    // Count how many lines text have
    while(*ptr != '\0')
    {
      // Save pointer to calculate line length
      const char *start_ptr = ptr;
      // Increase lines count
      lines_cnt++;
      // Skip all characters until end of line or end of string
      while((*ptr != '\n') && (*ptr != '\r') && (*ptr != '\0')) ptr++;
      // Length of the line content only, before its CR/LF: the same limit
      // as the SD card check
      if((uint32_t)(ptr - start_ptr) > MAX_LINE_LEN) lines_fit = false;
      // Skip all CR LF symbols(line's own ending and the empty lines after it)
      while((*ptr == '\n') || (*ptr == '\r')) ptr++;
    }
  }
  else
  {
    // Clear all strings
    for(int32_t i = 0; i < visible_cnt; i++)
    {
      str_text[i][0] = '\0';
    }
  }
  change_cnt++;
  // Select and scroll to first line
  (void)Select(0);
  // Return flag
  return lines_fit;
}

// *****************************************************************************
// ***   Public: AddLine   *****************************************************
// *****************************************************************************
Result TextLines::AddLine(const char* text)
{
  Result result = Result::ERR_CANNOT_EXECUTE;

  // Line mode available only if we have not text set
  if(p_text == nullptr)
  {
    // Add new line sequentially
    if(lines_cnt < visible_cnt)
    {
      // Copy text
      (void)Strncpy(str_text[row_idx[lines_cnt]], text, VISIBLE_LEN + 1u);
    }
    else // Shift all lines by one and add new one as last
    {
      uint8_t first = row_idx[0];
      // Shift all lines by one
      for(int32_t i = 0; i < visible_cnt - 1; i++)
      {
        row_idx[i] = row_idx[i + 1];
      }
      // The first row's buffer is the last line now
      row_idx[visible_cnt - 1] = first;
      // Copy text
      (void)Strncpy(str_text[first], text, VISIBLE_LEN + 1u);
    }

    // Increase line counter. This counter shows how many lines we added so far,
    // but previous lines data that not fit into visible lines are lost.
    lines_cnt++;
    change_cnt++;

    // Input parameter is ok
    result = Result::RESULT_OK;
  }

  // Return result
  // As a code: Result has no copy constructor of its own
  return Result((Result::ResultCode)result);
}

// *****************************************************************************
// ***   Public: Select   ******************************************************
// *****************************************************************************
Result TextLines::Select(int32_t n)
{
  Result result = Result::ERR_BAD_PARAMETER;

  int32_t max_select = (p_text == nullptr) ? (visible_cnt - 1) : (lines_cnt - 1);

  // Check if requested position in range. If we don't have pointer to text,
  // we can't select
  if((n >= 0) && (n <= max_select))
  {
    // Change select position only
    select_pos = n;

    // If selected position before scroll position - scroll to show selection
    if((select_pos < scroll_pos) || (select_pos == 0))
    {
      (void)Scroll(select_pos);
    }

    // If selected position after scroll position - scroll to show selection
    if(select_pos > scroll_pos + visible_cnt - 1)
    {
      (void)Scroll(select_pos - (visible_cnt - 1));
    }

    change_cnt++;

    // Input parameter is ok
    result = Result::RESULT_OK;
  }

  // Return result
  // As a code: Result has no copy constructor of its own
  return Result((Result::ResultCode)result);
}

// *****************************************************************************
// ***   Public: Scroll   ******************************************************
// *****************************************************************************
Result TextLines::Scroll(int32_t n)
{
  Result result = Result::ERR_INVALID_ITEM;

  // Scroll position can be in range 0 ... lines_cnt - 1, and minus visible
  // lines to not to scroll more than we can
  if(n > (lines_cnt - visible_cnt)) n = (lines_cnt - visible_cnt);
  if(n <= 0) n = 0;
  // Calculate difference, if requested line is 0, the difference should be 0 too
  int32_t scroll_diff = n ? (n - scroll_pos) : 0;

  // We really need to scroll only if scroll position is different or if it
  // zero and we can scroll only if pointer isn't null
  if(((scroll_diff != 0) || (n == 0)) && (p_text != nullptr))
  {
    // Pointer to text
    const char *ptr = p_scroll;

    // Search first scrolled line forward
    if(scroll_diff > 0)
    {
      // Count how many lines text have
      while(scroll_diff && (*ptr != '\0'))
      {
        // Decrease scroll difference
        scroll_diff--;
        // Skip all characters until end of line or end of string
        while((*ptr != '\n') && (*ptr != '\r') && (*ptr != '\0')) ptr++;
        // Skip all CR LF symbols
        while((*ptr == '\n') || (*ptr == '\r')) ptr++;
      }
    }
    else if(scroll_diff < 0) // Search first scrolled line backward
    {
      // Find CR or LF character of previous line
      while((*ptr != '\n') && (*ptr != '\r') && (ptr > p_text)) ptr--;
      // Count how many lines text have
      while(scroll_diff && (ptr > p_text))
      {
        // Increase scroll difference
        scroll_diff++;
        // Skip all CR LF symbols
        while(((*ptr == '\n') || (*ptr == '\r')) && (ptr > p_text)) ptr--;
        // Skip all characters until end of line or end of string
        while(((*ptr != '\n') && (*ptr != '\r')) && (ptr > p_text)) ptr--;
      }
      // Since we ended up search on previous line CR or LF character -
      // increase pointer by one
      if(ptr != p_text) ptr++;
    }
    else // if(scroll_diff == 0)
    {
      // Set scroll pointer to the text itself
      ptr = p_text;
      // Scrolling starts from the first line: from the text itself the
      // empty lines before it would count as a line and the rows would lag
      // the selection by one(the 3.5" TextBox does that - a difference)
      while((*ptr == '\n') || (*ptr == '\r')) ptr++;
    }
    // Update scroll pointer
    p_scroll = ptr;
    // Save requested scroll value
    scroll_pos = n;

    // Index of line
    int32_t idx = 0;
    // Copy text to all visible lines
    for(; idx < visible_cnt;)
    {
      // Skip CR LF
      while((*ptr == '\n') || (*ptr == '\r')) ptr++;
      // If reached end of string - break the cycle
      if(*ptr == 0) break;
      // Copy text
      ptr = &ptr[Strncpy(str_text[idx], ptr, VISIBLE_LEN + 1u)];
      // Increase line index
      idx++;
      // If we set at least one string
      result = Result::RESULT_OK;
    }
    // Clear remaining lines
    for(; idx < visible_cnt; idx++)
    {
      str_text[idx][0] = '\0';
    }
    change_cnt++;
  }
  else
  {
    // If we set at least one string
    result = Result::RESULT_OK;
  }

  // Return result
  // As a code: Result has no copy constructor of its own
  return Result((Result::ResultCode)result);
}

// *****************************************************************************
// ***   Public: SetSelectorColor   ********************************************
// *****************************************************************************
void TextLines::SetSelectorColor(uint32_t color)
{
  if(color != selector_color)
  {
    selector_color = color;
    change_cnt++;
  }
}

// *****************************************************************************
// ***   Public: SetSelectorFill   *********************************************
// *****************************************************************************
void TextLines::SetSelectorFill(uint8_t fill)
{
  if(fill != selector_fill)
  {
    selector_fill = fill;
    change_cnt++;
  }
}

// *****************************************************************************
// ***   Public: GetRow   ******************************************************
// *****************************************************************************
const char* TextLines::GetRow(int32_t row) const
{
  const char* text = "";
  if((row >= 0) && (row < visible_cnt))
  {
    text = str_text[row_idx[row]];
  }
  return text;
}

// *****************************************************************************
// ***   Private: Strncpy function   *******************************************
// *****************************************************************************
uint32_t TextLines::Strncpy(char *dst, const char *src, uint32_t n)
{
  uint32_t i = 0u;
  // Copy string
  for(; i < n - 1u; i++)
  {
    if((src[i] != '\0') && (src[i] != '\n') && (src[i] != '\r'))
    {
      dst[i] = src[i];
    }
    else
    {
      break;
    }
  }
  // Terminate string
  dst[i] = '\0';
  // Skip line to the end
  while((src[i] != '\0') && (src[i] != '\n') && (src[i] != '\r')) i++;
  // Return string length
  return i;
}
