#include "encode/EventTagEncode.hpp"

#include <cstddef>

ULong64_t Encode(const Config& cfg, const std::array<double, kMaxAxes>& values) {
  ULong64_t tag = 0;
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) tag = AppendBin(tag, cfg.axes[k].Bin(values[k]));
  return tag;
}
