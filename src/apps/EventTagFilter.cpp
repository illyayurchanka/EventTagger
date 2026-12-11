#include <iostream>
#include <string>

#include "config/EventTagConfig.hpp"
#include "EventTagArgs.hpp"
#include "filter/EventTagFilter.hpp"
#include "format/EventTagFormat.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"

int main(int argc, char** argv) {
  const std::string usage = std::string("Usage: ") + argv[0] + " -i config.yaml -t TAG -d DISTANCE\n"
                            "  prints the events whose tag is at most DISTANCE from TAG, with the squared distance\n"
                            "  TAG: two digits per bin index, in config order, e.g. 070401 (= 7, 4, 1)\n"
                            "  the tag files are read from output.dir, one per file in input.filelist\n";
  return RunApp("EventTagFilter", usage, [&] {
    const Args args(argc, argv, 1, "itd");
    if (args.Help()) {
      std::cout << usage;
      return 0;
    }
    args.NoPositional();
    const Config cfg = ReadConfig(args.Need('i'));
    const std::string tag_text = args.Need('t');
    const ULong64_t center = ParseTag(cfg, tag_text);
    const double max_distance = ParseNumber(args.Need('d'), "distance");
    const TagFilter filter(center, cfg.axes.size(), max_distance);
    const std::string list = Either("", cfg.filelist, "input.filelist in config");
    const std::string out_dir = Either("", cfg.output_dir, "output.dir in config");

    long long passing = 0;
    for (const auto& in : ReadFileList(list)) {
      const std::string tag_file = TagFilePath(out_dir, in);
      NearEvents near(tag_file, filter);
      for (NearEvent e; near.Next(e);) {
        std::cout << tag_file << "  " << e.entry << "  " << FormatTag(cfg, e.tag) << "  " << e.distance2 << "\n";
        ++passing;
      }
    }
    std::cerr << passing << " events within distance " << Show(max_distance) << " of " << tag_text << "\n";
    return 0;
  });
}
