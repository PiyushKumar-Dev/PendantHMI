//******************************************************************************
//  @file ValueBox.h
//
//  @details Value box of the operator UI: the 3.5" pendant's ChangeValueBox,
//           header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  As on the 3.5" pendant: a title, the value with its units, kept within
//  min..max, three scale buttons(1, 10 and 100 counts of the last decimal),
//  the - and + buttons(one step of the scale, as a knob click) and Ok(Face
//  Left)/Cancel(Face Right) in the places of the soft buttons. The knob
//  steps the value too. A list box(Setup() with items) shows an item and
//  steps one item, without scale buttons. Shown, it takes every button and
//  the knob. On Ok or Cancel it hides itself and calls the callback with its
//  own address; GetResult() is true for Ok, GetValue() the value(an item's
//  index).
//
//******************************************************************************

#ifndef ValueBox_h
#define ValueBox_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Ui/Input.h"
#include "Ui/SoftButton.h"

// *****************************************************************************
// ***   ValueBox Class   ******************************************************
// *****************************************************************************
class ValueBox : public IInput
{
  public:
    // *************************************************************************
    // ***   Public: Create - once, after LVGL started   ***********************
    // *************************************************************************
    void Create(void);

    // *************************************************************************
    // ***   Public: Setup - a number   ****************************************
    // *************************************************************************
    // point_pos: decimals shown(the value is in counts of the last one).
    // title and units are copied.
    void Setup(const char* title, const char* units, int32_t val, int32_t min, int32_t max, uint32_t point_pos);

    // *************************************************************************
    // ***   Public: Setup - one of a list of items   **************************
    // *************************************************************************
    // itms must stay valid while the box is shown.
    void Setup(const char* title, const char* const* itms, int32_t n, int32_t val);

    // *************************************************************************
    // ***   Public: SetCallback   *********************************************
    // *************************************************************************
    void SetCallback(UiCallback cb, void* param);

    // *************************************************************************
    // ***   Public: Show, Hide, IsShow   **************************************
    // *************************************************************************
    void Show(void);
    void Hide(void);
    inline bool IsShow(void) const {return shown;}

    // *************************************************************************
    // ***   Public: GetResult - Ok was pressed   ******************************
    // *************************************************************************
    inline bool GetResult(void) const {return is_ok_pressed;}

    // *************************************************************************
    // ***   Public: GetValue   ************************************************
    // *************************************************************************
    inline int32_t GetValue(void) const {return value;}

    // *************************************************************************
    // ***   Public: SetId, GetId - the owner's mark   *************************
    // *************************************************************************
    inline void SetId(uint32_t i) {id = i;}
    inline uint32_t GetId(void) const {return id;}

    // *************************************************************************
    // ***   Public: OnKey, OnKnob   *******************************************
    // *************************************************************************
    virtual void OnKey(const Keys::Event& e);
    virtual void OnKnob(int32_t clicks);

  private:
    static constexpr uint32_t SCALES = 3u;
    static constexpr uint32_t UNITS_LEN = 16u;

    lv_obj_t* shadow = nullptr;
    lv_obj_t* box = nullptr;
    lv_obj_t* title_label = nullptr;
    lv_obj_t* value_box = nullptr;
    lv_obj_t* value_label = nullptr;
    lv_obj_t* units_label = nullptr;
    lv_obj_t* scale_row = nullptr;
    SoftButton scale_btn[SCALES];
    SoftButton dec_btn;
    SoftButton inc_btn;
    SoftButton left_btn;
    SoftButton right_btn;
    UiCallback callback = nullptr;
    void* callback_param = nullptr;
    uint32_t id = 0u;
    bool is_ok_pressed = false;
    bool shown = false;
    int32_t value = 0;
    int32_t min_value = 0;
    int32_t max_value = 0;
    uint32_t decimals = 0u;
    int32_t scale = 1;
    const char* const* items = nullptr;
    int32_t items_cnt = 0;
    char units[UNITS_LEN] = {0};

    // Counts of the last decimal per scale button
    static constexpr int32_t SCALE_VAL[SCALES] = {1, 10, 100};

    // *************************************************************************
    // ***   Private: StepValue - steps of the scale, clamped   ****************
    // *************************************************************************
    void StepValue(int32_t steps);

    // *************************************************************************
    // ***   Private: UpdateObjects - value text, scale buttons   **************
    // *************************************************************************
    void UpdateObjects(void);

    // *************************************************************************
    // ***   Private: OnButton - a touch button   ******************************
    // *************************************************************************
    static void OnButton(void* param, const void* ptr);
};

#endif
