// EventTagger — tag-encoder for AnalysisTree files.
//
// For every event, each [[tag]] in the TOML config turns one event-header field into a
// histogram-style bin index (1..N for the bins, 0 = underflow, N+1 = overflow).
// The indices form a std::vector<int> (TOML order). Each input file is copied in full to
//   <output_dir>/evtag.<input_name>
// with two extra branches:
//   EventTag.  AnalysisTree::EventHeader with int fields evtag_<name> (added to the Configuration)
//   evtag      std::vector<int>
// and one CSV database <output_dir>/<csv> maps (file, entry) -> tags.
//
// Usage: EventTagger -i config.toml [-f files.txt] [-o output_dir]
// -f / -o override [input] filelist / [output] dir from the config.

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <TFile.h>
#include <TKey.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "toml.hpp"

namespace fs = std::filesystem;
using AnalysisTree::BranchConfig;
using AnalysisTree::Configuration;
using AnalysisTree::DetType;
using AnalysisTree::EventHeader;
using AnalysisTree::Types;

struct Tag {
  std::string name, branch, field;
  std::vector<double> edges;// N+1 edges -> N bins [e_i, e_i+1)
  Types type{Types::kFloat};
  int field_id{0};   // id inside the input branch
  int out_field_id{0};// id inside EventTag

  int Bin(double x) const {// ROOT convention: 0 underflow, 1..N, N+1 overflow (NaN -> overflow)
        return int(std::upper_bound(edges.begin(), edges.end(), x) - edges.begin());
  }
};

struct Config {
  std::string tree;// empty -> the single TTree in the file
  std::string csv{"evtag.db.csv"};
  std::string filelist;  // [input] filelist, overridden by -f
  std::string output_dir;// [output] dir, overridden by -o
  std::vector<Tag> tags;
};

// ---------------------------------------------------------------- config

static Config ReadConfig(const std::string& path) {
  toml::table t = toml::parse_file(path);
  Config c;
  c.tree = t["input"]["tree"].value_or(std::string{});
  c.filelist = t["input"]["filelist"].value_or(std::string{});
  c.output_dir = t["output"]["dir"].value_or(std::string{});
  c.csv = t["output"]["csv"].value_or(c.csv);

  auto* arr = t["tag"].as_array();
  if (!arr || arr->empty()) throw std::runtime_error("config: no [[tag]] blocks");

  for (auto& node : *arr) {
    auto& tb = *node.as_table();
    Tag tag;
    tag.branch = tb["branch"].value_or(std::string{});
    tag.field = tb["field"].value_or(std::string{});
    tag.name = tb["name"].value_or(tag.field);
    if (tag.branch.empty() || tag.field.empty()) throw std::runtime_error("config: [[tag]] needs branch and field");

    if (auto* e = tb["edges"].as_array()) {
      for (auto& v : *e) tag.edges.push_back(v.value<double>().value());
    } else if (auto* r = tb["range"].as_array(); r && r->size() == 2) {
      const double lo = (*r)[0].value<double>().value(), hi = (*r)[1].value<double>().value();
      const double w = tb["width"].value<double>().value_or(0.);
      if (w <= 0 || hi <= lo) throw std::runtime_error("config: tag '" + tag.name + "' needs range=[lo,hi] with hi>lo and width>0");
      const int n = int(std::lround((hi - lo) / w));
      for (int i = 0; i <= n; ++i) tag.edges.push_back(lo + i * w);
    }
    if (tag.edges.size() < 2 || !std::is_sorted(tag.edges.begin(), tag.edges.end()))
      throw std::runtime_error("config: tag '" + tag.name + "' needs sorted edges or range+width");
    c.tags.push_back(std::move(tag));
  }
  return c;
}

static std::vector<std::string> ReadFileList(const std::string& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open file list " + path);
  std::vector<std::string> files;
  for (std::string line; std::getline(in, line);) {
    if (auto h = line.find('#'); h != std::string::npos) line.erase(h);// strip comment
    line.erase(0, line.find_first_not_of(" \t"));
    line.erase(line.find_last_not_of(" \t\r") + 1);
    if (!line.empty()) files.push_back(line);
  }
  return files;
}

// ---------------------------------------------------------------- helpers

static TTree* FindTree(TFile& f, const std::string& name) {
  if (!name.empty()) return f.Get<TTree>(name.c_str());
  TTree* found = nullptr;
  for (auto* obj : *f.GetListOfKeys()) {
    auto* key = static_cast<TKey*>(obj);
    if (std::string(key->GetClassName()) != "TTree") continue;
    if (found) throw std::runtime_error("several trees in file, set [input] tree in the config");
    found = key->ReadObject<TTree>();
  }
  return found;
}

// AT writes branches as "<name>." but older files may lack the dot
static std::string TreeBranchName(TTree& t, const std::string& b) {
  if (t.GetBranch((b + ".").c_str())) return b + ".";
  if (t.GetBranch(b.c_str())) return b;
  throw std::runtime_error("branch " + b + " not in tree");
}

static double ReadField(const EventHeader& h, const Tag& tag) {
  switch (tag.type) {
    case Types::kFloat: return h.GetField<float>(tag.field_id);
    case Types::kDouble: return h.GetField<double>(tag.field_id);
    case Types::kInteger: return h.GetField<int>(tag.field_id);
    case Types::kBool: return h.GetField<bool>(tag.field_id);
    default: throw std::runtime_error("unsupported field type");
  }
}

// ---------------------------------------------------------------- one file

static void ProcessFile(const std::string& in_path, Config& cfg, const fs::path& out_dir, std::ofstream& csv) {
  TFile in(in_path.c_str(), "READ");
  if (in.IsZombie()) throw std::runtime_error("cannot open " + in_path);
  auto* in_conf = in.Get<Configuration>("Configuration");
  if (!in_conf) throw std::runtime_error("no Configuration in " + in_path);
  TTree* tree = FindTree(in, cfg.tree);
  if (!tree) throw std::runtime_error("tree not found in " + in_path);

  // resolve fields, build EventTag branch config
  BranchConfig tag_conf("EventTag", DetType::kEventHeader, "event tags (bin indices)");
  for (auto& tag : cfg.tags) {
    const auto& bc = in_conf->GetBranchConfig(tag.branch);
    if (bc.GetType() != DetType::kEventHeader)
      throw std::runtime_error("tag '" + tag.name + "': branch " + tag.branch + " is not an event header");
    if (!bc.HasField(tag.field)) throw std::runtime_error("tag '" + tag.name + "': no field " + tag.field + " in " + tag.branch);
    tag.type = bc.GetFieldType(tag.field);
    tag.field_id = bc.GetFieldId(tag.field);
    tag_conf.AddField<int>("evtag_" + tag.name, "bin index of " + tag.branch + "." + tag.field);
  }
  for (auto& tag : cfg.tags) tag.out_field_id = tag_conf.GetFieldId("evtag_" + tag.name);

  const fs::path out_path = out_dir / ("evtag." + fs::path(in_path).filename().string());
  TFile out(out_path.c_str(), "RECREATE");
  if (out.IsZombie()) throw std::runtime_error("cannot create " + out_path.string());

  // full copy: fast clone of all baskets, no decompression
  tree->SetBranchStatus("*", true);
  out.cd();
  TTree* out_tree = tree->CloneTree(-1, "fast");
  if (!out_tree) throw std::runtime_error("CloneTree failed for " + in_path);

  // new branches, filled entry by entry
  auto* tag_header = new EventHeader(tag_conf.GetId(), tag_conf);
  std::vector<int> evtag(cfg.tags.size());
  auto* tag_branch = out_tree->Branch("EventTag.", "AnalysisTree::EventHeader", &tag_header);
  auto* vec_branch = out_tree->Branch("evtag", &evtag);

  // reading: everything off, only the needed header branches on
  tree->SetBranchStatus("*", false);
  std::map<std::string, EventHeader*> headers;
  for (const auto& tag : cfg.tags) {
    if (headers.count(tag.branch)) continue;
    const std::string bname = TreeBranchName(*tree, tag.branch);
    tree->SetBranchStatus((bname + "*").c_str(), true);// "Name.*": the split sub-branches must be enabled too
    if (bname.back() != '.') {// undotted branch: split members are named without the "<name>." prefix
      auto enable = [&](auto& self, TBranch* b) -> void {// recursive: members sit under a base-class sub-branch
        for (auto* o : *b->GetListOfBranches()) {
          auto* sub = static_cast<TBranch*>(o);
          tree->SetBranchStatus(sub->GetName(), true);
          self(self, sub);
        }
      };
      enable(enable, tree->GetBranch(bname.c_str()));
    }
    headers[tag.branch] = nullptr;
    tree->SetBranchAddress(bname.c_str(), &headers[tag.branch]);
  }

  const std::string file_name = out_path.filename().string();
  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    tree->GetEntry(i);
    for (size_t k = 0; k < cfg.tags.size(); ++k) {
      const auto& tag = cfg.tags[k];
      evtag[k] = tag.Bin(ReadField(*headers[tag.branch], tag));
      tag_header->SetField(evtag[k], tag.out_field_id);
    }
    tag_branch->Fill();
    vec_branch->Fill();

    csv << file_name << ',' << i << ',';
    for (size_t k = 0; k < evtag.size(); ++k) csv << (k ? ";" : "") << evtag[k];
    for (int v : evtag) csv << ',' << v;
    csv << '\n';
  }
  tree->ResetBranchAddresses();

  // write tree, updated Configuration, and every other top-level object unchanged
  Configuration out_conf(*in_conf);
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
  const std::string usage = std::string("Usage: ") + argv[0] + " -i config.toml [-f files.txt] [-o output_dir]\n"
                            "  -f / -o override [input] filelist / [output] dir in the config\n";
  if (cfg_path.empty()) {
    std::cerr << usage;
    return 1;
  }

  try {
    Config cfg = ReadConfig(cfg_path);
    if (list_path.empty()) list_path = cfg.filelist;// flag wins over config
    if (out_dir.empty()) out_dir = cfg.output_dir;
    if (list_path.empty() && out_dir.empty()) {
      std::cerr << "EventTagger: no file list (-f or [input] filelist in config) and output dir (-o or [output] dir in config)\n" << usage;
      return 1;
    } else if(list_path.empty()){
        std::cerr << "EventTagger: no file list (-f or [input] filelist in config)\n" << usage;
        return 1;
    } else if(out_dir.empty()){
      std::cerr << "EventTagger: no output dir (-0 or [output] in config)\n" << usage;
      return 1;
    }

    const auto files = ReadFileList(list_path);
    fs::create_directories(out_dir);

    std::ofstream csv(fs::path(out_dir) / cfg.csv);
    csv << "file,entry,evtag";
    for (const auto& t : cfg.tags) csv << ",evtag_" << t.name;
    csv << '\n';

    for (const auto& f : files) {
      std::cout << "Tagging " << f << "\n";
      ProcessFile(f, cfg, out_dir, csv);
    }
  } catch (const std::exception& e) {
    std::cerr << "EventTagger: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
#endif// EVENTTAGGER_NO_MAIN
