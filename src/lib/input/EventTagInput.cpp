#include "input/EventTagInput.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <stdexcept>

#include <TBranch.h>

std::vector<std::string> ReadFileList(const std::string& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open file list " + path);
  std::vector<std::string> files;
  for (std::string line; std::getline(in, line);) {
    if (auto h = line.find('#'); h != std::string::npos) line.erase(h);
    line.erase(0, line.find_first_not_of(" \t"));
    line.erase(line.find_last_not_of(" \t\r") + 1);
    if (!line.empty()) files.push_back(line);
  }
  return files;
}

double ReadField(const AnalysisTree::EventHeader& h, const TagAxis& axis) {
  using AnalysisTree::Types;
  switch (axis.type) {
    case Types::kFloat: return h.GetField<float>(axis.field_id);
    case Types::kDouble: return h.GetField<double>(axis.field_id);
    case Types::kInteger: return h.GetField<int>(axis.field_id);
    case Types::kBool: return h.GetField<bool>(axis.field_id);
    default: throw std::runtime_error("unsupported field type");
  }
}

std::array<double, kMaxAxes> ReadValues(const AxisHeaders& headers, const Config& cfg) {
  std::array<double, kMaxAxes> values{};
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) values[k] = ReadField(*headers[k], cfg.axes[k]);
  return values;
}

namespace {
void CheckWholeEdges(const TagAxis& axis) {
  const bool integer = axis.type == AnalysisTree::Types::kInteger;
  if (!integer && axis.type != AnalysisTree::Types::kBool) return;
  for (const double e : axis.edges) {
    if (e == std::ceil(e)) continue;
    throw std::runtime_error("tag '" + axis.name + "'.edges: " + axis.branch + "." + axis.field +
                             (integer ? " is an integer" : " is a bool") + " field, so its edges must be whole numbers; edge " +
                             Show(e) + " bins the same as " + Show(std::ceil(e)));
  }
}

TBranch& FindBranch(TTree& t, const std::string& b) {
  if (auto* dotted = t.GetBranch((b + ".").c_str())) return *dotted;
  if (auto* plain = t.GetBranch(b.c_str())) return *plain;
  throw std::runtime_error("branch " + b + " not in tree");
}

void Enable(TBranch& branch) {
  branch.SetStatus(true);
  for (auto* sub : *branch.GetListOfBranches()) Enable(*static_cast<TBranch*>(sub));
}
}

void ResolveFields(Config& cfg, const AnalysisTree::Configuration& conf) {
  const auto& branches = conf.GetBranchConfigs();
  for (auto& axis : cfg.axes) {
    const auto it = std::find_if(branches.begin(), branches.end(), [&](const auto& b) { return b.second.GetName() == axis.branch; });
    if (it == branches.end()) throw std::runtime_error("tag '" + axis.name + "'.branch: no branch " + axis.branch + " in the file");
    const auto& bc = it->second;
    if (bc.GetType() != AnalysisTree::DetType::kEventHeader)
      throw std::runtime_error("tag '" + axis.name + "'.branch: " + axis.branch + " is not an event header");
    if (!bc.HasField(axis.field))
      throw std::runtime_error("tag '" + axis.name + "'.field: no field " + axis.field + " in " + axis.branch);
    axis.type = bc.GetFieldType(axis.field);
    axis.field_id = bc.GetFieldId(axis.field);
    CheckWholeEdges(axis);
  }
}

InputFile::InputFile(const std::string& path, Config cfg) : file_(path.c_str(), "READ"), cfg_(std::move(cfg)) {
  if (file_.IsZombie()) throw std::runtime_error("cannot open " + path);
  const std::unique_ptr<AnalysisTree::Configuration> conf(file_.Get<AnalysisTree::Configuration>("Configuration"));
  if (!conf) throw std::runtime_error("no Configuration in " + path);
  tree_ = file_.Get<TTree>(cfg_.tree.c_str());
  if (!tree_) throw std::runtime_error("tree '" + cfg_.tree + "' not found in " + path);
  ResolveFields(cfg_, *conf);

  tree_->SetBranchStatus("*", false);
  for (std::size_t k = 0; k < cfg_.axes.size(); ++k) {
    auto [it, added] = headers_.try_emplace(cfg_.axes[k].branch);
    by_axis_[k] = &it->second;
    if (!added) continue;
    TBranch& branch = FindBranch(*tree_, it->first);
    Enable(branch);
    tree_->SetBranchAddress(branch.GetName(), &by_axis_[k]);
  }
}
