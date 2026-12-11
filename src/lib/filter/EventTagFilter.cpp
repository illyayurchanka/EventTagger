#include "filter/EventTagFilter.hpp"

#include <cmath>
#include <memory>
#include <stdexcept>

#include <TFile.h>
#include <TTree.h>

#include "config/EventTagConfig.hpp"
#include "format/EventTagFormat.hpp"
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

TagFilter::TagFilter(const std::string& center, double max_distance)
    : center_text_(center),
      center_(ParseTag(center)),
      max_distance_(max_distance),
      first_tag_with_more_axes_(Pow10(static_cast<int>(center.size()))) {
  CheckDistance(max_distance);
}

bool TagFilter::Pass(ULong64_t tag) const {
  if (tag >= first_tag_with_more_axes_)
    throw std::runtime_error("tag " + std::to_string(tag) + " has more axes than the center '" + center_text_ + "'");
  return WithinDistance(tag, center_, max_distance_);
}
