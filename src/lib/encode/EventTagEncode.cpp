#include "encode/EventTagEncode.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>

ULong64_t Encode(const Config& cfg, const std::array<double, kMaxAxes>& values) {
  ULong64_t tag = 0;
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) tag = AppendBin(tag, cfg.axes[k].Bin(values[k]));
  return tag;
}

void AxisCoverage::Reset() { *this = AxisCoverage{}; }

void AxisCoverage::Add(const Config& cfg, const std::array<double, kMaxAxes>& values) {
  seen_ = true;
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
    const TagAxis& axis = cfg.axes[k];
    const int bin = axis.Bin(values[k]);
    if (bin >= 1 && bin < static_cast<int>(axis.edges.size())) inside_[k] = true;
    if (!std::isfinite(values[k])) continue;
    min_[k] = finite_[k] ? std::min(min_[k], values[k]) : values[k];
    max_[k] = finite_[k] ? std::max(max_[k], values[k]) : values[k];
    finite_[k] = true;
  }
}

void AxisCoverage::Check(const Config& cfg) const {
  if (!seen_) return;
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
    if (inside_[k]) continue;
    const TagAxis& axis = cfg.axes[k];
    std::ostringstream msg;
    msg << "tag '" << axis.name << "': every value of " << axis.branch << "." << axis.field << " is outside the edges ["
        << axis.edges.front() << ", " << axis.edges.back() << "]; ";
    if (finite_[k])
      msg << "the values go from " << min_[k] << " to " << max_[k] << ", choose edges or a range that covers them";
    else
      msg << "no value is a finite number, so no range covers them";
    throw std::runtime_error(msg.str());
  }
}
