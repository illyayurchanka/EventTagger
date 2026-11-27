#include "distance/EventTagDistance.hpp"

#include <cmath>
#include <memory>
#include <stdexcept>

#include <TFile.h>
#include <TTree.h>

#include "output/EventTagOutput.hpp"
#include "tag/EventTagLayout.hpp"

double TagDistance(ULong64_t a, ULong64_t b) {
  double sum = 0.;
  for (; a != 0 || b != 0; a /= kAxisBase, b /= kAxisBase) {
    const double d = static_cast<double>(a % kAxisBase) - static_cast<double>(b % kAxisBase);
    sum += d * d;
  }
  return std::sqrt(sum);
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
    const double d = TagDistance(tag, center);
    if (d <= max_distance) near.push_back({i, tag, d});
  }
  tree->ResetBranchAddresses();
  return near;
}
