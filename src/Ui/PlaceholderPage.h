//******************************************************************************
//  @file PlaceholderPage.h
//
//  @details A page of the screens port not ported yet, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Phase 0 of the screens port(README "Screens port"): every 3.5" page is in
//  the header with this page in its place until its phase. It shows the
//  name, the phase, the last pendant button event and the knob, and keeps
//  the frame's soft buttons(Run/Hold, Stop/Reset/Unlock texts; the frame
//  sends nothing in phase 0). With a bench menu(SetBench()) it also offers
//  the message box, the value box and the bench screens(Machine, Panel
//  test, link Settings) - for testing the buttons, the knob and touch.
//
//******************************************************************************

#ifndef PlaceholderPage_h
#define PlaceholderPage_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/IPage.h"
#include "Ui/MenuList.h"
#include "Ui/UiKit.h"

// *****************************************************************************
// ***   PlaceholderPage Class   ***********************************************
// *****************************************************************************
class PlaceholderPage : public IPage, public IInput
{
  public:
    // *************************************************************************
    // ***   Public: Constructor - name and the phase that ports it   ********
    // *************************************************************************
    PlaceholderPage(const char* in_name, uint32_t in_phase) : name(in_name), phase(in_phase) {};

    // *************************************************************************
    // ***   Public: SetBench - the bench menu and its screens   ***************
    // *************************************************************************
    // Before Create(). Screens may be nullptr.
    void SetBench(lv_obj_t* machine, lv_obj_t* panel, lv_obj_t* settings);

    // *************************************************************************
    // ***   Public: IPage   ***************************************************
    // *************************************************************************
    virtual const char* GetName(void) const {return name;}
    virtual Result Create(lv_obj_t* area);
    virtual Result Setup(void);
    virtual Result Show(void);
    virtual Result Hide(void);
    virtual Result TimerExpired(uint32_t interval);
    virtual Result ProcessCallback(const void* ptr);

    // *************************************************************************
    // ***   Public: OnKey, OnKnob - the knob total, for the bench   ***********
    // *************************************************************************
    virtual void OnKey(const Keys::Event& e) {(void)e;}
    virtual void OnKnob(int32_t clicks) {knob_total += clicks;}

  private:
    const char* name;
    uint32_t phase;
    bool bench = false;
    lv_obj_t* bench_scr[3] = {nullptr};
    MenuList menu;
    UiKit::Text key_text = {};
    UiKit::Text knob_text = {};
    UiKit::Text result_text = {};
    int32_t knob_total = 0;

    // *************************************************************************
    // ***   Private: OnMenu - a bench menu row selected   *********************
    // *************************************************************************
    static void OnMenu(void* param, int32_t pos);

    // *************************************************************************
    // ***   Private: OnBox - message or value box closed   ********************
    // *************************************************************************
    static void OnBox(void* param, const void* ptr);
};

#endif
