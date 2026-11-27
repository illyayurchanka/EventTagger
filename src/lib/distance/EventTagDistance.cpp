#include "distance/EventTagDistance.hpp"

#include <memory>
#include <stdexcept>

#include <TFile.h>
#include <TTree.h>

#include "output/EventTagOutput.hpp"
#include "tag/EventTagLayout.hpp"

int TagDistance2(ULong64_t a, ULong64_t b) {
  int sum = 0;
  for (; a != 0 || b != 0; a /= kAxisBase, b /= kAxisBase) {
    const int d = static_cast<int>(a % kAxisBase) - static_cast<int>(b % kAxisBase);
    sum += d * d;
  }
  return sum;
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

  const double max_distance2 = max_distance * max_distance;
  std::vector<NearEvent> near;
  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    if (tree->GetEntry(i) <= 0) throw std::runtime_error("cannot read entry " + std::to_string(i) + " of " + tag_file);
    const int d2 = TagDistance2(tag, center);
    if (d2 <= max_distance2) near.push_back({i, tag, d2});
  }
  tree->ResetBranchAddresses();
  return near;
}
