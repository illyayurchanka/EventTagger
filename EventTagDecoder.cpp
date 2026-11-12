// EventTagDecoder — turns event tags written by EventTagEncoder back into event properties.
//
// A tag is the vector of bin indices EventTagEncoder stores per event (evtag branch, or the
// "evtag" column of its CSV database, e.g. "070401"). With the same YAML config the encoder
// used, each index is mapped back to the interval its field value lies in:
//   0        underflow   value <  edges[0]
//   1..N     bin i       edges[i-1] <= value < edges[i]
//   N+1      overflow    value >= edges[N]   (the encoder also puts NaN here)
//
// Usage: EventTagDecoder -i config.yaml TAG [TAG ...]
// TAG is "070401": two digits (zero-padded) per entry of tags, in config order.

#include <cctype>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "EventTagCommon.hpp"

struct DecodedTag {
  const Tag* tag{nullptr};
  int bin{0};
  double lo{0}, hi{0};// value in [lo, hi); lo = -inf for underflow, hi = +inf for overflow
  bool underflow{false}, overflow{false};
};

// inverse of Tag::Bin
static DecodedTag DecodeBin(const Tag& tag, int bin) {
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

// ParseTag ("070401" -> {7, 4, 1}) lives in EventTagCommon.hpp

static std::vector<DecodedTag> Decode(const Config& cfg, const std::vector<int>& bins) {
  if (bins.size() != cfg.tags.size())
    throw std::runtime_error("tag has " + std::to_string(bins.size()) + " indices, config defines " + std::to_string(cfg.tags.size()) + " tags");
  std::vector<DecodedTag> out;
  for (size_t k = 0; k < bins.size(); ++k) out.push_back(DecodeBin(cfg.tags[k], bins[k]));
  return out;
}

// "6 <= b < 8", "M < 0  (underflow)", "M >= 1000  (overflow or NaN)"
static std::string Describe(const DecodedTag& d) {
  std::ostringstream os;
  const std::string& name = d.tag->name;
  if (d.underflow) os << name << " < " << d.hi << "  (underflow)";
  else if (d.overflow) os << name << " >= " << d.lo << "  (overflow or NaN)";
  else os << d.lo << " <= " << name << " < " << d.hi << "  (bin " << d.bin << " of " << d.tag->edges.size() - 1 << ")";
  return os.str();
}

// ---------------------------------------------------------------- main

#ifndef EVENTTAGDECODER_NO_MAIN// tests include this file and bring their own main()
int main(int argc, char** argv) {
  const std::string usage = std::string("Usage: ") + argv[0] + " -i config.yaml TAG [TAG ...]\n"
                            "  TAG: two digits per bin index, in config order, e.g. 070401 (= 7, 4, 1)\n";
  std::string cfg_path;
  std::vector<std::string> tags;
  try {
    for (int i = 1; i < argc; ++i) {
      const std::string a = argv[i];
      auto next = [&]() -> std::string {
        if (i + 1 >= argc) throw std::runtime_error("missing value for " + a);
        return argv[++i];
      };
      if (a == "-i") cfg_path = next();
      else if (a == "-h" || a == "--help") {
        std::cout << usage;
        return 0;
      } else if (a.size() > 1 && a[0] == '-' && !std::isdigit(static_cast<unsigned char>(a[1])))
        throw std::runtime_error("unknown option " + a);
      else tags.push_back(a);
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
  if (cfg_path.empty() || tags.empty()) {
    std::cerr << usage;
    return 1;
  }

  try {
    const Config cfg = ReadConfig(cfg_path);
    size_t width = 0;
    for (const auto& t : cfg.tags) width = std::max(width, t.branch.size() + t.field.size() + 1);
    for (const auto& text : tags) {
      const auto dec = Decode(cfg, ParseTag(text));
      std::cout << "tag " << text << "\n";
      for (const auto& d : dec) {
        const std::string src = d.tag->branch + "." + d.tag->field;
        std::cout << "  " << src << std::string(width - src.size() + 2, ' ') << Describe(d) << "\n";
      }
    }
  } catch (const std::exception& e) {
    std::cerr << "EventTagDecoder: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
#endif// EVENTTAGDECODER_NO_MAIN
