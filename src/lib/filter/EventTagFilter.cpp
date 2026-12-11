#include "filter/EventTagFilter.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "config/EventTagConfig.hpp"
#include "format/EventTagFormat.hpp"
#include "output/EventTagOutput.hpp"

namespace {
constexpr int kMaxDistance2 = kMaxAxes * static_cast<int>((kAxisBase - 1) * (kAxisBase - 1));

int SquaredLimit(double max_distance) {
  if (!std::isfinite(max_distance) || max_distance < 0)
    throw std::runtime_error("distance " + Show(max_distance) + ": must be a number >= 0");
  return static_cast<int>(std::min(std::floor(max_distance * max_distance), static_cast<double>(kMaxDistance2)));
}

std::size_t CheckAxes(std::size_t n_axes) {
  if (n_axes == 0 || n_axes > static_cast<std::size_t>(kMaxAxes))
    throw std::runtime_error("TagFilter: " + std::to_string(n_axes) + " axes, needs 1 to " + std::to_string(kMaxAxes));
  return n_axes;
}
}

TagFilter::TagFilter(const std::string& center, double max_distance)
    : TagFilter(ParseTag(center), center.size() / kDigitsPerAxis, max_distance) {}

TagFilter::TagFilter(ULong64_t center, std::size_t n_axes, double max_distance)
    : center_(center),
      n_axes_(CheckAxes(n_axes)),
      center_bins_(Bins(center, n_axes)),
      max_distance2_(SquaredLimit(max_distance)),
      first_tag_with_more_axes_(Pow10(static_cast<int>(n_axes) * kDigitsPerAxis)) {}

int TagFilter::Distance2(ULong64_t tag) const {
  if (tag >= first_tag_with_more_axes_) {
    std::string center = std::to_string(center_);
    center.insert(0, n_axes_ * kDigitsPerAxis - center.size(), '0');
    throw std::runtime_error("tag " + std::to_string(tag) + " has more axes than the center '" + center + "'");
  }
  int sum = 0;
  for (std::size_t k = n_axes_; k-- > 0; tag /= kAxisBase) {
    const int d = static_cast<int>(tag % kAxisBase) - center_bins_[k];
    sum += d * d;
  }
  return sum;
}

bool TagFilter::Pass(ULong64_t tag) const { return Distance2(tag) <= max_distance2_; }

NearEvents::NearEvents(const std::string& tag_file, const TagFilter& filter)
    : tag_file_(tag_file), filter_(filter), file_(TFile::Open(tag_file.c_str(), "READ")) {
  if (!file_ || file_->IsZombie()) throw std::runtime_error("cannot open " + tag_file);
  tree_ = file_->Get<TTree>(kTagTree);
  if (!tree_) throw std::runtime_error("no tree '" + std::string(kTagTree) + "' in " + tag_file);
  if (tree_->SetBranchAddress(kTagBranch, &tag_) < 0)
    throw std::runtime_error("no branch '" + std::string(kTagBranch) + "' in " + tag_file);
  entries_ = tree_->GetEntries();
}

bool NearEvents::Next(NearEvent& event) {
  for (; entry_ < entries_; ++entry_) {
    if (tree_->GetEntry(entry_) <= 0)
      throw std::runtime_error("cannot read entry " + std::to_string(entry_) + " of " + tag_file_);
    const int distance2 = filter_.Distance2(tag_);
    if (distance2 <= filter_.MaxDistance2()) {
      event = {entry_++, tag_, distance2};
      return true;
    }
  }
  return false;
}
