#ifndef EVENTTAGGER_EVENTTAGENCODE_HPP
#define EVENTTAGGER_EVENTTAGENCODE_HPP

#include <cstddef>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"
#include "tag/EventTagLayout.hpp"

template <class ReadValue>
ULong64_t Encode(const Config& cfg, ReadValue&& read_value) {
  ULong64_t tag = 0;
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
    const TagAxis& axis = cfg.axes[k];
    tag = AppendBin(tag, axis.Bin(read_value(axis, k)));
  }
  return tag;
}

#endif
