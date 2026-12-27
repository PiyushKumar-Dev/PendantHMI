// Host double of the ESP32 DevCore.h for eeprom_nvs.cpp: NVM.cpp gets the real
// Result, Crc32 and the ESP32 Eeprom24(over the NVS double)
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include "Framework/Result.h"
#include "Math/Crc32.h"
#include "Libraries/Eeprom24.h"
#define NumberOf(a) (sizeof(a) / sizeof((a)[0]))
