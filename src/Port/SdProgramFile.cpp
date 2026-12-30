//******************************************************************************
//  @file SdProgramFile.cpp
//
//  @details A program file on the SD card for Logic/ProgramStream, source
//
//  @section LICENSE
//
//   SPDX-License-Identifier: BSD-3-Clause
//
//******************************************************************************

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "Port/SdProgramFile.h"
#include <cstdio>

// *****************************************************************************
// ***   Public: Open   ********************************************************
// *****************************************************************************
bool SdProgramFile::Open(const char* name)
{
  Close();
  char path[96u];
  // Files of the root folder
  int len = snprintf(path, sizeof(path), "/%s", name);
  if((len > 0) && ((uint32_t)len < sizeof(path)))
  {
    file = SD.open(path, FILE_READ);
    open = file && !file.isDirectory();
    if(!open && file) file.close();
  }
  return open;
}

// *****************************************************************************
// ***   Public: Close   *******************************************************
// *****************************************************************************
void SdProgramFile::Close(void)
{
  if(open) file.close();
  open = false;
}

// *****************************************************************************
// ***   Public: IsOpen   ******************************************************
// *****************************************************************************
bool SdProgramFile::IsOpen(void)
{
  return open;
}

// *****************************************************************************
// ***   Public: Size   ********************************************************
// *****************************************************************************
uint32_t SdProgramFile::Size(void)
{
  return open ? (uint32_t)file.size() : 0u;
}

// *****************************************************************************
// ***   Public: Read   ********************************************************
// *****************************************************************************
bool SdProgramFile::Read(char* buf, uint32_t size, uint32_t& n)
{
  n = 0u;
  bool result = false;
  if(open)
  {
    n = (uint32_t)file.read((uint8_t*)buf, size);
    // Nothing read before the end: a read error
    result = (n != 0u) || Eof() || (size == 0u);
  }
  return result;
}

// *****************************************************************************
// ***   Public: Gets   ********************************************************
// *****************************************************************************
bool SdProgramFile::Gets(char* buf, uint32_t size)
{
  uint32_t n = 0u;
  if(open && (size > 0u))
  {
    while(n < size - 1u)
    {
      int c = file.read();
      // End of the file or an error
      if(c < 0) break;
      buf[n++] = (char)c;
      if(c == '\n') break;
    }
    buf[n] = '\0';
  }
  return (n != 0u);
}

// *****************************************************************************
// ***   Public: Eof   *********************************************************
// *****************************************************************************
bool SdProgramFile::Eof(void)
{
  // position() is (size_t)-1 on an error: that isn't the end - a read error
  // has to stop the program, not end it as if everything was sent
  size_t pos = open ? file.position() : (size_t)-1;
  return (pos != (size_t)-1) && (pos >= file.size());
}

// *****************************************************************************
// ***   Public: Seek   ********************************************************
// *****************************************************************************
bool SdProgramFile::Seek(uint32_t pos)
{
  return open && file.seek(pos);
}
