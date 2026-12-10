#ifndef EVENTTAGGER_EVENTTAGFILTER_HPP
#define EVENTTAGGER_EVENTTAGFILTER_HPP

#include <cstddef>
#include <string>
#include <vector>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"

class TagFilter {
 public:
  explicit TagFilter(Config cfg);

  TagFilter& Near(const std::string& center, double max_distance);
  TagFilter& BinRange(const std::string& axis, int lo, int hi);

  bool Pass(ULong64_t tag) const;

 private:
  struct Sphere {
    ULong64_t center{0};
    double max_distance{0};
  };
  struct Range {
    std::size_t axis{0};
    int lo{0}, hi{0};
  };

  std::size_t AxisIndex(const std::string& name) const;

  Config cfg_;
  std::vector<Sphere> spheres_;
  std::vector<Range> ranges_;
};

#endif
