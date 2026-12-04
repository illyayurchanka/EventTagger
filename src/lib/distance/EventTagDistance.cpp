#include "distance/EventTagDistance.hpp"

#include <cmath>
#include <filesystem>
#include <stdexcept>

#include <TDirectory.h>

#include "output/EventTagOutput.hpp"
#include "tag/EventTagLayout.hpp"

namespace fs = std::filesystem;

int TagDistance2(ULong64_t a, ULong64_t b) {
  int sum = 0;
  for (; a != 0 || b != 0; a /= kAxisBase, b /= kAxisBase) {
    const int d = static_cast<int>(a % kAxisBase) - static_cast<int>(b % kAxisBase);
    sum += d * d;
  }
  return sum;
}

bool WithinDistance(ULong64_t tag, ULong64_t center, double max_distance) {
  return TagDistance2(tag, center) <= max_distance * max_distance;
}

void CheckDistance(double max_distance) {
  if (!std::isfinite(max_distance) || max_distance < 0)
    throw std::runtime_error("distance " + std::to_string(max_distance) + ": must be a number >= 0");
}

std::vector<NearEvent> NearEvents(const std::string& tag_file, const std::string& tree_name, ULong64_t center,
                                  double max_distance) {
  std::unique_ptr<TFile> file(TFile::Open(tag_file.c_str(), "READ"));
  if (!file || file->IsZombie()) throw std::runtime_error("cannot open " + tag_file);
  auto* tree = file->Get<TTree>(tree_name.c_str());
  if (!tree) throw std::runtime_error("no tree '" + tree_name + "' in " + tag_file);
  ULong64_t tag = 0;
  if (tree->SetBranchAddress(kTagBranch, &tag) < 0)
    throw std::runtime_error("no branch '" + std::string(kTagBranch) + "' in " + tag_file);

  std::vector<NearEvent> near;
  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    if (tree->GetEntry(i) <= 0) throw std::runtime_error("cannot read entry " + std::to_string(i) + " of " + tag_file);
    if (WithinDistance(tag, center, max_distance)) near.push_back({i, tag, TagDistance2(tag, center)});
  }
  tree->ResetBranchAddresses();
  return near;
}

std::string MaskFilePath(const std::string& out_dir, const std::string& in_path) {
  return (fs::path(out_dir) / ("evmask." + fs::path(in_path).filename().string())).string();
}

MaskFileWriter::~MaskFileWriter() { Discard(); }

void MaskFileWriter::Open(const std::string& path, const std::string& tree_name) {
  Discard();
  TDirectory::TContext keep_dir;
  file_.reset(TFile::Open(path.c_str(), "RECREATE"));
  if (!file_ || file_->IsZombie()) {
    file_.reset();
    throw std::runtime_error("cannot create " + path);
  }
  file_->cd();
  tree_ = new TTree(tree_name.c_str(), "event masks");
  tree_->Branch(kMaskBranch, &near_, "evmask/O");
  path_ = path;
}

void MaskFileWriter::Fill(bool near) {
  if (!tree_) throw std::runtime_error("cannot write mask: no mask file is open");
  near_ = near;
  if (tree_->Fill() < 0) throw std::runtime_error("cannot write to " + path_);
}

void MaskFileWriter::Close() {
  if (!file_) return;
  TDirectory::TContext keep_dir;
  file_->cd();
  tree_->Write("", TObject::kOverwrite);
  file_->Close();
  file_.reset();
  tree_ = nullptr;
}

void MaskFileWriter::Discard() {
  if (!file_) return;
  file_->Close();
  file_.reset();
  tree_ = nullptr;
  fs::remove(path_);
}
