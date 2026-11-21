#include "format/EventTagFormat.hpp"

#include <cmath>
#include <stdexcept>

std::string FormatTag(const Config& cfg, ULong64_t tag) {
  const std::size_t width = cfg.axes.size() * kDigitsPerAxis;
  std::string s(width, '0');
  for (std::size_t i = width; i-- > 0; tag /= 10) s[i] = char('0' + tag % 10);
  if (tag != 0)
    throw std::out_of_range("FormatTag: tag does not fit in " + std::to_string(width) + " digits");
  return s;
}

ULong64_t ParseTag(const Config& cfg, const std::string& text) {
  const std::size_t n = cfg.axes.size();
  if (text.size() != n * kDigitsPerAxis)
    throw std::runtime_error("tag '" + text + "': " + std::to_string(text.size()) + " digits, the config's " +
                             std::to_string(n) + " tags need exactly " + std::to_string(n * kDigitsPerAxis) +
                             " (two digits per tag)");
  for (const char ch : text)
    if (ch < '0' || ch > '9') throw std::runtime_error("tag '" + text + "': only digits allowed (two digits per tag)");
  ULong64_t tag = 0;
  for (std::size_t k = 0; k < n; ++k) {
    const int bin = (text[k * kDigitsPerAxis] - '0') * 10 + (text[k * kDigitsPerAxis + 1] - '0');
    const int max_bin = int(cfg.axes[k].edges.size());
    if (bin > max_bin)
      throw std::runtime_error("tag '" + text + "': bin " + std::to_string(bin) + " of tag '" + cfg.axes[k].name +
                               "' is above its overflow bin " + std::to_string(max_bin));
    tag = tag * 100 + ULong64_t(bin);
  }
  return tag;
}

double TagDistance(ULong64_t a, ULong64_t b) {
  double sum = 0.;
  for (; a != 0 || b != 0; a /= 100, b /= 100) {
    const double d = double(a % 100) - double(b % 100);
    sum += d * d;
  }
  return std::sqrt(sum);
}
