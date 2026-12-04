#include <filesystem>
#include <iostream>
#include <string>

#include <TROOT.h>
#include <TStyle.h>

#include "config/EventTagConfig.hpp"
#include "EventTagArgs.hpp"
#include "EventTagDraw.hpp"
#include "input/EventTagInput.hpp"

namespace fs = std::filesystem;

int main(int argc, char** argv) {
  const std::string usage = std::string("Usage: ") + argv[0] + " -i config.yaml [-f files.txt] [-o output_dir]\n"
                            "  -f / -o override input.filelist / output.dir in the config\n";
  return RunApp("EventTagViz", usage, [&] {
    const Args args(argc, argv, 1, "ifo");
    if (args.Help()) {
      std::cout << usage;
      return 0;
    }
    args.NoPositional();
    Config cfg = ReadConfig(args.Need('i'));
    const std::string list = Either(args.Get('f'), cfg.filelist, "file list (-f or input.filelist in config)");
    const std::string out_dir = Either(args.Get('o'), cfg.output_dir, "output dir (-o or output.dir in config)");

    gROOT->SetBatch(true);
    gStyle->SetOptStat(0);
    const auto files = ReadFileList(list);
    fs::create_directories(out_dir);
    auto hists = MakeVizHists(cfg);
    for (const auto& f : files) {
      std::cout << "Reading " << f << "\n";
      std::cout << "  " << FillVizHists(f, cfg, hists) << " events\n";
    }
    DrawViz(cfg, hists, out_dir);
    return 0;
  });
}
