#include "format/EventTagFormat.hpp"

#include <stdexcept>

#include "decode/EventTagDecode.hpp"
#include "encode/EventTagEncode.hpp"

std::string FormatTag(const Config& cfg, ULong64_t tag) {
  const std::size_t width = cfg.axes.size() * kDigitsPerAxis;
  const std::array<int, kMaxAxes> bins = Bins(cfg, tag);
  std::string s(width, '0');
  ULong64_t repacked = 0;
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
    repacked = AppendBin(repacked, bins[k]);
    for (int bin = bins[k], d = kDigitsPerAxis; d-- > 0; bin /= 10) s[k * kDigitsPerAxis + d] = char('0' + bin % 10);
  }
  if (repacked != tag)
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
    tag = AppendBin(tag, bin);
  }
  return tag;
}
