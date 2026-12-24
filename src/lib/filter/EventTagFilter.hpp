/*
 * Selecting events near a tag: the distance between two tags is the Euclidean distance between their
 * bin indices, each axis divided by its norm (a larger norm makes an axis count less).
 * A norm given to the constructor always holds. Otherwise SetDefaultNorm sets it (all ones until then, or if empty):
 * NearEvents and the task's TagSelection pass it the norm of the tag file they read.
 * TagFilter holds one cut, a center tag and a maximum distance; Distance2(tag) gives the squared distance
 * and Pass(tag) applies the cut without allocating, as the task's TagSelection does per event.
 * A center given as text may write "--" for an axis ("04--03"): that axis takes any bin and adds nothing to the distance.
 * Given one width per axis instead of a distance, the cut is a box: every axis k within widths[k] bins of the center.
 * NearEvents walks one tag file from output/ and yields the entries that pass, with their squared distance.
 */
#ifndef EVENTTAGGER_EVENTTAGFILTER_HPP
#define EVENTTAGGER_EVENTTAGFILTER_HPP

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include <RtypesCore.h>
#include <TFile.h>
#include <TTree.h>

#include "tag/EventTagLayout.hpp"

class TagFilter {
 public:
  TagFilter(const std::string& center, double max_distance);
  TagFilter(const std::string& center, double max_distance, const std::vector<double>& norm);
  TagFilter(const std::string& center, const std::vector<int>& widths);
  TagFilter(ULong64_t center, std::size_t n_axes, double max_distance);
  TagFilter(ULong64_t center, std::size_t n_axes, double max_distance, const std::vector<double>& norm);

  void SetDefaultNorm(const std::vector<double>& norm);

  double Distance2(ULong64_t tag) const;
  bool Pass(ULong64_t tag) const;

 private:
  void SetNorm(const std::vector<double>& norm);
  void CheckAxesOf(ULong64_t tag) const;
  bool InBox(ULong64_t tag) const;

  std::string center_text_;
  std::size_t n_axes_{0};
  std::array<int, kMaxAxes> center_bins_{};
  std::array<bool, kMaxAxes> any_bin_{};
  std::array<double, kMaxAxes> norm_{};
  bool own_norm_{true};
  std::array<int, kMaxAxes> widths_{};
  bool box_{false};
  double max_distance2_{0};
  ULong64_t first_tag_with_more_axes_{0};
};

struct NearEvent {
  Long64_t entry{0};
  ULong64_t tag{0};
  double distance2{0};
};

class NearEvents {
 public:
  NearEvents(const std::string& tag_file, const TagFilter& filter);
  NearEvents(const NearEvents&) = delete;
  NearEvents& operator=(const NearEvents&) = delete;

  bool Next(NearEvent& event);

 private:
  std::string tag_file_;
  TagFilter filter_;
  ULong64_t tag_{0};
  std::unique_ptr<TFile> file_;
  TTree* tree_{nullptr};
  Long64_t entry_{0};
  Long64_t entries_{0};
};

#endif
