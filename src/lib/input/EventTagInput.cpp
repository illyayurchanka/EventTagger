#include "input/EventTagInput.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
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

TTree* FindTree(TFile& f, const std::string& name) {
  if (name.empty()) throw std::runtime_error("config: input.tree is required");
  auto* tree = f.Get<TTree>(name.c_str());
  if (!tree) throw std::runtime_error("tree '" + name + "' not found in " + f.GetName());
  return tree;
}

std::string TreeBranchName(TTree& t, const std::string& b) {
  if (t.GetBranch((b + ".").c_str())) return b + ".";
  if (t.GetBranch(b.c_str())) return b;
  throw std::runtime_error("branch " + b + " not in tree");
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
    std::ostringstream msg;
    msg << "tag '" << axis.name << "': " << axis.branch << "." << axis.field << (integer ? " is an integer" : " is a bool")
        << " field, so its edges must be whole numbers; edge " << e << " bins the same as " << std::ceil(e);
    throw std::runtime_error(msg.str());
  }
}
}

void ResolveFields(Config& cfg, const AnalysisTree::Configuration& conf) {
  const auto& branches = conf.GetBranchConfigs();
  for (auto& axis : cfg.axes) {
    if (std::none_of(branches.begin(), branches.end(), [&](const auto& b) { return b.second.GetName() == axis.branch; }))
      throw std::runtime_error("tag '" + axis.name + "': no branch " + axis.branch + " in the file");
    const auto& bc = conf.GetBranchConfig(axis.branch);
    if (bc.GetType() != AnalysisTree::DetType::kEventHeader)
      throw std::runtime_error("tag '" + axis.name + "': branch " + axis.branch + " is not an event header");
    if (!bc.HasField(axis.field)) throw std::runtime_error("tag '" + axis.name + "': no field " + axis.field + " in " + axis.branch);
    axis.type = bc.GetFieldType(axis.field);
    axis.field_id = bc.GetFieldId(axis.field);
    CheckWholeEdges(axis);
  }
}

TreeHeaders::TreeHeaders(TTree& tree, const Config& cfg) : tree_(tree) {
  std::array<const std::string*, kMaxAxes> branches{};
  tree.SetBranchStatus("*", false);
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
    const std::string& branch = cfg.axes[k].branch;
    std::size_t slot = 0;
    while (slot < n_owned_ && *branches[slot] != branch) ++slot;
    if (slot == n_owned_) {
      const std::string bname = TreeBranchName(tree, branch);
      tree.SetBranchStatus((bname + "*").c_str(), true);
      if (bname.back() != '.') {
        auto enable = [&](auto& self, TBranch* b) -> void {
          for (auto* o : *b->GetListOfBranches()) {
            auto* sub = static_cast<TBranch*>(o);
            tree.SetBranchStatus(sub->GetName(), true);
            self(self, sub);
          }
        };
        enable(enable, tree.GetBranch(bname.c_str()));
      }
      branches[slot] = &branch;
      owned_[slot] = new AnalysisTree::EventHeader;
      ++n_owned_;
      tree.SetBranchAddress(bname.c_str(), &owned_[slot]);
    }
    by_axis_[k] = owned_[slot];
  }
}

TreeHeaders::~TreeHeaders() {
  tree_.ResetBranchAddresses();
  for (std::size_t i = 0; i < n_owned_; ++i) delete owned_[i];
}
