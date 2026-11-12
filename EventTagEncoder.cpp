// EventTagEncoder — tag-encoder for AnalysisTree files.
//
// For every event, each entry of tags in the YAML config turns one event-header field into a
// histogram-style bin index (1..N for the bins, 0 = underflow, N+1 = overflow).
// The indices form a std::vector<int> (config order). Each input file is copied in full to
//   <output_dir>/evtag.<input_name>
// with two extra branches:
//   EventTag.  AnalysisTree::EventHeader with int fields evtag_<name> (added to the Configuration)
//   evtag      std::vector<int>
// and one CSV database <output_dir>/<csv> maps (file, entry) -> tags.
//
// Usage: EventTagEncoder -i config.yaml [-f files.txt] [-o output_dir]
// -f / -o override input.filelist / output.dir from the config.

// #include <algorithm>
// #include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
// #include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <TFile.h>
#include <TKey.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "EventTagCommon.hpp"

namespace fs = std::filesystem;
using AnalysisTree::BranchConfig;
using AnalysisTree::Configuration;
using AnalysisTree::DetType;
using AnalysisTree::EventHeader;
// using AnalysisTree::Types;

// Tag, Config, ReadConfig, CsvHeader, FormatTag and the input helpers (ReadFileList, FindTree,
// TreeBranchName, ReadField, ResolveFields, AttachHeaders) live in EventTagCommon.hpp

// ---------------------------------------------------------------- one file

static void ProcessFile(const std::string& in_path, Config& cfg, const fs::path& out_dir, std::ofstream& csv) {
  TFile in(in_path.c_str(), "READ");
  if (in.IsZombie()) throw std::runtime_error("cannot open " + in_path);
  auto* in_conf = in.Get<Configuration>("Configuration");
  if (!in_conf) throw std::runtime_error("no Configuration in " + in_path);
  TTree* tree = FindTree(in, cfg.tree);

  // resolve fields, build EventTag branch config
  BranchConfig tag_conf("EventTag", DetType::kEventHeader, "event tags (bin indices)");
  ResolveFields(cfg, *in_conf);
  for (const auto& tag : cfg.tags)
    tag_conf.AddField<int>("evtag_" + tag.name, "bin index of " + tag.branch + "." + tag.field);
  for (auto& tag : cfg.tags) tag.out_field_id = tag_conf.GetFieldId("evtag_" + tag.name);

  const fs::path out_path = out_dir / ("evtag." + fs::path(in_path).filename().string());
  TFile out(out_path.c_str(), "RECREATE");
  if (out.IsZombie()) throw std::runtime_error("cannot create " + out_path.string());

  // full copy: fast clone of all baskets, no decompression
  tree->SetBranchStatus("*", true);
  // WE DON'T NEED TO CLONE ONLY EVENT TAGS
  out.cd();
  auto* out_tree = new TTree(tree->GetName(), "AnalysisTree event tags");  // owned by `out`

  // new branches, filled entry by entry
  auto* tag_header = new EventHeader(tag_conf.GetId(), tag_conf);
  std::vector<int> evtag(cfg.tags.size());
  out_tree->Branch("EventTag.", "AnalysisTree::EventHeader", &tag_header);
  out_tree->Branch("evtag", &evtag);

  // reading: everything off, only the needed header branches on
  std::map<std::string, EventHeader*> headers;
  AttachHeaders(*tree, cfg, headers);

  const std::string file_name = out_path.filename().string();
  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    tree->GetEntry(i);
    for (size_t k = 0; k < cfg.tags.size(); ++k) {
      const auto& tag = cfg.tags[k];
      evtag[k] = tag.Bin(ReadField(*headers[tag.branch], tag));
      tag_header->SetField(evtag[k], tag.out_field_id);
    }
    out_tree->Fill();  // new tree: fill whole entries (branch-level Fill leaves GetEntries() at 0)

    csv << file_name << ',' << i << ',' << FormatTag(evtag);
    for (int v : evtag) csv << ',' << v;
    csv << '\n';
  }
  tree->ResetBranchAddresses();

  // write tree, updated Configuration, and every other top-level object unchanged
  Configuration out_conf("Configuration");
  out_conf.AddBranchConfig(tag_conf);

  out.cd();
  out_tree->Write("", TObject::kOverwrite);
  out_conf.Write("Configuration");
  std::set<std::string> written{"Configuration", tree->GetName()};
  for (auto* obj : *in.GetListOfKeys()) {// highest cycle comes first
    auto* key = static_cast<TKey*>(obj);
    const std::string kname = key->GetName();
    if (!written.insert(kname).second) continue;
    std::unique_ptr<TObject> o(key->ReadObj());
    out.cd();
    o->Write(kname.c_str());
  }
  out.Close();
  delete tag_header;
  std::cout << "  " << n << " events -> " << out_path.string() << "\n";
}

// ---------------------------------------------------------------- main

#ifndef EVENTTAGGER_NO_MAIN// tests include this file and bring their own main()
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

    std::ofstream csv(fs::path(out_dir) / cfg.csv);
    csv << CsvHeader(cfg) << '\n';

    for (const auto& f : files) {
      std::cout << "Tagging " << f << "\n";
      ProcessFile(f, cfg, out_dir, csv);
    }
  } catch (const std::exception& e) {
    std::cerr << "EventTagEncoder: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
#endif// EVENTTAGGER_NO_MAIN
