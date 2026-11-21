#include "format/EventTagFormat.hpp"

#include <cmath>
#include <stdexcept>

std::string FormatTag(const Config& cfg, ULong64_t tag) {
  const std::size_t width = cfg.axes.size() * kDigitsPerAxis;
  std::string s(width, '0');
  for (std::size_t k = cfg.axes.size(); k-- > 0; tag /= kAxisBase)
    for (ULong64_t bin = tag % kAxisBase, d = kDigitsPerAxis; d-- > 0; bin /= 10)
      s[k * kDigitsPerAxis + d] = char('0' + bin % 10);
  if (tag != 0)
    throw std::out_of_range("FormatTag: tag does not fit in " + std::to_string(width) + " digits");
  return s;
}

ULong64_t ParseTag(const Config& cfg, const std::string& text) {
  const std::size_t n = cfg.axes.size();
  if (text.size() != n * kDigitsPerAxis)
    throw std::runtime_error("tag '" + text + "': " + std::to_string(text.size()) + " digits, the config's " +
                             std::to_string(n) + " axes need exactly " + std::to_string(n * kDigitsPerAxis) +
                             " (two digits per axis)");
  for (const char ch : text)
    if (ch < '0' || ch > '9') throw std::runtime_error("tag '" + text + "': only digits allowed (two digits per axis)");
  ULong64_t tag = 0;
  for (std::size_t k = 0; k < n; ++k) {
    int bin = 0;
    for (int d = 0; d < kDigitsPerAxis; ++d) bin = bin * 10 + (text[k * kDigitsPerAxis + d] - '0');
    const int max_bin = int(cfg.axes[k].edges.size());
    if (bin > max_bin)
      throw std::runtime_error("tag '" + text + "': bin " + std::to_string(bin) + " of axis '" + cfg.axes[k].name +
                               "' is above its overflow bin " + std::to_string(max_bin));
    tag = tag * kAxisBase + ULong64_t(bin);
  }
  return tag;
}

double TagDistance(ULong64_t a, ULong64_t b) {
  double sum = 0.;
  for (; a != 0 || b != 0; a /= kAxisBase, b /= kAxisBase) {
    const double d = double(a % kAxisBase) - double(b % kAxisBase);
    sum += d * d;
  }
  return std::sqrt(sum);
}
