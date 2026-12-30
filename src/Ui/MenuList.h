//******************************************************************************
//  @file MenuList.h
//
//  @details Menu of the operator UI: the 3.5" pendant's Menu, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  As on the 3.5" pendant: rows of text(a name on the left, a value on the
//  right: CreateString()), one selected(blue), moved by the knob; Select
//  (Face Left) calls the enter callback with the selected row, Cancel(Face
//  Right) the escape callback(-1 for an empty menu). While a physical button
//  is held the selection is green(Select) or red(Cancel). The menu takes
//  Face Left, Face Right and the knob while shown; the other buttons stay
//  with what is under it. Select and Cancel are in the places of the soft
//  buttons(over the frame's).
//  Touch(7"; the 3.5" rows can't be touched): a tap on a row selects it, as
//  the knob would.
//
//******************************************************************************

#ifndef MenuList_h
#define MenuList_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/PendantLogic.h"
#include "Ui/Input.h"
#include "Ui/SoftButton.h"

// Menu callback: param as given, pos the row(-1: none)
typedef void (*MenuCallback)(void* param, int32_t pos);

// *****************************************************************************
// ***   MenuList Class   ******************************************************
// *****************************************************************************
class MenuList : public IInput
{
  public:
    static constexpr uint32_t MAX_ROWS = 48u;
    static constexpr int32_t ROW_H = 36;

    // *************************************************************************
    // ***   Public: Create - rows in parent's area, buttons over the frame   *
    // *************************************************************************
    // buttons_parent: where the Select/Cancel buttons go(the frame's screen,
    // so they cover its soft buttons). Hidden until Show().
    void Create(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_obj_t* buttons_parent);

    // *************************************************************************
    // ***   Public: SetCount - rows in use(at most MAX_ROWS)   ****************
    // *************************************************************************
    void SetCount(int32_t cnt);

    // *************************************************************************
    // ***   Public: GetCount   ************************************************
    // *************************************************************************
    inline int32_t GetCount(void) const {return count;}

    // *************************************************************************
    // ***   Public: SetCallback   *********************************************
    // *************************************************************************
    void SetCallback(void* param, MenuCallback ent, MenuCallback esc);

    // *************************************************************************
    // ***   Public: GetCurrentPos - selected row, -1 if none   ****************
    // *************************************************************************
    inline int32_t GetCurrentPos(void) const {return cur_pos;}

    // *************************************************************************
    // ***   Public: CreateString - name and value of a row   ******************
    // *************************************************************************
    Result CreateString(int32_t item, const char* str1, const char* str2 = "");

    // *************************************************************************
    // ***   Public: SetButtonText - texts of Select and Cancel   **************
    // *************************************************************************
    void SetButtonText(const char* left, const char* right);

    // *************************************************************************
    // ***   Public: Show, Hide, IsShow   **************************************
    // *************************************************************************
    void Show(void);
    void Hide(void);
    inline bool IsShow(void) const {return shown;}

    // *************************************************************************
    // ***   Public: OnKey, OnKnob   *******************************************
    // *************************************************************************
    virtual void OnKey(const Keys::Event& e);
    virtual void OnKnob(int32_t clicks);

  private:
    struct Row
    {
      lv_obj_t* obj;
      lv_obj_t* name;
      lv_obj_t* value;
    };
    lv_obj_t* list = nullptr;
    Row row[MAX_ROWS] = {};
    int32_t count = 0;
    int32_t cur_pos = -1;
    uint32_t sel_color = 0u;
    SoftButton left_btn;
    SoftButton right_btn;
    void* cb_param = nullptr;
    MenuCallback func_ent = nullptr;
    MenuCallback func_esc = nullptr;
    bool shown = false;

    // *************************************************************************
    // ***   Private: Select - move the selection   ****************************
    // *************************************************************************
    void Select(int32_t pos, uint32_t color);

    // *************************************************************************
    // ***   Private: OnButton - Select or Cancel tapped   *********************
    // *************************************************************************
    static void OnButton(void* param, const void* ptr);

    // *************************************************************************
    // ***   Private: OnRow - a row tapped   ***********************************
    // *************************************************************************
    static void OnRow(lv_event_t* e);
};

#endif
