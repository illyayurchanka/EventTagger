#include "filter/EventTagFilter.hpp"

#include <stdexcept>

#include "distance/EventTagDistance.hpp"
#include "format/EventTagFormat.hpp"
#include "tag/EventTagLayout.hpp"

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
