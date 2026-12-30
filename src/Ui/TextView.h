//******************************************************************************
//  @file TextView.h
//
//  @details Drawing of Logic/TextLines: the 3.5" pendant's TextBox on the 7"
//           screen, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  A black box with as many rows as fit, the selector behind the selected
//  row: filled in its colour, or a frame of its width(TextLines::
//  GetSelectorFill()). Update() redraws only after TextLines changed.
//
//******************************************************************************

#ifndef TextView_h
#define TextView_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <lvgl.h>
#include "Logic/TextLines.h"
#include "Ui/UiKit.h"

// *****************************************************************************
// ***   TextView Class   ******************************************************
// *****************************************************************************
class TextView
{
  public:
    // *************************************************************************
    // ***   Public: Create - box in parent, rows set up in lines   ************
    // *************************************************************************
    void Create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, TextLines& lines);

    // *************************************************************************
    // ***   Public: Update - redraw if the lines changed   ********************
    // *************************************************************************
    void Update(void);

    // *************************************************************************
    // ***   Public: Show, Hide   **********************************************
    // *************************************************************************
    void Show(void);
    void Hide(void);

  private:
    static constexpr int32_t PAD = 4;
    lv_obj_t* box = nullptr;
    lv_obj_t* selector = nullptr;
    UiKit::Text row[TextLines::MAX_ROWS] = {};
    int32_t rows = 0;
    int32_t row_h = 0;
    TextLines* text = nullptr;
    // TextLines::GetChangeCount() drawn
    uint32_t drawn = 0u;
    bool valid = false;
};

#endif
