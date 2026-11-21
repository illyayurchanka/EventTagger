// EventTagConfig.hpp — the YAML config and the bin convention shared by every EventTagger tool.
//   Tag         one entry of tags: (branch.field + bin edges); Tag::Bin maps a value to its index
//   Config      the whole file: input.tree, input.filelist, output.dir, tags
//   ReadConfig  parses the file (yaml-cpp); every error names the file
// Bin convention (ROOT): 0 underflow, 1..N bins [e_i, e_i+1), N+1 overflow incl. NaN.
#ifndef EVENTTAGGER_EVENTTAGCONFIG_HPP  // include guard, not #pragma once: ROOT macros may reach this file by two paths
#define EVENTTAGGER_EVENTTAGCONFIG_HPP

#include <algorithm>
#include <string>
#include <vector>

#include <AnalysisTree/Constants.hpp>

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
  std::string filelist;  // input.filelist, overridden by -f
  std::string output_dir;// output.dir, overridden by -o
  std::vector<Tag> tags;
};

// tag text format (see FormatTag / ParseTag): two decimal digits per tag element
constexpr int kTagDigits = 2;   // digits per tag element
constexpr int kMaxTagBin = 99;  // largest index that fits in kTagDigits digits

// reads and checks the YAML config; throws std::runtime_error("config <path>: ...")
Config ReadConfig(const std::string& path);

#endif  // EVENTTAGGER_EVENTTAGCONFIG_HPP
