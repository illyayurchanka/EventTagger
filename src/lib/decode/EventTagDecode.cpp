#include "decode/EventTagDecode.hpp"

#include <limits>
#include <sstream>
#include <stdexcept>

int BinOf(const Config& cfg, ULong64_t tag, std::size_t k) {
  const std::size_t n = cfg.tags.size();
  if (k >= n) throw std::out_of_range("BinOf: tag index " + std::to_string(k) + ", config defines " + std::to_string(n) + " tags");
  for (std::size_t i = k + 1; i < n; ++i) tag /= 100;
  return int(tag % 100);
}

std::array<int, kMaxTags> Bins(const Config& cfg, ULong64_t tag) {
  std::array<int, kMaxTags> bins{};
  for (std::size_t k = cfg.tags.size(); k-- > 0; tag /= 100) bins[k] = int(tag % 100);
  return bins;
}

DecodedTag DecodeBin(const Tag& tag, int bin) {
  const int n = int(tag.edges.size()) - 1;
  if (bin < 0 || bin > n + 1)
    throw std::runtime_error("tag '" + tag.name + "': bin index " + std::to_string(bin) + " outside 0.." + std::to_string(n + 1));
  constexpr double inf = std::numeric_limits<double>::infinity();
  DecodedTag d;
  d.tag = &tag;
  d.bin = bin;
  d.underflow = bin == 0;
  d.overflow = bin == n + 1;
  d.lo = d.underflow ? -inf : tag.edges[bin - 1];
  d.hi = d.overflow ? inf : tag.edges[bin];
  return d;
}

std::string Describe(const DecodedTag& d) {
  std::ostringstream os;
  const std::string& name = d.tag->name;
  if (d.underflow) os << name << " < " << d.hi << "  (underflow)";
  else if (d.overflow) os << name << " >= " << d.lo << "  (overflow or NaN)";
  else os << d.lo << " <= " << name << " < " << d.hi << "  (bin " << d.bin << " of " << d.tag->edges.size() - 1 << ")";
  return os.str();
}
