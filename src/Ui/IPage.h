//******************************************************************************
//  @file IPage.h
//
//  @details A page of the operator UI: the 3.5" pendant's IScreen, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  As IScreen, with LVGL's objects made once:
//   Create(area): once, at start; the page makes its objects in area(the
//    frame's screen area, UiKit::AREA_Y.., hidden while the page isn't
//    shown). Objects that must cover the soft buttons(a menu's Select/
//    Cancel) go on Frame::GetScreen().
//   Setup(): IScreen::Setup() - again after the controller settings changed
//    (metric/imperial, mill/lathe), with the page hidden.
//   Show()/Hide(): register/remove button and knob handlers(Ui/Input), as
//    the 3.5" screens do. Anything left set in Hide() outlives the page.
//   TimerExpired(): every UI period while shown.
//   ProcessCallback(): the frame's soft buttons(`ptr == &Frame::
//    GetInstance().GetLeftButton()`) and the page's own; ERR_UNHANDLED_REQUEST
//    lets the frame do the 3.5" default(Run/Hold, Stop/Reset/Unlock).
//
//******************************************************************************

#ifndef IPage_h
#define IPage_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <lvgl.h>
#include "Port/PendantLogic.h"

// *****************************************************************************
// ***   IPage Class   *********************************************************
// *****************************************************************************
class IPage
{
  public:
    virtual ~IPage() {}
    // Header caption(the 3.5" page name)
    virtual const char* GetName(void) const = 0;
    virtual Result Create(lv_obj_t* area) = 0;
    virtual Result Setup(void) = 0;
    virtual Result Show(void) = 0;
    virtual Result Hide(void) = 0;
    virtual Result TimerExpired(uint32_t interval) = 0;
    virtual Result ProcessCallback(const void* ptr) = 0;
};

#endif
