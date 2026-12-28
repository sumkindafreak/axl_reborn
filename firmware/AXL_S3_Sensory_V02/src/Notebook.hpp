#pragma once
#include <string>
#include <cstdint>
#include <cstdio>

namespace axl {
constexpr size_t MaxKey = 24, MaxValue = 120, MaxRecord = 136;
inline bool validKey(const std::string& key) {
  if (key.empty() || key.size() > MaxKey) return false;
  for (char c : key) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
  return true;
}
inline bool validValue(const std::string& value) {
  if (value.empty() || value.size() > MaxValue) return false;
  for (unsigned char c : value) if (c < 32 || c > 126) return false;
  return true;
}
inline uint32_t checksum(const std::string& value) {
  uint32_t h = 2166136261u;
  for (unsigned char c : value) { h ^= c; h *= 16777619u; }
  return h;
}
inline std::string encode(const std::string& value) {
  if (!validValue(value)) return {};
  char header[15];
  std::snprintf(header, sizeof(header), "AXL1:%08lx:", static_cast<unsigned long>(checksum(value)));
  return std::string(header) + value;
}
inline bool decode(const std::string& record, std::string& value) {
  value.clear();
  if (record.size() < 15 || record.size() > MaxRecord || record.compare(0,5,"AXL1:") != 0 || record[13] != ':') return false;
  std::string candidate = record.substr(14);
  if (!validValue(candidate) || encode(candidate) != record) return false;
  value = candidate;
  return true;
}
inline std::string path(const std::string& key) {
  return validKey(key) ? "/AXL_S3_TEST/m_" + key + ".txt" : std::string{};
}
inline bool parseRemember(const std::string& args, std::string& key, std::string& value) {
  key.clear(); value.clear();
  const size_t eq = args.find('=');
  if (eq == std::string::npos) return false;
  const std::string k = args.substr(0, eq), v = args.substr(eq+1);
  if (!validKey(k) || !validValue(v)) return false;
  key = k; value = v; return true;
}
}
