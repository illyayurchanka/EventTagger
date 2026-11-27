#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

#include "config/EventTagConfig.hpp"
#include "distance/EventTagDistance.hpp"
#include "format/EventTagFormat.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"

namespace {
double ParseDistance(const std::string& text) {
  std::size_t used = 0;
  double d = 0;
  try {
    d = std::stod(text, &used);
  } catch (const std::exception&) {
    used = 0;
  }
  if (used == 0 || used != text.size() || !std::isfinite(d) || d < 0)
    throw std::runtime_error("distance '" + text + "': must be a number >= 0");
  return d;
}
}

int main(int argc, char** argv) {
  const std::string usage = std::string("Usage: ") + argv[0] + " -i config.yaml -t TAG -d DISTANCE\n"
                            "  prints the events whose tag is at most DISTANCE from TAG\n"
                            "  TAG: two digits per bin index, in config order, e.g. 070401 (= 7, 4, 1)\n"
                            "  the tag files are read from output.dir, one per file in input.filelist\n";
  std::string cfg_path, tag_text, dist_text;
  try {
    for (int i = 1; i < argc; ++i) {
      const std::string a = argv[i];
      auto next = [&]() -> std::string {
        if (i + 1 >= argc) throw std::runtime_error("missing value for " + a);
        return argv[++i];
      };
      if (a == "-i") cfg_path = next();
      else if (a == "-t") tag_text = next();
      else if (a == "-d") dist_text = next();
      else if (a == "-h" || a == "--help") {
        std::cout << usage;
        return 0;
      } else throw std::runtime_error("unknown option " + a);
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
  if (cfg_path.empty() || tag_text.empty() || dist_text.empty()) {
    std::cerr << usage;
    return 1;
  }

  try {
    const Config cfg = ReadConfig(cfg_path);
    const ULong64_t center = ParseTag(cfg, tag_text);
    const double max_distance = ParseDistance(dist_text);
    if (cfg.filelist.empty()) throw std::runtime_error("no input.filelist in config");
    if (cfg.output_dir.empty()) throw std::runtime_error("no output.dir in config");

    long long passing = 0;
    for (const auto& in : ReadFileList(cfg.filelist)) {
      const std::string tag_file = TagFilePath(cfg.output_dir, in);
      for (const NearEvent& e : NearEvents(tag_file, cfg.tree, center, max_distance)) {
        std::cout << tag_file << "  " << e.entry << "  " << FormatTag(cfg, e.tag) << "  " << std::setprecision(4)
                  << e.distance << "\n";
        ++passing;
      }
    }
    std::cerr << passing << " events within distance " << max_distance << " of " << tag_text << "\n";
  } catch (const std::exception& e) {
    std::cerr << "EventTagFilter: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
