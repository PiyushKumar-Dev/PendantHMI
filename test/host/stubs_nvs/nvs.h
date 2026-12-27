// Host double of ESP-IDF's NVS for eeprom_nvs.cpp: blobs in a map, written by
// nvs_set_blob() into a pending set that nvs_commit() applies at once, as NVS
// commits an entry atomically. A simulated power loss drops what is pending.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <map>
#include <string>
#include <vector>
typedef int esp_err_t;
typedef uint32_t nvs_handle_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_NVS_NOT_FOUND 0x1102
#define ESP_ERR_NVS_INVALID_LENGTH 0x110c
enum nvs_open_mode_t { NVS_READONLY, NVS_READWRITE };
struct NvsSim {
  std::map<std::string, std::vector<uint8_t>> store, pending;
  bool fail_set = false, fail_commit = false, fail_get = false, fail_init = false;
  uint32_t commits = 0;
  void PowerLoss() { pending.clear(); }
  static NvsSim& Get() { static NvsSim s; return s; }
};
inline esp_err_t nvs_flash_init() { return NvsSim::Get().fail_init ? ESP_FAIL : ESP_OK; }
inline esp_err_t nvs_open(const char*, nvs_open_mode_t, nvs_handle_t* h) { *h = 1u; return ESP_OK; }
inline esp_err_t nvs_get_blob(nvs_handle_t, const char* key, void* buf, size_t* len) {
  NvsSim& s = NvsSim::Get();
  if(s.fail_get) return ESP_FAIL;
  auto it = s.store.find(key);
  if(it == s.store.end()) return ESP_ERR_NVS_NOT_FOUND;
  if(it->second.size() > *len) return ESP_ERR_NVS_INVALID_LENGTH;
  memcpy(buf, it->second.data(), it->second.size());
  *len = it->second.size();
  return ESP_OK;
}
inline esp_err_t nvs_set_blob(nvs_handle_t, const char* key, const void* buf, size_t len) {
  NvsSim& s = NvsSim::Get();
  if(s.fail_set) return ESP_FAIL;
  const uint8_t* p = static_cast<const uint8_t*>(buf);
  s.pending[key] = std::vector<uint8_t>(p, p + len);
  return ESP_OK;
}
inline esp_err_t nvs_commit(nvs_handle_t) {
  NvsSim& s = NvsSim::Get();
  if(s.fail_commit) { s.pending.clear(); return ESP_FAIL; }
  for(auto& kv : s.pending) s.store[kv.first] = kv.second;
  s.pending.clear();
  s.commits++;
  return ESP_OK;
}
