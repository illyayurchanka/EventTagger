#ifndef EVENTTAGGER_EVENTTAGDISTANCE_HPP
#define EVENTTAGGER_EVENTTAGDISTANCE_HPP

#include <string>
#include <vector>

#include <RtypesCore.h>

int TagDistance2(ULong64_t a, ULong64_t b);

struct NearEvent {
  Long64_t entry{0};
  ULong64_t tag{0};
  int distance2{0};
};

std::vector<NearEvent> NearEvents(const std::string& tag_file, const std::string& tree_name, ULong64_t center,
                                  double max_distance);

#endif
