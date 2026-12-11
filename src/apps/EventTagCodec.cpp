#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "codec/EventTagCodec.hpp"
#include "config/EventTagConfig.hpp"
#include "format/EventTagFormat.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"
#include "EventTagArgs.hpp"
#include "tag/EventTagLayout.hpp"

namespace fs = std::filesystem;

namespace {

std::string Usage(const std::string& prog) {
  return "Usage: " + prog + " encode -i config.yaml [-f files.txt] [-o output_dir] [-F root|at]\n"
         "       " + prog + " decode -i config.yaml TAG [TAG ...]\n"
         "  encode: -f / -o override input.filelist / output.dir in the config\n"
         "          -F at also writes an empty AnalysisTree Configuration, so TaskManager can friend the tag files\n"
         "          (default root: the evTree tree only)\n"
         "  decode: TAG is two digits per bin index, in config order, e.g. 070401 (= 7, 4, 1)\n";
}

int RunEncode(const Args& args) {
  args.NoPositional();
  const Config cfg = ReadConfig(args.Need('i'));
  const std::string list = Either(args.Get('f'), cfg.filelist, "file list (-f or input.filelist in config)");
  const std::string out_dir = Either(args.Get('o'), cfg.output_dir, "output dir (-o or output.dir in config)");
  const std::string format_text = args.Get('F');
  const TagFileFormat format = format_text.empty() ? TagFileFormat::kRoot : ParseTagFileFormat(format_text);
  const auto files = ReadFileList(list);
  fs::create_directories(out_dir);
  for (const auto& f : files) {
    std::cout << "Tagging " << f << "\n";
    const Long64_t events = EncodeFile(f, cfg, out_dir, format);
    std::cout << "  " << events << " events -> " << TagFilePath(out_dir, f) << "\n";
  }
  return 0;
}

int RunDecode(const Args& args) {
  const Config cfg = ReadConfig(args.Need('i'));
  if (args.Positional().empty()) throw UsageError("no TAG given");
  std::size_t width = 0;
  for (const auto& a : cfg.axes) width = std::max(width, a.branch.size() + a.field.size() + 1);
  for (const auto& text : args.Positional()) {
    const auto bins = Bins(ParseTag(cfg, text), cfg.axes.size());
    std::cout << "tag " << text << "\n";
    for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
      const DecodedBin d = DecodeBin(cfg.axes[k], bins[k]);
      const std::string src = d.axis->branch + "." + d.axis->field;
      std::cout << "  " << src << std::string(width - src.size() + 2, ' ') << Describe(d) << "\n";
    }
  }
  return 0;
}

}

int main(int argc, char** argv) {
  const std::string usage = Usage(argv[0]);
  const std::string mode = argc > 1 ? argv[1] : "";
  const bool encode = mode == "encode";
  if (!encode && mode != "decode") {
    if (mode == "-h" || mode == "--help") {
      std::cout << usage;
      return 0;
    }
    std::cerr << (mode.empty() ? "" : "unknown mode " + mode + "\n") << usage;
    return 1;
  }
  return RunApp("EventTagCodec " + mode, usage, [&] {
    const Args args(argc, argv, 2, encode ? "ifoF" : "i");
    if (args.Help()) {
      std::cout << usage;
      return 0;
    }
    return encode ? RunEncode(args) : RunDecode(args);
  });
}
