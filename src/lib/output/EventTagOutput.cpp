#include "output/EventTagOutput.hpp"

#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>

#include <AnalysisTree/Configuration.hpp>

#include "codec/EventTagCodec.hpp"
#include "input/EventTagInput.hpp"

namespace fs = std::filesystem;

std::string TagFilePath(const std::string& out_dir, const std::string& in_path) {
  return (fs::path(out_dir) / ("evtag." + fs::path(in_path).filename().string())).string();
}

void CheckTagFilePaths(const std::string& out_dir, const std::vector<std::string>& in_paths) {
  std::map<std::string, std::string> owner;
  for (const auto& in : in_paths) {
    const std::string out = TagFilePath(out_dir, in);
    const auto [it, added] = owner.emplace(out, in);
    if (!added) throw std::runtime_error("inputs " + it->second + " and " + in + " would both write " + out);
  }
}

void TagFileEncoder::Open(const Config& cfg, const std::string& path) {
  cfg_ = &cfg;
  coverage_.Reset();
  writer_.Open(path);
}

ULong64_t TagFileEncoder::Add(const AxisHeaders& headers) {
  const auto values = ReadValues(headers, *cfg_);
  coverage_.Add(*cfg_, values);
  const ULong64_t tag = Encode(*cfg_, values);
  writer_.Fill(tag);
  return tag;
}

void TagFileEncoder::Finish() {
  coverage_.Check(*cfg_);
  writer_.Close();
}

void TagFileEncoder::Discard() { writer_.Discard(); }

EncodeResult EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir) {
  TFile in(in_path.c_str(), "READ");
  if (in.IsZombie()) throw std::runtime_error("cannot open " + in_path);
  auto* in_conf = in.Get<AnalysisTree::Configuration>("Configuration");
  if (!in_conf) throw std::runtime_error("no Configuration in " + in_path);
  TTree* tree = FindTree(in, cfg.tree);

  Config resolved = cfg;
  ResolveFields(resolved, *in_conf);
  const TreeHeaders headers(*tree, resolved);

  TagFileEncoder out;
  out.Open(resolved, TagFilePath(out_dir, in_path));
  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    if (tree->GetEntry(i) <= 0) throw std::runtime_error("cannot read entry " + std::to_string(i) + " of " + in_path);
    out.Add(headers.ByAxis());
  }
  const std::string path = out.Path();
  try {
    out.Finish();
  } catch (const std::exception& e) {
    out.Discard();
    throw std::runtime_error(in_path + ": " + e.what());
  }
  return {n, path};
}
