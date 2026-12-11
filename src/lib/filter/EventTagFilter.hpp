#ifndef EVENTTAGGER_EVENTTAGFILTER_HPP
#define EVENTTAGGER_EVENTTAGFILTER_HPP

#include <cstddef>
#include <string>

#include <RtypesCore.h>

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
