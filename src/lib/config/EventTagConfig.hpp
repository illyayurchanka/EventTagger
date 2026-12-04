#ifndef EVENTTAGGER_EVENTTAGCONFIG_HPP
#define EVENTTAGGER_EVENTTAGCONFIG_HPP

#include <algorithm>
#include <string>
#include <vector>

#include <AnalysisTree/Constants.hpp>
#include "tag/EventTagLayout.hpp"

constexpr int kMaxBin = static_cast<int>(kAxisBase) - 1;

struct TagAxis {
  std::string name, branch, field;
  std::vector<double> edges;
  AnalysisTree::Types type{AnalysisTree::Types::kFloat};
  int field_id{0};

  int Bin(double x) const {
    const auto in_float = [](double a, double b) { return static_cast<float>(a) < static_cast<float>(b); };
    const auto it = type == AnalysisTree::Types::kFloat ? std::upper_bound(edges.begin(), edges.end(), x, in_float)
                                                        : std::upper_bound(edges.begin(), edges.end(), x);
    return static_cast<int>(it - edges.begin());
  }
};

struct Config {
  std::string tree;
  std::string filelist;
  std::string output_dir;
  std::vector<TagAxis> axes;
};

Config ReadConfig(const std::string& path);

std::string Show(double v, bool fixed = false);

#endif
