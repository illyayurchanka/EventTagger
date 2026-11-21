// EventTagDecode.cpp — see EventTagDecode.hpp
#include "EventTagDecode.hpp"

#include <limits>
#include <sstream>
#include <stdexcept>

DecodedTag DecodeBin(const Tag& tag, int bin) {
  const int n = int(tag.edges.size()) - 1;// number of bins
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

std::vector<DecodedTag> Decode(const Config& cfg, const std::vector<int>& bins) {
  if (bins.size() != cfg.tags.size())
    throw std::runtime_error("tag has " + std::to_string(bins.size()) + " indices, config defines " + std::to_string(cfg.tags.size()) + " tags");
  std::vector<DecodedTag> out;
  for (size_t k = 0; k < bins.size(); ++k) out.push_back(DecodeBin(cfg.tags[k], bins[k]));
  return out;
}

std::string Describe(const DecodedTag& d) {
  std::ostringstream os;
  const std::string& name = d.tag->name;
  if (d.underflow) os << name << " < " << d.hi << "  (underflow)";
  else if (d.overflow) os << name << " >= " << d.lo << "  (overflow or NaN)";
  else os << d.lo << " <= " << name << " < " << d.hi << "  (bin " << d.bin << " of " << d.tag->edges.size() - 1 << ")";
  return os.str();
}
