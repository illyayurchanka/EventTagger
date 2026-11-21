// EventTagDecoder — turns event tags written by EventTagEncoder back into event properties.
//
// A tag is the vector of bin indices EventTagEncoder stores per event (evtag branch), written
// as text with two digits per index, e.g. "070401". With the same YAML config the encoder
// used, each index is mapped back to the interval its field value lies in:
//   0        underflow   value <  edges[0]
//   1..N     bin i       edges[i-1] <= value < edges[i]
//   N+1      overflow    value >= edges[N]   (the encoder also puts NaN here)
//
// Usage: EventTagDecoder -i config.yaml TAG [TAG ...]
// TAG is "070401": two digits (zero-padded) per entry of tags, in config order.

#include <algorithm>
#include <cctype>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "EventTagConfig.hpp"  // ReadConfig
#include "EventTagDecode.hpp"  // Decode, Describe
#include "EventTagFormat.hpp"  // ParseTag

// ---------------------------------------------------------------- main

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
