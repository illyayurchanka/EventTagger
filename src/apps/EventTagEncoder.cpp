// EventTagEncoder — tag-encoder for AnalysisTree files.
//
// For every event, each entry of tags in the YAML config turns one event-header field into a
// histogram-style bin index (1..N for the bins, 0 = underflow, N+1 = overflow).
// The indices form a std::vector<int> (config order). For each input file it writes
//   <output_dir>/evtag.<input_name>
// with the branches (see EncodeFile in the EventTag library):
//   EventTag.  AnalysisTree::EventHeader with int fields evtag_<name> (added to the Configuration)
//   evtag      std::vector<int>
//
// Usage: EventTagEncoder -i config.yaml [-f files.txt] [-o output_dir]
// -f / -o override input.filelist / output.dir from the config.

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include "EventTagConfig.hpp"  // ReadConfig
#include "EventTagEncode.hpp"  // EncodeFile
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
    if (list_path.empty() && out_dir.empty()) {
      std::cerr << "EventTagEncoder: no file list (-f or input.filelist in config) and output dir (-o or output.dir in config)\n" << usage;
      return 1;
    } else if(list_path.empty()){
        std::cerr << "EventTagEncoder: no file list (-f or input.filelist in config)\n" << usage;
        return 1;
    } else if(out_dir.empty()){
      std::cerr << "EventTagEncoder: no output dir (-o or output.dir in config)\n" << usage;
      return 1;
    }

    const auto files = ReadFileList(list_path);
    fs::create_directories(out_dir);

    for (const auto& f : files) {
      std::cout << "Tagging " << f << "\n";
      const EncodeResult r = EncodeFile(f, cfg, out_dir);
      std::cout << "  " << r.events << " events -> " << r.output << "\n";
    }
  } catch (const std::exception& e) {
    std::cerr << "EventTagEncoder: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
