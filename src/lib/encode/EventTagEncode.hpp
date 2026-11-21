#ifndef EVENTTAGGER_EVENTTAGENCODE_HPP
#define EVENTTAGGER_EVENTTAGENCODE_HPP

#include <array>
#include <cstddef>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"

inline ULong64_t AppendBin(ULong64_t tag, int bin) { return tag * 100 + ULong64_t(bin); }

template <class ValueOf>
ULong64_t Encode(const Config& cfg, ValueOf&& value_of) {
  ULong64_t tag = 0;
  for (std::size_t k = 0; k < cfg.tags.size(); ++k) {
    const Tag& t = cfg.tags[k];
    tag = AppendBin(tag, t.Bin(value_of(t, k)));
  }
  return tag;
}

inline ULong64_t EncodeBins(const Config& cfg, const std::array<int, kMaxTags>& bins) {
  ULong64_t tag = 0;
  for (std::size_t k = 0; k < cfg.tags.size(); ++k) tag = AppendBin(tag, bins[k]);
  return tag;
}

#endif
