//******************************************************************************
//  @file SdProgramFile.h
//
//  @details A program file on the SD card for Logic/ProgramStream, header
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************
//
//  IProgramFile over the Arduino SD library(Board/SdCard mounts the card).
//  Read only. Names are files of the root folder, as the 3.5" Program Sender
//  lists them. FatFs semantics the stream expects:
//   - Read(): false on a read error, n == 0 at the end of the file;
//   - Gets(): a line with its '\n', at most size - 1 characters; false if
//     nothing was read(end of the file or an error);
//   - Eof(): the position is at the size.
//
//******************************************************************************

#ifndef SdProgramFile_h
#define SdProgramFile_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include <SD.h>
#include "Logic/ProgramStream.h"

// *****************************************************************************
// ***   SdProgramFile Class   *************************************************
// *****************************************************************************
class SdProgramFile : public IProgramFile
{
  public:
    // *************************************************************************
    // ***   Public: IProgramFile   ********************************************
    // *************************************************************************
    virtual bool Open(const char* name);
    virtual void Close(void);
    virtual bool IsOpen(void);
    virtual uint32_t Size(void);
    virtual bool Read(char* buf, uint32_t size, uint32_t& n);
    virtual bool Gets(char* buf, uint32_t size);
    virtual bool Eof(void);
    virtual bool Seek(uint32_t pos);

  private:
    File file;
    bool open = false;
};

#endif
