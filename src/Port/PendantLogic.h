//******************************************************************************
//  @file PendantLogic.h
//
//  @details The SmartPendant logic(lib/PendantLogic) for our code in src/
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  lib/PendantLogic and lib/DevCore are copies of SmartPendant files, built
//  as SmartPendant builds them. Its headers don't pass the -Wextra/-Wshadow
//  rules of src/(const return values, parameters named like members), so
//  src/ includes them through this file only, with those warnings off here.
//
//******************************************************************************

#ifndef PendantLogic_h
#define PendantLogic_h

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wignored-qualifiers"
#pragma GCC diagnostic ignored "-Woverloaded-virtual"
#pragma GCC diagnostic ignored "-Wdeprecated-copy"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include "DevCore.h"
#include "NVM.h"
#include "GrblComm.h"
#include "FramedUart.h"
#include "PanelCtrl.h"
#pragma GCC diagnostic pop

#endif
