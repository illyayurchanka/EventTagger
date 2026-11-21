#ifndef EVENTTAGGER_EVENTTAGENCODE_HPP
#define EVENTTAGGER_EVENTTAGENCODE_HPP

#include <cstddef>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"

inline ULong64_t AppendBin(ULong64_t tag, int bin) { return tag * kAxisBase + ULong64_t(bin); }

template <class ValueOf>
ULong64_t Encode(const Config& cfg, ValueOf&& value_of) {
  ULong64_t tag = 0;
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
    const TagAxis& axis = cfg.axes[k];
    tag = AppendBin(tag, axis.Bin(value_of(axis, k)));
  }
  return tag;
}

#endif
