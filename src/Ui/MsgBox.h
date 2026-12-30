//******************************************************************************
//  @file MsgBox.h
//
//  @details Message box of the operator UI: the 3.5" pendant's MsgBox, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  As on the 3.5" pendant: a title and a text over a shadow that covers the
//  whole screen, Continue(Face Left) and Cancel(Face Right) in the places of
//  the soft buttons. Shown, it takes every button and the knob(they do
//  nothing else meanwhile). A modal box(SetModal(true)) has no buttons and
//  is closed by its owner. On Continue or Cancel it hides itself and calls
//  the callback with its own address; GetResult() says which: RESULT_OK
//  for Continue, ERR_CANCEL for Cancel.
//
//******************************************************************************

#ifndef MsgBox_h
#define MsgBox_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/PendantLogic.h"
#include "Ui/Input.h"
#include "Ui/SoftButton.h"

// *****************************************************************************
// ***   MsgBox Class   ********************************************************
// *****************************************************************************
class MsgBox : public IInput
{
  public:
    // *************************************************************************
    // ***   Public: Create - once, after LVGL started   ***********************
    // *************************************************************************
    void Create(void);

    // *************************************************************************
    // ***   Public: Setup - title and text(copied); not modal   **************
    // *************************************************************************
    void Setup(const char* title, const char* text);

    // *************************************************************************
    // ***   Public: SetCallback   *********************************************
    // *************************************************************************
    void SetCallback(UiCallback cb, void* param);

    // *************************************************************************
    // ***   Public: SetModal - no buttons   ***********************************
    // *************************************************************************
    inline void SetModal(bool in_modal) {modal = in_modal;}

    // *************************************************************************
    // ***   Public: Show, Hide, IsShow   **************************************
    // *************************************************************************
    void Show(void);
    void Hide(void);
    inline bool IsShow(void) const {return shown;}

    // *************************************************************************
    // ***   Public: GetResult   ***********************************************
    // *************************************************************************
    inline Result GetResult(void) const {return selection;}

    // *************************************************************************
    // ***   Public: OnKey, OnKnob   *******************************************
    // *************************************************************************
    virtual void OnKey(const Keys::Event& e);
    virtual void OnKnob(int32_t clicks) {(void)clicks;}

  private:
    lv_obj_t* shadow = nullptr;
    lv_obj_t* box = nullptr;
    lv_obj_t* title_label = nullptr;
    lv_obj_t* text_label = nullptr;
    SoftButton left_btn;
    SoftButton right_btn;
    UiCallback callback = nullptr;
    void* callback_param = nullptr;
    bool modal = false;
    bool shown = false;
    Result selection = Result::ERR_CANCEL;

    // *************************************************************************
    // ***   Private: OnButton - Continue or Cancel   **************************
    // *************************************************************************
    static void OnButton(void* param, const void* ptr);
};

#endif
