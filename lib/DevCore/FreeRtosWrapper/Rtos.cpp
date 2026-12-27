// *****************************************************************************
// @file Rtos.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: FreeRTOS Wrapper, implementation
//
// @copyright Copyright (c) 2018, Devtronic & Nicolai Shlapunov
//            All rights reserved.
//
// @section SUPPORT
//
//  Devtronic invests time and resources providing this open source code,
//  please support Devtronic and open-source hardware/software by
//  donations and/or purchasing products from Devtronic.
//
// *****************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "DevCfg.h"

// This wrapper is compiled only when DevCfgUsr.h selects it
#if defined(FREERTOS_WRAPPER)

#include "Rtos.h"

// ESP32 port: tasks created by TaskCreate() and their parameters(task tags
// are not available), and the spinlocks of this file. A task deleted with
// TaskDelete() keeps its slot: AppTask tasks run for ever.
struct TaskParam
{
  bool used;
  TaskHandle_t handle;
  Rtos::TaskFunction* function;
  void* param;
};
static TaskParam task_params[16u] = {};
static portMUX_TYPE task_mux = portMUX_INITIALIZER_UNLOCKED;
static portMUX_TYPE critical_mux = portMUX_INITIALIZER_UNLOCKED;

// *****************************************************************************
// ***   TaskStart - ESP32 port: every task starts here   *********************
// *****************************************************************************
static void TaskStart(void* ptr)
{
  TaskParam* slot = static_cast<TaskParam*>(ptr);
  portENTER_CRITICAL(&task_mux);
  slot->handle = xTaskGetCurrentTaskHandle();
  portEXIT_CRITICAL(&task_mux);
  slot->function(slot->param);
}

// *****************************************************************************
// ***   TaskCreate   **********************************************************
// *****************************************************************************
Result Rtos::TaskCreate(TaskFunction& function, const char* task_name,
                        const uint16_t stack_depth, void* param_ptr,
                        uint8_t priority)
{
  Result result = Result::ERR_TASK_CREATE;
  // ESP32 port: a slot keeps the parameter for GetCurrentTaskParam(). The
  // task fills in its own handle(TaskStart()) before it runs the function,
  // so the table is right from the task's first instruction on. The stack
  // depth is in bytes on ESP-IDF. Every task runs on APP_TASK_CORE, the
  // other core than the screen(Arduino loop: LVGL), so drawing never delays
  // the grblHAL or panel link.
  TaskParam* slot = nullptr;
  portENTER_CRITICAL(&task_mux);
  for(uint32_t i = 0u; i < NumberOf(task_params); i++)
  {
    if(!task_params[i].used)
    {
      task_params[i].used = true;
      task_params[i].handle = nullptr;
      task_params[i].function = &function;
      task_params[i].param = param_ptr;
      slot = &task_params[i];
      break;
    }
  }
  portEXIT_CRITICAL(&task_mux);
  if(slot != nullptr)
  {
    if(xTaskCreatePinnedToCore(TaskStart, task_name, stack_depth, slot, priority, nullptr, APP_TASK_CORE) == pdPASS)
    {
      result = Result::RESULT_OK;
    }
    else
    {
      slot->used = false;
    }
  }
  return result;
}

// *****************************************************************************
// ***   IsInHandlerMode   *****************************************************
// *****************************************************************************
bool Rtos::IsInHandlerMode()
{
  return xPortInIsrContext() != pdFALSE;
}

// *****************************************************************************
// ***   GetCurrentTaskParam - ESP32 port   ************************************
// *****************************************************************************
void* Rtos::GetCurrentTaskParam()
{
  void* param = nullptr;
  TaskHandle_t current = xTaskGetCurrentTaskHandle();
  portENTER_CRITICAL(&task_mux);
  for(uint32_t i = 0u; i < NumberOf(task_params); i++)
  {
    if(task_params[i].used && (task_params[i].handle == current))
    {
      param = task_params[i].param;
      break;
    }
  }
  portEXIT_CRITICAL(&task_mux);
  return param;
}

// *****************************************************************************
// ***   EnterCriticalSection - ESP32 port   ***********************************
// *****************************************************************************
void Rtos::EnterCriticalSection()
{
  portENTER_CRITICAL(&critical_mux);
}

// *****************************************************************************
// ***   ExitCriticalSection - ESP32 port   ************************************
// *****************************************************************************
void Rtos::ExitCriticalSection()
{
  portEXIT_CRITICAL(&critical_mux);
}

#endif
