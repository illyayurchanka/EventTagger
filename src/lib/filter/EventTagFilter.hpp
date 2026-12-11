/*
 * Selecting events near a tag: the distance between two tags is the Euclidean distance between their
 * bin indices (TagDistance2 gives its square, WithinDistance applies the cut).
 * NearEvents scans one tag file from output/ and returns the events within the distance, for the
 * EventTagFilter app; TagFilter holds one such cut without a config, its Pass(tag) used by the task's TagSelection.
 */
#ifndef EVENTTAGGER_EVENTTAGFILTER_HPP
#define EVENTTAGGER_EVENTTAGFILTER_HPP

#include <string>
#include <vector>

#include <RtypesCore.h>

int TagDistance2(ULong64_t a, ULong64_t b);
bool WithinDistance(ULong64_t tag, ULong64_t center, double max_distance);
void CheckDistance(double max_distance);

struct NearEvent {
  Long64_t entry{0};
  ULong64_t tag{0};
  int distance2{0};
};

std::vector<NearEvent> NearEvents(const std::string& tag_file, ULong64_t center, double max_distance);

class TagFilter {
 public:
  TagFilter(const std::string& center, double max_distance);

  bool Pass(ULong64_t tag) const;

 private:
  std::string center_text_;
  ULong64_t center_{0};
  double max_distance_{0};
  ULong64_t first_tag_with_more_axes_{0};
};

#endif
