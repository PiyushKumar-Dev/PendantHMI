//******************************************************************************
//  @file Frame.h
//
//  @details The operator UI frame: the 3.5" pendant's Application on the 7"
//           screen, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  What SmartPendant's Application does, in the loop task(LVGL's):
//   - header: the page name, < and > (Side Left Up / Side Right Up, touch)
//     move one page, no wrap; a tap on the name opens the list of pages;
//   - the pages(IPage) of the mode of operation: MPG, OVERRIDE, POWER FEED,
//     ROTARY TABLE(not lathe), GCODE SENDER, GCODE GENERATOR, PROBE(mill
//     only), SETTINGS; then the I/O status page of the 7" system;
//   - status box: controller state, its status or the panel's message, the
//     panel link or mode(yellow, green while UP with real inputs), the
//     controller's pins(red), and the MPG button(USR): take/release control;
//   - soft buttons(Face Left/Right, touch): the page's, else Run/Hold and
//     Stop/Reset/Unlock;
//   - the message box and the value box shared by all pages;
//   - after a change of the controller settings the pages are set up again
//     (first page shown, navigation enabled, modal boxes closed), and the
//     WORK OFFSET message if the controller doesn't report it;
//   - at start the NVM ERROR message if the settings were defaulted or not
//     read.
//  The CRASH message of the 3.5" pendant(watchdog reset) is not ported.
//
//  Commands to the controller from the frame(Run/Hold, Stop/Reset/Unlock,
//  MPG take/release) are on since phase 1(the MPG page), as on the 3.5".
//  The panel's Cycle Start(RequestCycleStart(), from the panel task) is done
//  in TimerExpired(): Run of the GCODE SENDER page shown in IDLE, otherwise
//  the real-time cycle start(the 3.5" PanelCycleStart()).
//  Before the grblHAL link runs('g') the frame never calls GrblComm commands.
//
//******************************************************************************

#ifndef Frame_h
#define Frame_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/IPage.h"
#include "Ui/Input.h"
#include "Ui/SoftButton.h"
#include "Ui/MsgBox.h"
#include "Ui/ValueBox.h"
#include "Ui/UiKit.h"

// *****************************************************************************
// ***   Frame Class   *********************************************************
// *****************************************************************************
class Frame : public IInput
{
  public:
    // Pages at most
    static constexpr uint32_t MAX_PAGES = 12u;
    // Modes of operation a page is in(PageModes)
    static constexpr uint32_t PM_MILL = 1u << 0u;
    static constexpr uint32_t PM_LASER = 1u << 1u;
    static constexpr uint32_t PM_LATHE = 1u << 2u;
    static constexpr uint32_t PM_UNKNOWN = 1u << 3u;
    static constexpr uint32_t PM_ALL = PM_MILL | PM_LASER | PM_LATHE | PM_UNKNOWN;
    // UI period: TimerExpired() of the frame and the page
    static constexpr uint32_t TIMER_PERIOD_MS = 100u;

    // *************************************************************************
    // ***   Public: Get Instance   ********************************************
    // *************************************************************************
    static Frame& GetInstance(void);

    // *************************************************************************
    // ***   Public: AddPage - before Create(), in header order   **************
    // *************************************************************************
    // settings: the page shown at start when the settings were defaulted
    // (the 3.5" pendant shows its Settings screen then).
    void AddPage(IPage* page, uint32_t modes, bool settings = false);

    // *************************************************************************
    // ***   Public: Create - after LVGL started; doesn't load the screen   ***
    // *************************************************************************
    void Create(void);

    // *************************************************************************
    // ***   Public: GetScreen - the LVGL screen of the frame   ****************
    // *************************************************************************
    inline lv_obj_t* GetScreen(void) const {return scr;}

    // *************************************************************************
    // ***   Public: Process - panel state, knob and wheel, every loop   ****
    // *************************************************************************
    void Process(const PanelLinkCore::Snapshot& s, int32_t knob_count, bool knob_valid,
                 int32_t wheel_count, bool wheel_passed, uint32_t now_ms);

    // *************************************************************************
    // ***   Public: TimerExpired - every TIMER_PERIOD_MS   ********************
    // *************************************************************************
    void TimerExpired(const PanelLinkCore::Snapshot& s);

    // *************************************************************************
    // ***   Public: soft buttons, as Application's   **************************
    // *************************************************************************
    inline SoftButton& GetLeftButton(void) {return left_btn;}
    inline SoftButton& GetRightButton(void) {return right_btn;}
    // Middle button: touch only, as on the 3.5"; hidden unless a page shows it
    inline SoftButton& GetMiddleButton(void) {return middle_btn;}
    // Application::InitSoftButtons(): three buttons a third of the width each,
    // else two halves
    void InitSoftButtons(bool three_buttons = false);
    void UpdateLeftButtonText(void);
    void UpdateLeftButtonIdleText(const char* str = nullptr);
    void UpdateRightButtonText(void);
    void UpdateRightButtonIdleText(const char* str = nullptr);

    // *************************************************************************
    // ***   Public: shared modal boxes   **************************************
    // *************************************************************************
    inline MsgBox& GetMsgBox(void) {return msg_box;}
    inline ValueBox& GetValueBox(void) {return value_box;}

    // *************************************************************************
    // ***   Public: EnableScreenChange, DisableScreenChange   *****************
    // *************************************************************************
    // Disabled by a page that streams a program or probes: header and MPG
    // button do nothing until enabled again.
    void EnableScreenChange(void);
    void DisableScreenChange(void);

    // *************************************************************************
    // ***   Public: SetCycleStartPage - Program Sender   ********************
    // *************************************************************************
    // The page whose Run the panel's Cycle Start presses in IDLE.
    inline void SetCycleStartPage(IPage* p) {cycle_start_page = p;}

    // *************************************************************************
    // ***   Public: RequestCycleStart - the panel's Cycle Start, any task   **
    // *************************************************************************
    // Done by TimerExpired()(loop task): the 3.5" Application::
    // PanelCycleStart() - Program Sender's own start on its page in IDLE,
    // otherwise the real-time cycle start.
    static void RequestCycleStart(void);

    // *************************************************************************
    // ***   Public: ProcessCallback - a button of the frame or a page   *******
    // *************************************************************************
    void ProcessCallback(const void* ptr);

    // *************************************************************************
    // ***   Public: OnKey - Face Left, Face Right, USR   **********************
    // *************************************************************************
    virtual void OnKey(const Keys::Event& e);

  private:
    // *************************************************************************
    // ***   Header: page name, previous and next   ****************************
    // *************************************************************************
    class Header : public IInput
    {
      public:
        void Create(lv_obj_t* parent);
        void SetCaption(const char* text);
        void Enable(bool en);
        inline bool IsEnabled(void) const {return enabled;}
        void Show(void);
        virtual void OnKey(const Keys::Event& e);
        SoftButton btn_left;
        SoftButton btn_right;
        SoftButton caption;
      private:
        bool enabled = true;
    };

    // Pages as added and the ones in the header for the mode of operation
    IPage* page[MAX_PAGES] = {nullptr};
    uint32_t page_modes[MAX_PAGES] = {0u};
    lv_obj_t* page_area[MAX_PAGES] = {nullptr};
    uint32_t page_cnt = 0u;
    // Page shown at start after an NVM error, MAX_PAGES if none
    uint32_t settings_page = MAX_PAGES;
    uint8_t shown_idx[MAX_PAGES] = {0u};
    uint32_t shown_cnt = 0u;
    // Index into shown_idx of the page shown
    uint32_t scr_idx = 0u;
    // Page of RequestCycleStart(), nullptr if none
    IPage* cycle_start_page = nullptr;

    lv_obj_t* scr = nullptr;
    Header header;
    // Page list, opened from the header name
    lv_obj_t* page_list = nullptr;
    SoftButton page_btn[MAX_PAGES];

    // Status box
    lv_obj_t* status_box = nullptr;
    UiKit::Text state_str = {};
    UiKit::Text status_str = {};
    UiKit::Text pins_str = {};
    UiKit::Text panel_str = {};
    uint32_t panel_color = 0u;
    SoftButton mpg_btn;
    uint32_t mpg_color = 0u;

    SoftButton left_btn;
    SoftButton middle_btn;
    SoftButton right_btn;
    MsgBox msg_box;
    ValueBox value_box;

    // *************************************************************************
    // ***   Private: InitHeader - pages of the mode of operation   ************
    // *************************************************************************
    void InitHeader(void);

    // *************************************************************************
    // ***   Private: ChangeScreen - show the page at idx of the header   ******
    // *************************************************************************
    void ChangeScreen(uint32_t idx);

    // *************************************************************************
    // ***   Private: CurrentPage   ********************************************
    // *************************************************************************
    IPage* CurrentPage(void) const;

    // *************************************************************************
    // ***   Private: OpenPageList, ClosePageList   ****************************
    // *************************************************************************
    void OpenPageList(void);
    void ClosePageList(void);

    // *************************************************************************
    // ***   Private: OnButton - SoftButton callback   *************************
    // *************************************************************************
    static void OnButton(void* param, const void* ptr);

    // *************************************************************************
    // ***   Private: OnListShadow - tap beside the page list   ****************
    // *************************************************************************
    static void OnListShadow(lv_event_t* e);

    Frame() {};
};

#endif
