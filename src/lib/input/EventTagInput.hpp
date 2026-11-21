#ifndef EVENTTAGGER_EVENTTAGINPUT_HPP
#define EVENTTAGGER_EVENTTAGINPUT_HPP

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "config/EventTagConfig.hpp"

using AxisHeaders = std::array<const AnalysisTree::EventHeader*, kMaxAxes>;

std::vector<std::string> ReadFileList(const std::string& path);

TTree* FindTree(TFile& f, const std::string& name);

std::string TreeBranchName(TTree& t, const std::string& b);

double ReadField(const AnalysisTree::EventHeader& h, const TagAxis& axis);

std::array<double, kMaxAxes> ReadValues(const AxisHeaders& headers, const Config& cfg);

void ResolveFields(Config& cfg, const AnalysisTree::Configuration& conf);

class TreeHeaders {
 public:
  TreeHeaders(TTree& tree, const Config& cfg);
  ~TreeHeaders();
  TreeHeaders(const TreeHeaders&) = delete;
  TreeHeaders& operator=(const TreeHeaders&) = delete;

  const AxisHeaders& ByAxis() const { return by_axis_; }

 private:
  TTree& tree_;
  std::array<AnalysisTree::EventHeader*, kMaxAxes> owned_{};
  std::size_t n_owned_{0};
  AxisHeaders by_axis_{};
};

#endif
