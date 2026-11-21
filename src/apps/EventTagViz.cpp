// EventTagViz — draws the tag binning of a config over the data.
//
// For every entry of tags in the YAML config: one pad with a fine histogram of the raw field values
// from the input files, a dashed line at every bin edge, and the tag number (bin index) written
// in each section: 1..N between the edges, 0 (underflow) left and N+1 (overflow) right of them.
// All pads sit on one TCanvas, saved as <output_dir>/evtag_viz.pdf and .png.
//
// Usage: EventTagViz -i config.yaml [-f files.txt] [-o output_dir]
// -f / -o override input.filelist / output.dir from the config (same as EventTagEncoder).

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include <TROOT.h>
#include <TStyle.h>

#include "EventTagConfig.hpp"  // ReadConfig
#include "EventTagDraw.hpp"    // MakeVizHists, FillVizHists, DrawViz
#include "EventTagInput.hpp"   // ReadFileList

namespace fs = std::filesystem;

// ---------------------------------------------------------------- main

int main(int argc, char** argv) {
  std::string cfg_path, list_path, out_dir;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto next = [&]() -> std::string {
      if (i + 1 >= argc) throw std::runtime_error("missing value for " + a);
      return argv[++i];
    };
    try {
      if (a == "-i") cfg_path = next();
      else if (a == "-f") list_path = next();
      else if (a == "-o") out_dir = next();
      else throw std::runtime_error("unknown option " + a);
    } catch (const std::exception& e) {
      std::cerr << e.what() << "\n";
      return 1;
    }
  }
  const std::string usage = std::string("Usage: ") + argv[0] + " -i config.yaml [-f files.txt] [-o output_dir]\n"
                            "  -f / -o override input.filelist / output.dir in the config\n";
  if (cfg_path.empty()) {
    std::cerr << usage;
    return 1;
  }

  try {
    Config cfg = ReadConfig(cfg_path);
    if (list_path.empty()) list_path = cfg.filelist;// flag wins over config
    if (out_dir.empty()) out_dir = cfg.output_dir;
    if (list_path.empty()) {
      std::cerr << "EventTagViz: no file list (-f or input.filelist in config)\n" << usage;
      return 1;
    }
    if (out_dir.empty()) {
      std::cerr << "EventTagViz: no output dir (-o or output.dir in config)\n" << usage;
      return 1;
    }

    gROOT->SetBatch(true);
    gStyle->SetOptStat(0);
    const auto files = ReadFileList(list_path);
    fs::create_directories(out_dir);

    auto hists = MakeVizHists(cfg);
    for (const auto& f : files) {
      std::cout << "Reading " << f << "\n";
      std::cout << "  " << FillVizHists(f, cfg, hists) << " events\n";
    }
    DrawViz(cfg, hists, out_dir);
  } catch (const std::exception& e) {
    std::cerr << "EventTagViz: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
