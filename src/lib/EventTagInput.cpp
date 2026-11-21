// EventTagInput.cpp — see EventTagInput.hpp
#include "EventTagInput.hpp"

#include <fstream>
#include <stdexcept>

#include <TBranch.h>

std::vector<std::string> ReadFileList(const std::string& path) {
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

double ReadField(const AnalysisTree::EventHeader& h, const Tag& tag) {
  using AnalysisTree::Types;
  switch (tag.type) {
    case Types::kFloat: return h.GetField<float>(tag.field_id);
    case Types::kDouble: return h.GetField<double>(tag.field_id);
    case Types::kInteger: return h.GetField<int>(tag.field_id);
    case Types::kBool: return h.GetField<bool>(tag.field_id);
    default: throw std::runtime_error("unsupported field type");
  }
}

void ResolveFields(Config& cfg, const AnalysisTree::Configuration& conf) {
  for (auto& tag : cfg.tags) {
    const auto& bc = conf.GetBranchConfig(tag.branch);
    if (bc.GetType() != AnalysisTree::DetType::kEventHeader)
      throw std::runtime_error("tag '" + tag.name + "': branch " + tag.branch + " is not an event header");
    if (!bc.HasField(tag.field)) throw std::runtime_error("tag '" + tag.name + "': no field " + tag.field + " in " + tag.branch);
    tag.type = bc.GetFieldType(tag.field);
    tag.field_id = bc.GetFieldId(tag.field);
  }
}

void AttachHeaders(TTree& tree, const Config& cfg, std::map<std::string, AnalysisTree::EventHeader*>& headers) {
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
