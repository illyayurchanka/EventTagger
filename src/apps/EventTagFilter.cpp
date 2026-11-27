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
  const std::string usage = std::string("Usage: ") + argv[0] + " -i config.yaml -t TAG -d DISTANCE [-f files.txt] [-o output_dir]\n"
                            "  prints the events whose tag is at most DISTANCE from TAG\n"
                            "  TAG: two digits per bin index, in config order, e.g. 070401 (= 7, 4, 1)\n"
                            "  -f / -o override input.filelist / output.dir in the config (the tag files are read from output.dir)\n";
  std::string cfg_path, tag_text, dist_text, list_path, out_dir;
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
      else if (a == "-f") list_path = next();
      else if (a == "-o") out_dir = next();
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
    if (list_path.empty()) list_path = cfg.filelist;
    if (out_dir.empty()) out_dir = cfg.output_dir;
    if (list_path.empty()) throw std::runtime_error("no file list (-f or input.filelist in config)");
    if (out_dir.empty()) throw std::runtime_error("no output dir (-o or output.dir in config)");

    long long passing = 0;
    for (const auto& in : ReadFileList(list_path)) {
      const std::string tag_file = TagFilePath(out_dir, in);
      for (const NearEvent& e : NearEvents(cfg, tag_file, center, max_distance)) {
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
