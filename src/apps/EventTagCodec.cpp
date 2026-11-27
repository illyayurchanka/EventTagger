#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "codec/EventTagCodec.hpp"
#include "config/EventTagConfig.hpp"
#include "format/EventTagFormat.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"
#include "tag/EventTagLayout.hpp"

namespace fs = std::filesystem;

namespace {

std::string Usage(const std::string& prog) {
  return "Usage: " + prog + " encode -i config.yaml [-f files.txt] [-o output_dir]\n"
         "       " + prog + " decode -i config.yaml TAG [TAG ...]\n"
         "  encode: -f / -o override input.filelist / output.dir in the config\n"
         "  decode: TAG is two digits per bin index, in config order, e.g. 070401 (= 7, 4, 1)\n";
}

int RunEncode(int argc, char** argv, const std::string& usage) {
  std::string cfg_path, list_path, out_dir;
  for (int i = 2; i < argc; ++i) {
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
  if (cfg_path.empty()) {
    std::cerr << usage;
    return 1;
  }

  try {
    const Config cfg = ReadConfig(cfg_path);
    if (list_path.empty()) list_path = cfg.filelist;
    if (out_dir.empty()) out_dir = cfg.output_dir;
    if (list_path.empty() && out_dir.empty()) {
      std::cerr << "EventTagCodec encode: no file list (-f or input.filelist in config) and output dir (-o or output.dir in config)\n" << usage;
      return 1;
    } else if (list_path.empty()) {
      std::cerr << "EventTagCodec encode: no file list (-f or input.filelist in config)\n" << usage;
      return 1;
    } else if (out_dir.empty()) {
      std::cerr << "EventTagCodec encode: no output dir (-o or output.dir in config)\n" << usage;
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
    std::cerr << "EventTagCodec encode: " << e.what() << "\n";
    return 1;
  }
  return 0;
}

int RunDecode(int argc, char** argv, const std::string& usage) {
  std::string cfg_path;
  std::vector<std::string> tags;
  try {
    for (int i = 2; i < argc; ++i) {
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
    std::size_t width = 0;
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
    std::cerr << "EventTagCodec decode: " << e.what() << "\n";
    return 1;
  }
  return 0;
}

}

int main(int argc, char** argv) {
  const std::string usage = Usage(argv[0]);
  const std::string mode = argc > 1 ? argv[1] : "";
  if (mode == "encode") return RunEncode(argc, argv, usage);
  if (mode == "decode") return RunDecode(argc, argv, usage);
  if (mode == "-h" || mode == "--help") {
    std::cout << usage;
    return 0;
  }
  if (!mode.empty()) std::cerr << "unknown mode " << mode << "\n";
  std::cerr << usage;
  return 1;
}
