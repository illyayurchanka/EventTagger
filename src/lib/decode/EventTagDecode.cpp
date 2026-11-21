#include "decode/EventTagDecode.hpp"

#include <limits>
#include <sstream>
#include <stdexcept>

int BinOf(const Config& cfg, ULong64_t tag, std::size_t k) {
  const std::size_t n = cfg.axes.size();
  if (k >= n) throw std::out_of_range("BinOf: axis index " + std::to_string(k) + ", config defines " + std::to_string(n) + " axes");
  for (std::size_t i = k + 1; i < n; ++i) tag /= kAxisBase;
  return int(tag % kAxisBase);
}

std::array<int, kMaxAxes> Bins(const Config& cfg, ULong64_t tag) {
  std::array<int, kMaxAxes> bins{};
  for (std::size_t k = cfg.axes.size(); k-- > 0; tag /= kAxisBase) bins[k] = int(tag % kAxisBase);
  return bins;
}

DecodedBin DecodeBin(const TagAxis& axis, int bin) {
  const int n = int(axis.edges.size()) - 1;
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
  if (d.underflow) os << name << " < " << d.hi << "  (underflow)";
  else if (d.overflow) os << name << " >= " << d.lo << "  (overflow or NaN)";
  else os << d.lo << " <= " << name << " < " << d.hi << "  (bin " << d.bin << " of " << d.axis->edges.size() - 1 << ")";
  return os.str();
}
