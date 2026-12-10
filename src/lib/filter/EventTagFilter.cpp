#include "filter/EventTagFilter.hpp"

#include <stdexcept>
#include <utility>

#include "distance/EventTagDistance.hpp"
#include "format/EventTagFormat.hpp"
#include "tag/EventTagLayout.hpp"

TagFilter::TagFilter(Config cfg) : cfg_(std::move(cfg)) {}

TagFilter& TagFilter::Near(const std::string& center, double max_distance) {
  CheckDistance(max_distance);
  distance_cuts_.push_back({ParseTag(cfg_, center), max_distance});
  return *this;
}

TagFilter& TagFilter::BinRange(const std::string& axis, int lo, int hi) {
  const std::size_t k = AxisIndex(axis);
  const int overflow = static_cast<int>(cfg_.axes[k].edges.size());
  if (lo < 0 || hi > overflow || lo > hi)
    throw std::runtime_error("axis '" + axis + "': bin range " + std::to_string(lo) + ".." + std::to_string(hi) +
                             " must satisfy 0 <= lo <= hi <= " + std::to_string(overflow) + " (overflow bin)");
  bin_cuts_.push_back({k, lo, hi});
  return *this;
}

bool TagFilter::Pass(ULong64_t tag) const {
  const auto bins = Bins(tag, cfg_.axes.size());
  for (const BinCut& cut : bin_cuts_)
    if (bins[cut.axis] < cut.lo || bins[cut.axis] > cut.hi) return false;
  for (const DistanceCut& cut : distance_cuts_)
    if (!WithinDistance(tag, cut.center, cut.max_distance)) return false;
  return true;
}

std::size_t TagFilter::AxisIndex(const std::string& name) const {
  for (std::size_t k = 0; k < cfg_.axes.size(); ++k)
    if (cfg_.axes[k].name == name) return k;
  std::string known;
  for (const TagAxis& axis : cfg_.axes) known += (known.empty() ? "" : ", ") + axis.name;
  throw std::runtime_error("no axis '" + name + "' in the config, it has: " + known);
}
