// EventTagFormat.cpp — see EventTagFormat.hpp
#include "EventTagFormat.hpp"

std::string FormatTag(const std::vector<int>& bins) {
  std::string s;
  s.reserve(bins.size() * kTagDigits);
  for (const int b : bins) {
    if (b < 0 || b > kMaxTagBin)
      throw std::out_of_range("FormatTag: bin index " + std::to_string(b) + " does not fit in " +
                              std::to_string(kTagDigits) + " digits");
    s += char('0' + b / 10);
    s += char('0' + b % 10);
  }
  return s;
}

std::vector<int> ParseTag(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) throw std::runtime_error("empty tag");
  const std::string s = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
  for (const char ch : s)
    if (ch < '0' || ch > '9') throw std::runtime_error("tag '" + text + "': only digits allowed (format XXYYZZ...)");
  if (s.size() % kTagDigits != 0)
    throw std::runtime_error("tag '" + text + "': length " + std::to_string(s.size()) + " is not a multiple of " +
                             std::to_string(kTagDigits) + " (format XXYYZZ...)");
  std::vector<int> bins;
  for (std::size_t i = 0; i < s.size(); i += kTagDigits) bins.push_back((s[i] - '0') * 10 + (s[i + 1] - '0'));
  return bins;
}
