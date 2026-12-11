/*
 * Reading the per-event values from AnalysisTree files: ReadFileList reads the file list, FindTree
 * opens the tree, ResolveFields looks up each TagAxis's field type and id in the file's Configuration,
 * TreeHeaders connects one EventHeader per needed branch, and ReadValues returns the current event's
 * values, one per axis. These values go to Encode in codec/; output/ and the task use this folder.
 */
#ifndef EVENTTAGGER_EVENTTAGINPUT_HPP
#define EVENTTAGGER_EVENTTAGINPUT_HPP

#include <array>
#include <cstddef>
#include <map>
#include <memory>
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
  struct Slot {
    std::unique_ptr<AnalysisTree::EventHeader> header;
    AnalysisTree::EventHeader* address{nullptr};
  };

  TTree& tree_;
  std::map<std::string, Slot> slots_;
  AxisHeaders by_axis_{};
};

#endif
