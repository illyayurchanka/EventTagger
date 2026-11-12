// EventTagCommon.hpp — logic shared by the encoder (EventTagEncoder.cpp) and the decoder
// (EventTagDecoder.cpp), so both agree on:
//   - the YAML config:      Tag, Config, ReadConfig
//   - the bin convention:   Tag::Bin (0 underflow, 1..N bins [e_i, e_i+1), N+1 overflow incl. NaN)
//   - the tag text format:  FormatTag / ParseTag ("070401", two digits per entry of tags, in config order)
//   - the CSV database:     CsvHeader ("file,entry,evtag,evtag_<name>...")
//   - comparing tags:       TagDistance (Euclidean, in bin units)
// and the encoder and EventTagViz.cpp read the input files the same way:
//   - ReadFileList, FindTree, TreeBranchName, ReadField, ResolveFields, AttachHeaders
#ifndef EVENTTAGGER_EVENTTAGCOMMON_HPP  // include guard, not #pragma once: ROOT macros may reach this file by two paths
#define EVENTTAGGER_EVENTTAGCOMMON_HPP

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

#include <yaml-cpp/yaml.h>

// ---------------------------------------------------------------- config

struct Tag {
  std::string name, branch, field;
  std::vector<double> edges;// N+1 edges -> N bins [e_i, e_i+1). change to type ULong64_t
  AnalysisTree::Types type{AnalysisTree::Types::kFloat};
  int field_id{0};   // id inside the input branch
  int out_field_id{0};// id inside EventTag

  int Bin(double x) const {// ROOT convention: 0 underflow, 1..N, N+1 overflow (NaN -> overflow)
    return int(std::upper_bound(edges.begin(), edges.end(), x) - edges.begin());
  }
};

struct Config {
  std::string tree;// input.tree, required by FindTree
  std::string csv{"evtag.db.csv"};
  std::string filelist;  // input.filelist, overridden by -f
  std::string output_dir;// output.dir, overridden by -o
  std::vector<Tag> tags;
};

// value of an optional key, `def` if the key (or the parent node) is missing; a wrong type throws
template <class T>
T YamlGet(const YAML::Node& n, const char* key, T def) {
  return n && n[key] ? n[key].as<T>() : def;
}

// tag text format (see FormatTag / ParseTag): two decimal digits per tag element
constexpr int kTagDigits = 2;   // digits per tag element
constexpr int kMaxTagBin = 99;  // largest index that fits in kTagDigits digits

inline Config ReadConfig(const std::string& path) {
  try {
    const YAML::Node t = YAML::LoadFile(path);
    Config c;
    const YAML::Node in = t["input"], out = t["output"];
    c.tree = YamlGet<std::string>(in, "tree", "");
    c.filelist = YamlGet<std::string>(in, "filelist", "");
    c.output_dir = YamlGet<std::string>(out, "dir", "");
    c.csv = YamlGet<std::string>(out, "csv", c.csv);

    const YAML::Node tags = t["tags"];
    if (!tags || !tags.IsSequence() || tags.size() == 0) throw std::runtime_error("no 'tags' list");
    if (tags.size() >= 10) throw std::runtime_error("no more than 9 tags are supported");

    for (const auto& tb : tags) {
      Tag tag;
      tag.branch = YamlGet<std::string>(tb, "branch", "");
      tag.field = YamlGet<std::string>(tb, "field", "");
      tag.name = YamlGet<std::string>(tb, "name", tag.field);
      if (tag.branch.empty() || tag.field.empty()) throw std::runtime_error("every entry in 'tags' needs branch and field");

      if (tb["edges"]) {
        tag.edges = tb["edges"].as<std::vector<double>>();
      } else if (tb["range"]) {
        const auto r = tb["range"].as<std::vector<double>>();
        const double w = YamlGet<double>(tb, "width", 0.);
        if (r.size() != 2 || w <= 0 || r[1] <= r[0])
          throw std::runtime_error("tag '" + tag.name + "' needs range: [lo, hi] with hi > lo and width > 0");
        const int n = int(std::lround((r[1] - r[0]) / w));
        for (int i = 0; i <= n; ++i) tag.edges.push_back(r[0] + i * w);
      }
      if (tag.edges.size() < 2 || !std::is_sorted(tag.edges.begin(), tag.edges.end()))
        throw std::runtime_error("tag '" + tag.name + "' needs sorted edges or range + width");
      if (int(tag.edges.size()) - 1 > kMaxTagBin - 1)// bins 1..N plus overflow N+1 must fit in 2 digits
        throw std::runtime_error("tag '" + tag.name + "' has " + std::to_string(tag.edges.size() - 1) +
                                 " bins; at most " + std::to_string(kMaxTagBin - 1) + " fit in a 2-digit tag");
      c.tags.push_back(std::move(tag));
    }
    return c;
  } catch (const YAML::Exception& e) {// syntax errors, wrong value types; message has line:column
    throw std::runtime_error("config " + path + ": " + e.what());
  } catch (const std::runtime_error& e) {
    throw std::runtime_error("config " + path + ": " + e.what());
  }
}

// ---------------------------------------------------------------- input (AnalysisTree files)
// Used by the encoder and EventTagViz: read the tag fields event by event.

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

// the tree named by input.tree; never returns nullptr
inline TTree* FindTree(TFile& f, const std::string& name) {
  if (name.empty()) throw std::runtime_error("config: input.tree is required");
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
// A tag is written as two decimal digits per entry of tags, in config order, zero-padded:
// {7, 4, 1} -> "070401", {12, 0, 3} -> "120003". So every bin index must be in 0..99
// (ReadConfig enforces this: at most kMaxTagBin - 1 bins per tag, overflow = N+1 <= 99).

// {7, 4, 1} -> "070401" (the evtag column of the encoder's CSV database)
inline std::string FormatTag(const std::vector<int>& bins) {
  std::string s;
  s.reserve(bins.size() * kTagDigits);
  for (const int b : bins) {
    if (b < 0 || b > kMaxTagBin)
      throw std::out_of_range("FormatTag: bin index " + std::to_string(b) + " does not fit in " +
                              std::to_string(kTagDigits) + " digits");
    s += char('0' + b / 10);
    s += char('0' + b % 10);
  }
  return s;
}

// "070401" -> {7, 4, 1}; surrounding whitespace is ignored, anything else must be digits,
// an even number of them
inline std::vector<int> ParseTag(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) throw std::runtime_error("empty tag");
  const std::string s = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
  for (const char ch : s)
    if (ch < '0' || ch > '9') throw std::runtime_error("tag '" + text + "': only digits allowed (format XXYYZZ...)");
  if (s.size() % kTagDigits != 0)
    throw std::runtime_error("tag '" + text + "': length " + std::to_string(s.size()) + " is not a multiple of " +
                             std::to_string(kTagDigits) + " (format XXYYZZ...)");
  std::vector<int> bins;
  for (std::size_t i = 0; i < s.size(); i += kTagDigits) bins.push_back((s[i] - '0') * 10 + (s[i + 1] - '0'));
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

#endif  // EVENTTAGGER_EVENTTAGCOMMON_HPP
