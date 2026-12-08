#include "distance/EventTagDistance.hpp"

#include <cmath>
#include <filesystem>
#include <memory>
#include <stdexcept>

#include <TFile.h>
#include <TTree.h>

#include "config/EventTagConfig.hpp"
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
    throw std::runtime_error("distance " + Show(max_distance) + ": must be a number >= 0");
}

std::vector<NearEvent> NearEvents(const std::string& tag_file, ULong64_t center, double max_distance) {
  std::unique_ptr<TFile> file(TFile::Open(tag_file.c_str(), "READ"));
  if (!file || file->IsZombie()) throw std::runtime_error("cannot open " + tag_file);
  auto* tree = file->Get<TTree>(kTagTree);
  if (!tree) throw std::runtime_error("no tree '" + std::string(kTagTree) + "' in " + tag_file);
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
  return (fs::path(out_dir) / (RunName(in_path) + ".evmask.root")).string();
}

