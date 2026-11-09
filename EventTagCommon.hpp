// EventTagCommon.hpp — logic shared by the encoder (EventTagEncoder.cpp) and the decoder
// (EventTagDecoder.cpp), so both agree on:
//   - the TOML config:      Tag, Config, ReadConfig
//   - the bin convention:   Tag::Bin (0 underflow, 1..N bins [e_i, e_i+1), N+1 overflow incl. NaN)
//   - the tag text format:  FormatTag / ParseTag ("7;4;1", one bin index per [[tag]] in TOML order)
//   - the CSV database:     CsvHeader ("file,entry,evtag,evtag_<name>...")
//   - comparing tags:       TagDistance (Euclidean, in bin units)
// and the encoder and EventTagViz.cpp read the input files the same way:
//   - ReadFileList, FindTree, TreeBranchName, ReadField, ResolveFields, AttachHeaders
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/Constants.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "toml.hpp"

// ---------------------------------------------------------------- config

struct Tag {
  std::string name, branch, field;
  std::vector<double> edges;// N+1 edges -> N bins [e_i, e_i+1)
  AnalysisTree::Types type{AnalysisTree::Types::kFloat};
  int field_id{0};   // id inside the input branch
  int out_field_id{0};// id inside EventTag

  int Bin(double x) const {// ROOT convention: 0 underflow, 1..N, N+1 overflow (NaN -> overflow)
    return int(std::upper_bound(edges.begin(), edges.end(), x) - edges.begin());
  }
};

struct Config {
  std::string tree;// [input] tree, required by FindTree
  std::string csv{"evtag.db.csv"};
  std::string filelist;  // [input] filelist, overridden by -f
  std::string output_dir;// [output] dir, overridden by -o
  std::vector<Tag> tags;
};

inline Config ReadConfig(const std::string& path) {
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

// ---------------------------------------------------------------- input (AnalysisTree files)
// Used by the encoder and EventTagViz: read the [[tag]] fields event by event.

// one path per line, '#' comments and blank lines skipped
inline std::vector<std::string> ReadFileList(const std::string& path) {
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

// the tree named by [input] tree; never returns nullptr
inline TTree* FindTree(TFile& f, const std::string& name) {
  if (name.empty()) throw std::runtime_error("config: [input] tree is required");
  auto* tree = f.Get<TTree>(name.c_str());
  if (!tree) throw std::runtime_error("tree '" + name + "' not found in " + f.GetName());
  return tree;
}

// AT writes branches as "<name>." but older files may lack the dot
inline std::string TreeBranchName(TTree& t, const std::string& b) {
  if (t.GetBranch((b + ".").c_str())) return b + ".";
  if (t.GetBranch(b.c_str())) return b;
  throw std::runtime_error("branch " + b + " not in tree");
}

inline double ReadField(const AnalysisTree::EventHeader& h, const Tag& tag) {
  using AnalysisTree::Types;
  switch (tag.type) {
    case Types::kFloat: return h.GetField<float>(tag.field_id);
    case Types::kDouble: return h.GetField<double>(tag.field_id);
    case Types::kInteger: return h.GetField<int>(tag.field_id);
    case Types::kBool: return h.GetField<bool>(tag.field_id);
    default: throw std::runtime_error("unsupported field type");
  }
}

// fill Tag::type / Tag::field_id from the file's Configuration; unknown branch/field throws
inline void ResolveFields(Config& cfg, const AnalysisTree::Configuration& conf) {
  for (auto& tag : cfg.tags) {
    const auto& bc = conf.GetBranchConfig(tag.branch);
    if (bc.GetType() != AnalysisTree::DetType::kEventHeader)
      throw std::runtime_error("tag '" + tag.name + "': branch " + tag.branch + " is not an event header");
    if (!bc.HasField(tag.field)) throw std::runtime_error("tag '" + tag.name + "': no field " + tag.field + " in " + tag.branch);
    tag.type = bc.GetFieldType(tag.field);
    tag.field_id = bc.GetFieldId(tag.field);
  }
}

// switch every branch off, then on (and attached) only the header branches the tags need.
// headers[branch] is filled by tree.GetEntry(); call tree.ResetBranchAddresses() when done.
inline void AttachHeaders(TTree& tree, const Config& cfg, std::map<std::string, AnalysisTree::EventHeader*>& headers) {
  tree.SetBranchStatus("*", false);
  for (const auto& tag : cfg.tags) {
    if (headers.count(tag.branch)) continue;
    const std::string bname = TreeBranchName(tree, tag.branch);
    tree.SetBranchStatus((bname + "*").c_str(), true);// "Name.*": the split sub-branches must be enabled too
    if (bname.back() != '.') {// undotted branch: split members are named without the "<name>." prefix
      auto enable = [&](auto& self, TBranch* b) -> void {// recursive: members sit under a base-class sub-branch
        for (auto* o : *b->GetListOfBranches()) {
          auto* sub = static_cast<TBranch*>(o);
          tree.SetBranchStatus(sub->GetName(), true);
          self(self, sub);
        }
      };
      enable(enable, tree.GetBranch(bname.c_str()));
    }
    headers[tag.branch] = nullptr;
    tree.SetBranchAddress(bname.c_str(), &headers[tag.branch]);
  }
}

// ---------------------------------------------------------------- CSV database

// header line of the CSV database the encoder writes (no newline); kept here so a future
// CSV reader (e.g. in the decoder) checks against the same format
inline std::string CsvHeader(const Config& cfg) {
  std::string h = "file,entry,evtag";
  for (const auto& t : cfg.tags) h += ",evtag_" + t.name;
  return h;
}

// ---------------------------------------------------------------- tag text format

// {7, 4, 1} -> "7;4;1" (the evtag column of the encoder's CSV database)
inline std::string FormatTag(const std::vector<int>& bins) {
  std::string s;
  for (std::size_t k = 0; k < bins.size(); ++k) s += (k ? ";" : "") + std::to_string(bins[k]);
  return s;
}

// "7;4;1", "7,4,1", "7 4 1" -> {7, 4, 1}
inline std::vector<int> ParseTag(const std::string& text) {
  std::string s = text;
  for (char& ch : s)
    if (ch == ';' || ch == ',' || ch == '\t') ch = ' ';
  std::istringstream is(s);
  std::vector<int> bins;
  std::string tok;
  while (is >> tok) {
    std::size_t used = 0;
    int v = 0;
    try {
      v = std::stoi(tok, &used);
    } catch (const std::exception&) {
      used = 0;
    }
    if (used != tok.size()) throw std::runtime_error("tag '" + text + "': '" + tok + "' is not an integer");
    bins.push_back(v);
  }
  if (bins.empty()) throw std::runtime_error("empty tag");
  return bins;
}

// ---------------------------------------------------------------- distance

// Euclidean distance between two tags, d(a, b) = sqrt( sum_k (a_k - b_k)^2 ), over all tag
// properties k, in bin units. Works for any numeric element type, so decoded values (e.g. bin
// centres as std::vector<double>) can be compared the same way.
template <typename T>
double TagDistance(const std::vector<T>& a, const std::vector<T>& b) {
  static_assert(std::is_arithmetic_v<T>, "TagDistance: tag elements must be numeric");
  if (a.size() != b.size())
    throw std::invalid_argument("TagDistance: tags have different sizes (" + std::to_string(a.size()) + " vs " +
                                std::to_string(b.size()) + ")");
  double sum = 0.;
  for (std::size_t k = 0; k < a.size(); ++k) {
    const double d = double(a[k]) - double(b[k]);
    sum += d * d;
  }
  return std::sqrt(sum);
}
