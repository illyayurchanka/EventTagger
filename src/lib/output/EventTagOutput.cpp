#include "output/EventTagOutput.hpp"

#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>

#include <TDirectory.h>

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

TagFileWriter::~TagFileWriter() {
  if (!file_) return;
  const std::string path = path_;
  TDirectory::TContext keep_dir;
  file_->Close();
  file_.reset();
  tree_ = nullptr;
  std::error_code ec;
  fs::remove(path, ec);
}

void TagFileWriter::Open(const std::string& path) {
  Close();
  TDirectory::TContext keep_dir;
  file_.reset(TFile::Open(path.c_str(), "RECREATE"));
  if (!file_ || file_->IsZombie()) {
    file_.reset();
    throw std::runtime_error("cannot create " + path);
  }
  file_->cd();
  tree_ = new TTree(kTagTree, "event tags");
  tree_->Branch(kTagBranch, &tag_, "evtag/l");
  path_ = path;
}

void TagFileWriter::Fill(ULong64_t tag) {
  if (!tree_) throw std::runtime_error("cannot write tag: no tag file is open");
  tag_ = tag;
  if (tree_->Fill() < 0) throw std::runtime_error("cannot write to " + path_);
}

void TagFileWriter::Close() {
  if (!file_) return;
  TDirectory::TContext keep_dir;
  file_->cd();
  tree_->Write("", TObject::kOverwrite);
  file_->Close();
  file_.reset();
  tree_ = nullptr;
}

EncodeResult EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir) {
  TFile in(in_path.c_str(), "READ");
  if (in.IsZombie()) throw std::runtime_error("cannot open " + in_path);
  auto* in_conf = in.Get<AnalysisTree::Configuration>("Configuration");
  if (!in_conf) throw std::runtime_error("no Configuration in " + in_path);
  TTree* tree = FindTree(in, cfg.tree);

  Config resolved = cfg;
  ResolveFields(resolved, *in_conf);
  const TreeHeaders headers(*tree, resolved);
  const AxisHeaders& h = headers.ByAxis();

  TagFileWriter out;
  out.Open(TagFilePath(out_dir, in_path));
  AxisCoverage coverage;
  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    if (tree->GetEntry(i) <= 0) throw std::runtime_error("cannot read entry " + std::to_string(i) + " of " + in_path);
    const auto values = ReadValues(h, resolved);
    coverage.Add(resolved, values);
    out.Fill(Encode(resolved, values));
  }
  const std::string path = out.Path();
  out.Close();
  try {
    coverage.Check(resolved);
  } catch (const std::exception& e) {
    fs::remove(path);
    throw std::runtime_error(in_path + ": " + e.what());
  }
  return {n, path};
}
