#include <algorithm>
#include <cctype>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "config/EventTagConfig.hpp"
#include "decode/EventTagDecode.hpp"
#include "format/EventTagFormat.hpp"
#include "tag/EventTagLayout.hpp"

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
    for (const auto& a : cfg.axes) width = std::max(width, a.branch.size() + a.field.size() + 1);
    for (const auto& text : tags) {
      const auto bins = Bins(ParseTag(cfg, text), cfg.axes.size());
      std::cout << "tag " << text << "\n";
      for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
        const DecodedBin d = DecodeBin(cfg.axes[k], bins[k]);
        const std::string src = d.axis->branch + "." + d.axis->field;
        std::cout << "  " << src << std::string(width - src.size() + 2, ' ') << Describe(d) << "\n";
      }
    }
  } catch (const std::exception& e) {
    std::cerr << "EventTagDecoder: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
