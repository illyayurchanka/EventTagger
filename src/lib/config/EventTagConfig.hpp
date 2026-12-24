/*
 * The YAML config: input tree and file list, output dir, and the list of TagAxis entries
 * (name, event-header branch and field, bin edges given as edges, range + width or range + n_bins, and norm,
 * the number the filter divides the axis's bin differences by; it never affects bins or tags).
 * ReadConfig parses and validates the file into a Config; TagAxis::Bin maps a value to its bin
 * (0 underflow, 1..N, N+1 overflow or NaN). Every later step (input/, codec/, format/, output/) takes a Config.
 */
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
  double norm{1.};
  AnalysisTree::Types type{AnalysisTree::Types::kFloat};
  int field_id{0};

  int Bin(double x) const { return static_cast<int>(std::upper_bound(edges.begin(), edges.end(), x) - edges.begin()); }
};

struct Config {
  std::string tree;
  std::string filelist;
  std::string output_dir;
  std::vector<TagAxis> axes;
};

Config ReadConfig(const std::string& path);

std::string Show(double v);

#endif
