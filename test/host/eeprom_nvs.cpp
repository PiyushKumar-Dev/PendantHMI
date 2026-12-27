// Host test of the ESP32 settings storage: lib/DevCore/Libraries/Eeprom24.cpp
// (24xx EEPROM emulated in NVS) alone, then the unchanged SmartPendant NVM.cpp
// over it: first boot, a change surviving a restart, a power loss before the
// commit, write and read errors.
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "nvs.h"
#include "NVM.h"

static int failures = 0;
#define CHECK(c) do { if(!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while(0)

static std::vector<int32_t> defaults;

// A power on: NVM's RAM copy back to the defaults, then Init()/GetReadResult()
static Result Boot(Eeprom24& e) {
  NvsSim::Get().PowerLoss();
  for(uint32_t i = 0; i < NVM::PARAMS_CNT; i++) {
    NVM::data[i].value = defaults[i];
    NVM::data[i].seq = 0u;
    NVM::data[i].page = 0u;
    NVM::data[i].bank = 0u;
    NVM::data[i].valid = 0u;
  }
  Result r = NVM::GetInstance().Init(e);
  if(r.IsGood()) r = NVM::GetInstance().GetReadResult();
  return r;
}

static void TestEeprom() {
  NvsSim::Get() = NvsSim();
  Eeprom24 e(0x8000u, 64u);
  uint8_t b[100];
  CHECK(e.Read(0u, b, 4u) == Result::ERR_CANNOT_EXECUTE); // before Init()
  CHECK(e.Init().IsGood());
  CHECK(e.GetSize() == 0x8000u && e.GetPageSize() == 64u);
  // Erased chip reads 0xFF
  CHECK(e.Read(1000u, b, 100u).IsGood());
  for(int i = 0; i < 100; i++) CHECK(b[i] == 0xFFu);
  // A write across a page boundary, read back; the rest of the pages stays erased
  uint8_t w[20];
  for(int i = 0; i < 20; i++) w[i] = (uint8_t)(i + 1);
  CHECK(e.Write(60u, w, 20u).IsGood());
  CHECK(e.Read(56u, b, 30u).IsGood());
  for(int i = 0; i < 4; i++) CHECK(b[i] == 0xFFu);
  for(int i = 0; i < 20; i++) CHECK(b[4 + i] == (uint8_t)(i + 1));
  for(int i = 24; i < 30; i++) CHECK(b[i] == 0xFFu);
  // Blobs only as long as written: page 0 ends at byte 64, page 1 at 16
  CHECK(NvsSim::Get().store["p0"].size() == 64u && NvsSim::Get().store["p1"].size() == 16u);
  // An NVM record at a page start takes 12 bytes
  CHECK(e.Write(64u * 300u, w, 12u).IsGood());
  CHECK(NvsSim::Get().store["p300"].size() == 12u);
  // Bounds and null pointers
  CHECK(e.Read(0x7FFFu, b, 2u) == Result::ERR_INVALID_SIZE);
  CHECK(e.Write(0x7FFFu, w, 2u) == Result::ERR_INVALID_SIZE);
  CHECK(e.Read(0u, nullptr, 2u) == Result::ERR_NULL_PTR);
  // Errors are reported, the old data stays
  NvsSim::Get().fail_commit = true;
  uint8_t z[4] = {9, 9, 9, 9};
  CHECK(e.Write(60u, z, 4u) == Result::ERR_I2C_GENERAL);
  NvsSim::Get().fail_commit = false;
  CHECK(e.Read(60u, b, 4u).IsGood() && b[0] == 1u && b[3] == 4u);
  NvsSim::Get().fail_get = true;
  CHECK(e.Read(60u, b, 4u) == Result::ERR_I2C_GENERAL);
  NvsSim::Get().fail_get = false;
  // NVS that doesn't start: Init() fails, nothing is erased
  NvsSim::Get().fail_init = true;
  Eeprom24 e2;
  CHECK(!e2.Init().IsGood());
  NvsSim::Get().fail_init = false;
}

static void TestNvm() {
  NvsSim::Get() = NvsSim();
  Eeprom24 e(0x8000u, 64u);
  CHECK(e.Init().IsGood());
  NVM& nvm = NVM::GetInstance();
  // First boot: defaults written, then clean boots
  CHECK(Boot(e) == Result::ERR_INVALID_DATA);
  CHECK(Boot(e) == Result::RESULT_OK);
  for(uint32_t i = 0; i < NVM::PARAMS_CNT; i++) CHECK(nvm.GetValue(NVM::data[i].id) == defaults[i]);
  // A change survives a restart, twice(both banks used)
  CHECK(nvm.SetValue(NVM::BAUD_RATE, 57600).IsGood());
  CHECK(Boot(e) == Result::RESULT_OK && nvm.GetValue(NVM::BAUD_RATE) == 57600);
  CHECK(nvm.SetValue(NVM::BAUD_RATE, 230400).IsGood());
  CHECK(Boot(e) == Result::RESULT_OK && nvm.GetValue(NVM::BAUD_RATE) == 230400);
  // A failed write keeps the old value, in RAM and after a restart
  NvsSim::Get().fail_commit = true;
  CHECK(!nvm.SetValue(NVM::BAUD_RATE, 9600).IsGood());
  CHECK(nvm.GetValue(NVM::BAUD_RATE) == 230400);
  NvsSim::Get().fail_commit = false;
  CHECK(Boot(e) == Result::RESULT_OK && nvm.GetValue(NVM::BAUD_RATE) == 230400);
  // Power lost after nvs_set_blob() and before the commit: old value
  NvsSim::Get().fail_commit = true; // the commit never comes
  (void)nvm.SetValue(NVM::FRAME_ATTEMPTS, 7);
  NvsSim::Get().fail_commit = false;
  CHECK(Boot(e) == Result::RESULT_OK && nvm.GetValue(NVM::FRAME_ATTEMPTS) != 7);
  // A read error at boot is reported and nothing is written
  uint32_t commits = NvsSim::Get().commits;
  NvsSim::Get().fail_get = true;
  CHECK(!Boot(e).IsGood());
  NvsSim::Get().fail_get = false;
  CHECK(NvsSim::Get().commits == commits);
  CHECK(Boot(e) == Result::RESULT_OK && nvm.GetValue(NVM::BAUD_RATE) == 230400);
  // All settings fit easily: blobs of 12 bytes, two per setting
  size_t bytes = 0;
  for(auto& kv : NvsSim::Get().store) { CHECK(kv.second.size() == 12u); bytes += kv.second.size(); }
  CHECK(NvsSim::Get().store.size() == 2u * NVM::PARAMS_CNT);
  printf("NVM over NVS: %u settings, %u blobs, %u bytes of data\n", (unsigned)NVM::PARAMS_CNT,
         (unsigned)NvsSim::Get().store.size(), (unsigned)bytes);
}

int main() {
  for(uint32_t i = 0; i < NVM::PARAMS_CNT; i++) defaults.push_back(NVM::data[i].value);
  TestEeprom();
  TestNvm();
  if(failures != 0) { printf("eeprom_nvs: %d failures\n", failures); return 1; }
  printf("PendantHMI settings storage tests passed\n");
  return 0;
}
