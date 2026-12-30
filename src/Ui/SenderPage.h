//******************************************************************************
//  @file SenderPage.h
//
//  @details The GCODE SENDER page: SmartPendant's ProgramSender on the 7"
//           screen, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  Phase 2 of the screens port(README "Screens port"). The streaming and
//  loading are Logic/ProgramStream(host-tested against the real GrblComm);
//  this is the 3.5" screen around it:
//   - the program(TextView): blue selector for a program in memory, red for
//     one streamed from the SD card; while it runs the selector follows the
//     line the controller executes(filled) or the line sent next(frame);
//   - FEED and SPEED override windows: while a program runs the knob changes
//     the selected one(tap to select; red border, green selected), otherwise
//     it moves the selection in a program in memory;
//   - F and M: flood and mist coolant toggles, only while a program runs;
//   - the positions of three axes, the largest free memory block;
//   - soft buttons Run(Start, else the frame's Run/Hold), Open(the program
//     files of the SD card's root folder: .nc*, .gc*, .tap; 32 at most) and
//     Stop(stops streaming, then the frame's Stop/Reset/Unlock).
//  While a program runs Open is disabled and the page can't be changed.
//  Leaving the page stops streaming(as on the 3.5").
//  7" differences: a program up to IN_MEMORY_MAX bytes is loaded into
//  memory, a bigger one is streamed(the 3.5" took whatever fit in its RAM);
//  the list shows name and size in two columns.
//  Before the grblHAL link runs('g') nothing is sent.
//
//******************************************************************************

#ifndef SenderPage_h
#define SenderPage_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <atomic>
#include "Ui/IPage.h"
#include "Ui/Input.h"
#include "Ui/MenuList.h"
#include "Ui/SoftButton.h"
#include "Ui/TextView.h"
#include "Ui/UiKit.h"
#include "Logic/ProgramStream.h"
#include "Port/SdProgramFile.h"

// *****************************************************************************
// ***   SenderPage Class   ****************************************************
// *****************************************************************************
class SenderPage : public IPage, public IInput, public IStreamHost
{
  public:
    // Program files in the list at most(as the 3.5")
    static constexpr uint32_t MENU_CNT = 32u;
    // Biggest program kept in memory: reading it blocks the screen, at the
    // SD card's 4 MHz about half a second
    static constexpr uint32_t IN_MEMORY_MAX = 256u * 1024u;

    // *************************************************************************
    // ***   Public: Constructor   *********************************************
    // *************************************************************************
    SenderPage();

    // *************************************************************************
    // ***   Public: IsProgramRunning - from any task(the panel)   ***********
    // *************************************************************************
    static inline bool IsProgramRunning(void) {return running.load();}

    // *************************************************************************
    // ***   Public: IPage   ***************************************************
    // *************************************************************************
    virtual const char* GetName(void) const {return "GCODE SENDER";}
    virtual Result Create(lv_obj_t* area);
    virtual Result Setup(void);
    virtual Result Show(void);
    virtual Result Hide(void);
    virtual Result TimerExpired(uint32_t interval);
    virtual Result ProcessCallback(const void* ptr);

    // *************************************************************************
    // ***   Public: OnKey, OnKnob   *******************************************
    // *************************************************************************
    virtual void OnKey(const Keys::Event& e) {(void)e;}
    virtual void OnKnob(int32_t clicks);

    // *************************************************************************
    // ***   Public: IStreamHost   *********************************************
    // *************************************************************************
    virtual void ShowMessage(const char* title, const char* text);
    virtual void ShowBusy(bool on);
    virtual char* Allocate(uint32_t size);
    virtual void Free(char* p);
    virtual uint32_t LargestFreeBlock(void);

  private:
    static constexpr uint32_t AXIS_ROWS = 3u;
    static std::atomic<bool> running;

    TextLines lines;
    TextView view;
    SdProgramFile send_file;
    SdProgramFile disp_file;
    ProgramStream stream;

    // Open dialog: the list text of each file, checked again on select
    MenuList menu;
    char menu_text[MENU_CNT][ProgramStream::MENU_ITEM_LEN + 1u] = {{0}};

    // Overrides and coolant
    SoftButton feed_dw;
    SoftButton speed_dw;
    bool overrides_active = false;
    bool feed_selected = false;
    bool speed_selected = false;
    SoftButton flood_btn;
    SoftButton mist_btn;

    // Positions
    lv_obj_t* axis_box[AXIS_ROWS] = {nullptr};
    UiKit::Text axis_name[AXIS_ROWS] = {};
    UiKit::Text axis_val[AXIS_ROWS] = {};
    uint32_t axis_rows = 0u;

    UiKit::Text mem_info = {};
    bool shown = false;

    // *************************************************************************
    // ***   Private: SetOverrides - the windows' borders   ******************
    // *************************************************************************
    void SetOverrides(bool active, bool feed, bool speed);

    // *************************************************************************
    // ***   Private: OpenList - Open pressed   *******************************
    // *************************************************************************
    void OpenList(void);

    // *************************************************************************
    // ***   Private: CloseList - back to the program   *********************
    // *************************************************************************
    void CloseList(void);

    // *************************************************************************
    // ***   Private: FindFile - the file of a list row, checked   *********
    // *************************************************************************
    bool FindFile(int32_t pos, char* name, uint32_t size);

    // *************************************************************************
    // ***   Private: OnButton - SoftButton callback   *************************
    // *************************************************************************
    static void OnButton(void* param, const void* ptr);

    // *************************************************************************
    // ***   Private: OnMenuOk, OnMenuCancel   *********************************
    // *************************************************************************
    static void OnMenuOk(void* param, int32_t pos);
    static void OnMenuCancel(void* param, int32_t pos);
};

#endif
