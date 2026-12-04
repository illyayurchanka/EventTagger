#include "codec/EventTagCodec.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <sstream>
#include <stdexcept>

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
    std::string msg = "tag '" + axis.name + "'.edges: every value of " + axis.branch + "." + axis.field +
                      " is outside the edges [" + Show(axis.edges.front()) + ", " + Show(axis.edges.back()) + "]; ";
    if (finite_[k])
      msg += "the values go from " + Show(min_[k]) + " to " + Show(max_[k]) + ", choose edges or a range that covers them";
    else
      msg += "no value is a finite number, so no range covers them";
    throw std::runtime_error(msg);
  }
}

DecodedBin DecodeBin(const TagAxis& axis, int bin) {
  const int n = static_cast<int>(axis.edges.size()) - 1;
  if (bin < 0 || bin > n + 1)
    throw std::runtime_error("axis '" + axis.name + "': bin index " + std::to_string(bin) + " outside 0.." + std::to_string(n + 1));
  constexpr double inf = std::numeric_limits<double>::infinity();
  DecodedBin d;
  d.axis = &axis;
  d.bin = bin;
  d.underflow = bin == 0;
  d.overflow = bin == n + 1;
  d.lo = d.underflow ? -inf : axis.edges[bin - 1];
  d.hi = d.overflow ? inf : axis.edges[bin];
  return d;
}

std::string Describe(const DecodedBin& d) {
  std::ostringstream os;
  const std::string& name = d.axis->name;
  if (d.underflow) os << name << " < " << Show(d.hi) << "  (underflow)";
  else if (d.overflow) os << name << " >= " << Show(d.lo) << "  (overflow or NaN)";
  else os << Show(d.lo) << " <= " << name << " < " << Show(d.hi) << "  (bin " << d.bin << " of " << d.axis->edges.size() - 1 << ")";
  return os.str();
}
