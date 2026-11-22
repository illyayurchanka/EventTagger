#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include "config/EventTagConfig.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"

namespace fs = std::filesystem;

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
    const Config cfg = ReadConfig(cfg_path);
    if (list_path.empty()) list_path = cfg.filelist;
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
    CheckTagFilePaths(out_dir, files);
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
