#include "filter/EventTagFilter.hpp"

#include <cmath>
#include <cstdlib>
#include <stdexcept>

#include "config/EventTagConfig.hpp"
#include "output/EventTagOutput.hpp"

namespace {
constexpr char kAnyBin[] = "--";

double SquaredLimit(double max_distance) {
  if (!std::isfinite(max_distance) || max_distance < 0)
    throw std::runtime_error("distance " + Show(max_distance) + ": must be a number >= 0");
  return max_distance * max_distance;
}

std::size_t CheckAxes(std::size_t n_axes) {
  if (n_axes == 0 || n_axes > static_cast<std::size_t>(kMaxAxes))
    throw std::runtime_error("TagFilter: " + std::to_string(n_axes) + " axes, needs 1 to " + std::to_string(kMaxAxes));
  return n_axes;
}

bool IsAnyBin(const std::string& center, std::size_t k) {
  return center.compare(k * kDigitsPerAxis, kDigitsPerAxis, kAnyBin) == 0;
}

ULong64_t ParseCenter(const std::string& center) {
  const std::size_t max_digits = kMaxAxes * kDigitsPerAxis;
  if (center.empty() || center.size() % kDigitsPerAxis != 0 || center.size() > max_digits)
    throw std::runtime_error("tag '" + center + "': " + std::to_string(center.size()) + " digits, needs two per axis and " +
                             std::to_string(kDigitsPerAxis) + " to " + std::to_string(max_digits) + " in all");
  ULong64_t tag = 0;
  for (std::size_t k = 0; k < center.size() / kDigitsPerAxis; ++k) {
    if (IsAnyBin(center, k)) {
      tag = AppendBin(tag, 0);
      continue;
    }
    const std::string bin = center.substr(k * kDigitsPerAxis, kDigitsPerAxis);
    for (const char ch : bin)
      if (ch < '0' || ch > '9')
        throw std::runtime_error("tag '" + center + "': only digits allowed (two digits per axis, -- for any bin)");
    tag = AppendBin(tag, std::stoi(bin));
  }
  return tag;
}

std::string PaddedTag(ULong64_t tag, std::size_t n_axes) {
  std::string text = std::to_string(tag);
  const std::size_t digits = n_axes * kDigitsPerAxis;
  if (text.size() < digits) text.insert(0, digits - text.size(), '0');
  return text;
}
}

TagFilter::TagFilter(const std::string& center, double max_distance)
    : TagFilter(center, max_distance, std::vector<double>(center.size() / kDigitsPerAxis, 1.)) {
  own_norm_ = false;
}

TagFilter::TagFilter(const std::string& center, double max_distance, const std::vector<double>& norm)
    : TagFilter(ParseCenter(center), center.size() / kDigitsPerAxis, max_distance, norm) {
  center_text_ = center;
  for (std::size_t k = 0; k < n_axes_; ++k) any_bin_[k] = IsAnyBin(center, k);
}

TagFilter::TagFilter(const std::string& center, const std::vector<int>& widths) : TagFilter(center, 0.) {
  if (widths.size() != n_axes_)
    throw std::runtime_error("TagFilter: " + std::to_string(n_axes_) + " axes, " + std::to_string(widths.size()) +
                             " widths");
  for (std::size_t k = 0; k < n_axes_; ++k) {
    if (widths[k] < 0)
      throw std::runtime_error("TagFilter: width " + std::to_string(widths[k]) + " of axis " + std::to_string(k) +
                               ": must be >= 0");
    widths_[k] = widths[k];
  }
  box_ = true;
  own_norm_ = true;
}

TagFilter::TagFilter(ULong64_t center, std::size_t n_axes, double max_distance)
    : TagFilter(center, n_axes, max_distance, std::vector<double>(CheckAxes(n_axes), 1.)) {
  own_norm_ = false;
}

TagFilter::TagFilter(ULong64_t center, std::size_t n_axes, double max_distance, const std::vector<double>& norm)
    : n_axes_(CheckAxes(n_axes)),
      center_bins_(Bins(center, n_axes)),
      max_distance2_(SquaredLimit(max_distance)),
      first_tag_with_more_axes_(Pow10(static_cast<int>(n_axes) * kDigitsPerAxis)) {
  center_text_ = PaddedTag(center, n_axes_);
  SetNorm(norm);
}

void TagFilter::SetDefaultNorm(const std::vector<double>& norm) {
  if (!own_norm_) SetNorm(norm.empty() ? std::vector<double>(n_axes_, 1.) : norm);
}

void TagFilter::SetNorm(const std::vector<double>& norm) {
  if (norm.size() != n_axes_)
    throw std::runtime_error("TagFilter: " + std::to_string(n_axes_) + " axes, " + std::to_string(norm.size()) +
                             " norms");
  for (std::size_t k = 0; k < n_axes_; ++k) {
    if (!std::isfinite(norm[k]) || norm[k] <= 0)
      throw std::runtime_error("TagFilter: norm " + Show(norm[k]) + " of axis " + std::to_string(k) +
                               ": must be a number > 0");
    norm_[k] = norm[k];
  }
}

void TagFilter::CheckAxesOf(ULong64_t tag) const {
  if (tag >= first_tag_with_more_axes_)
    throw std::runtime_error("tag " + std::to_string(tag) + " has more axes than the center '" + center_text_ + "'");
}

double TagFilter::Distance2(ULong64_t tag) const {
  CheckAxesOf(tag);
  double sum = 0;
  for (std::size_t k = n_axes_; k-- > 0; tag /= kAxisBase) {
    if (any_bin_[k]) continue;
    const double d = (static_cast<int>(tag % kAxisBase) - center_bins_[k]) / norm_[k];
    sum += d * d;
  }
  return sum;
}

bool TagFilter::InBox(ULong64_t tag) const {
  CheckAxesOf(tag);
  for (std::size_t k = n_axes_; k-- > 0; tag /= kAxisBase) {
    if (any_bin_[k]) continue;
    if (std::abs(static_cast<int>(tag % kAxisBase) - center_bins_[k]) > widths_[k]) return false;
  }
  return true;
}

bool TagFilter::Pass(ULong64_t tag) const { return box_ ? InBox(tag) : Distance2(tag) <= max_distance2_; }

NearEvents::NearEvents(const std::string& tag_file, const TagFilter& filter)
    : tag_file_(tag_file), filter_(filter), file_(TFile::Open(tag_file.c_str(), "READ")) {
  if (!file_ || file_->IsZombie()) throw std::runtime_error("cannot open " + tag_file);
  tree_ = file_->Get<TTree>(kTagTree);
  if (!tree_) throw std::runtime_error("no tree '" + std::string(kTagTree) + "' in " + tag_file);
  if (tree_->SetBranchAddress(kTagBranch, &tag_) < 0)
    throw std::runtime_error("no branch '" + std::string(kTagBranch) + "' in " + tag_file);
  entries_ = tree_->GetEntries();
  filter_.SetDefaultNorm(ReadNorms(*file_));
}

bool NearEvents::Next(NearEvent& event) {
  for (; entry_ < entries_; ++entry_) {
    if (tree_->GetEntry(entry_) <= 0)
      throw std::runtime_error("cannot read entry " + std::to_string(entry_) + " of " + tag_file_);
    if (filter_.Pass(tag_)) {
      event = {entry_++, tag_, filter_.Distance2(tag_)};
      return true;
    }
  }
  return false;
}
