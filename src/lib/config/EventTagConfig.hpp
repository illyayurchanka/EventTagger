#ifndef EVENTTAGGER_EVENTTAGCONFIG_HPP
#define EVENTTAGGER_EVENTTAGCONFIG_HPP

#include <algorithm>
#include <string>
#include <vector>

#include <AnalysisTree/Constants.hpp>

constexpr int kDigitsPerAxis = 2;
constexpr int kMaxBin = 99;
constexpr int kMaxAxes = 9;

struct TagAxis {
  std::string name, branch, field;
  std::vector<double> edges;
  AnalysisTree::Types type{AnalysisTree::Types::kFloat};
  int field_id{0};

  int Bin(double x) const {
    return int(std::upper_bound(edges.begin(), edges.end(), x) - edges.begin());
  }
};

struct Config {
  std::string tree;
  std::string filelist;
  std::string output_dir;
  std::vector<TagAxis> axes;
};

Config ReadConfig(const std::string& path);

#endif
