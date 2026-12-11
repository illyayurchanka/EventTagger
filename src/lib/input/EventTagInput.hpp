/*
 * Reading the per-event values from AnalysisTree files: ReadFileList reads the file list, ResolveFields looks
 * up each TagAxis's field type and id in a file's Configuration, InputFile opens one file, resolves the config
 * against it and reads only the EventHeader branches the axes need (one header per branch), and ReadValues
 * returns the current event's values, one per axis. These values go to Encode in codec/; output/, the apps
 * and the task use this folder.
 */
#ifndef EVENTTAGGER_EVENTTAGINPUT_HPP
#define EVENTTAGGER_EVENTTAGINPUT_HPP

#include <array>
#include <map>
#include <string>
#include <vector>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "config/EventTagConfig.hpp"

using AxisHeaders = std::array<AnalysisTree::EventHeader*, kMaxAxes>;

std::vector<std::string> ReadFileList(const std::string& path);

double ReadField(const AnalysisTree::EventHeader& h, const TagAxis& axis);

std::array<double, kMaxAxes> ReadValues(const AxisHeaders& headers, const Config& cfg);

void ResolveFields(Config& cfg, const AnalysisTree::Configuration& conf);

class InputFile {
 public:
  InputFile(const std::string& path, Config cfg);

  TTree& Tree() const { return *tree_; }
  const Config& Resolved() const { return cfg_; }
  const AxisHeaders& Headers() const { return by_axis_; }

 private:
  std::map<std::string, AnalysisTree::EventHeader> headers_;
  AxisHeaders by_axis_{};
  TFile file_;
  Config cfg_;
  TTree* tree_{nullptr};
};

#endif
