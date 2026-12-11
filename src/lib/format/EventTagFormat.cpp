#include "format/EventTagFormat.hpp"

#include <iomanip>
#include <sstream>
#include <stdexcept>

#include "tag/EventTagLayout.hpp"

std::string FormatTag(const Config& cfg, ULong64_t tag) {
  const std::array<int, kMaxAxes> bins = Bins(tag, cfg.axes.size());
  std::ostringstream s;
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
    const int max_bin = static_cast<int>(cfg.axes[k].edges.size());
    if (bins[k] > max_bin)
      throw std::runtime_error("FormatTag: bin " + std::to_string(bins[k]) + " of axis '" + cfg.axes[k].name +
                              "' is above its overflow bin " + std::to_string(max_bin));
    s << std::setw(kDigitsPerAxis) << std::setfill('0') << bins[k];
  }
  return s.str();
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
    const int bin = std::stoi(text.substr(k * kDigitsPerAxis, kDigitsPerAxis));
    const int max_bin = static_cast<int>(cfg.axes[k].edges.size());
    if (bin > max_bin)
      throw std::runtime_error("tag '" + text + "': bin " + std::to_string(bin) + " of axis '" + cfg.axes[k].name +
                               "' is above its overflow bin " + std::to_string(max_bin));
    tag = AppendBin(tag, bin);
  }
  return tag;
}

ULong64_t ParseTag(const std::string& text) {
  const std::size_t max_digits = kMaxAxes * kDigitsPerAxis;
  if (text.empty() || text.size() % kDigitsPerAxis != 0 || text.size() > max_digits)
    throw std::runtime_error("tag '" + text + "': " + std::to_string(text.size()) + " digits, needs two per axis and " +
                             std::to_string(kDigitsPerAxis) + " to " + std::to_string(max_digits) + " in all");
  for (const char ch : text)
    if (ch < '0' || ch > '9') throw std::runtime_error("tag '" + text + "': only digits allowed (two digits per axis)");
  return std::stoull(text);
}
