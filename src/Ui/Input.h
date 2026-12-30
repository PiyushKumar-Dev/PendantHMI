//******************************************************************************
//  @file Input.h
//
//  @details Button and knob events of the operator UI, as SmartPendant's
//           InputDrv gives them, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  The 3.5" pendant's objects register for button and encoder events when
//  they are shown and remove themselves when hidden(InputDrv). The newest
//  handler is first, and only the first handler whose mask has the button
//  gets the event - so a modal box shown after a screen takes the buttons it
//  registered for and the screen keeps the others. Input does the same, in
//  the loop task(LVGL's):
//   - buttons: the pendant buttons P1-P7 through Keys(Ui/Keys.h, the map);
//   - knob: the handwheel as the knob, PanelCtrl::GetKnobCount()(whole
//     detents, counted only while the panel is UP with a valid Mode selector
//     other than MPG, and only while PanelCtrl runs: after 'g'). Knob clicks
//     never move the machine; they go to the newest knob handler only.
//   - wheel: a screen that moves with the wheel claims it(ClaimWheel()) and
//     takes motion clicks only from GetWheelMotion(), passed by PanelCtrl in
//     its MPG mode(InputDrv::GetWheelMotion()).
//  A `cancel` event(Keys) releases a button without an action: a handler
//  shows the button released and acts only on IsRelease().
//
//******************************************************************************

#ifndef Input_h
#define Input_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <stdint.h>
#include "Ui/Keys.h"
#include "Logic/MpgJog.h"

// *****************************************************************************
// ***   IInput - receiver of button and knob events   *************************
// *****************************************************************************
class IInput
{
  public:
    virtual ~IInput() {}
    // A button event for a key in the mask it registered with
    virtual void OnKey(const Keys::Event& e) = 0;
    // Knob clicks(signed), for a knob handler
    virtual void OnKnob(int32_t clicks) {(void)clicks;}
    // A release to act on(not a cancel)
    static inline bool IsRelease(const Keys::Event& e) {return (!e.state) && (!e.cancel);}
};

// *****************************************************************************
// ***   Input Class   *********************************************************
// *****************************************************************************
class Input
{
  public:
    // Handlers of each kind at most
    static constexpr uint32_t MAX_HANDLERS = 16u;

    // *************************************************************************
    // ***   Public: Get Instance   ********************************************
    // *************************************************************************
    static Input& GetInstance(void);

    // *************************************************************************
    // ***   Public: AddKeyHandler - newest first, mask of Keys::KM_*   ********
    // *************************************************************************
    // An object added again moves to the front with the new mask.
    void AddKeyHandler(IInput* obj, uint32_t mask);

    // *************************************************************************
    // ***   Public: DeleteKeyHandler   ****************************************
    // *************************************************************************
    void DeleteKeyHandler(IInput* obj);

    // *************************************************************************
    // ***   Public: AddKnobHandler - newest gets the clicks   *****************
    // *************************************************************************
    void AddKnobHandler(IInput* obj);

    // *************************************************************************
    // ***   Public: DeleteKnobHandler   ***************************************
    // *************************************************************************
    void DeleteKnobHandler(IInput* obj);

    // *************************************************************************
    // ***   Public: Process - new panel state and knob count   ****************
    // *************************************************************************
    // knob_valid: knob_count comes from a running PanelCtrl.
    // wheel_count, wheel_passed: PanelTask::GetWheel(). now_ms: for the speed.
    void Process(const PanelLinkCore::Snapshot& s, int32_t knob_count, bool knob_valid,
                 int32_t wheel_count, bool wheel_passed, uint32_t now_ms);

    // *************************************************************************
    // ***   Public: ClaimWheel - a screen wants to move the machine with it   *
    // *************************************************************************
    // InputDrv::ClaimWheel(); the loop hands it to PanelTask::ClaimWheel().
    inline void ClaimWheel(bool claim) {wheel_claim = claim;}

    // *************************************************************************
    // ***   Public: IsWheelClaimed   ******************************************
    // *************************************************************************
    inline bool IsWheelClaimed(void) const {return wheel_claim;}

    // *************************************************************************
    // ***   Public: IsWheelPassed - the claiming screen gets the clicks now   *
    // *************************************************************************
    inline bool IsWheelPassed(void) const {return wheel_passed;}

    // *************************************************************************
    // ***   Public: GetWheelMotion - clicks passed since last, 0 if not   *****
    // *************************************************************************
    // InputDrv::GetWheelMotion(): last is updated even when not passed, so
    // clicks made then are never jogged later.
    int32_t GetWheelMotion(int32_t& last) const;

    // *************************************************************************
    // ***   Public: GetSpeed - knob and wheel clicks per second   *************
    // *************************************************************************
    inline uint32_t GetSpeed(void) const {return speed.Get();}

    // *************************************************************************
    // ***   Public: IsHeld - a key is pressed   *******************************
    // *************************************************************************
    inline bool IsHeld(uint32_t key) const {return keys.IsHeld(key);}

    // *************************************************************************
    // ***   Public: GetLastKey - text of the last event, for the screen   ****
    // *************************************************************************
    inline const char* GetLastKey(void) const {return last_key;}

  private:
    struct Entry
    {
      IInput* obj;
      uint32_t mask;
    };
    // Oldest first: the newest is at the end
    Entry key_handler[MAX_HANDLERS] = {};
    uint32_t key_cnt = 0u;
    IInput* knob_handler[MAX_HANDLERS] = {};
    uint32_t knob_cnt = 0u;
    Keys keys;
    // Knob count as last seen
    int32_t knob_last = 0;
    bool knob_based = false;
    // Wheel motion of PanelCtrl, the claim of a screen
    int32_t wheel_count = 0;
    bool wheel_passed = false;
    bool wheel_claim = false;
    // Clicks per second of the knob and the wheel together(InputDrv)
    ClickSpeed speed;
    // "Face Left pressed" and the like
    char last_key[32] = "-";

    // *************************************************************************
    // ***   Private: Dispatch - one button event   ****************************
    // *************************************************************************
    void Dispatch(const Keys::Event& e);

    Input() {};
};

#endif
