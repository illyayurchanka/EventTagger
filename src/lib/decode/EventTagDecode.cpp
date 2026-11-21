#include "decode/EventTagDecode.hpp"

#include <limits>
#include <sstream>
#include <stdexcept>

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
  if (d.underflow) os << name << " < " << d.hi << "  (underflow)";
  else if (d.overflow) os << name << " >= " << d.lo << "  (overflow or NaN)";
  else os << d.lo << " <= " << name << " < " << d.hi << "  (bin " << d.bin << " of " << d.axis->edges.size() - 1 << ")";
  return os.str();
}
