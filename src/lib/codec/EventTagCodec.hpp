/*
 * Values to tag and bin back to values: Encode bins each axis's value of one event (from input/)
 * with TagAxis::Bin and packs the bins into the tag with tag/'s AppendBin.
 * DecodeBin turns one axis's bin into its value interval, and Describe writes it as text,
 * e.g. "6 <= b < 8  (bin 4 of 8)", as printed by EventTagCodec decode.
 */
#ifndef EVENTTAGGER_EVENTTAGCODEC_HPP
#define EVENTTAGGER_EVENTTAGCODEC_HPP

#include <array>
#include <string>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"
#include "tag/EventTagLayout.hpp"

ULong64_t Encode(const Config& cfg, const std::array<double, kMaxAxes>& values);

struct DecodedBin {
  const TagAxis* axis{nullptr};
  int bin{0};
  double lo{0}, hi{0};
  bool underflow{false}, overflow{false};
};

DecodedBin DecodeBin(const TagAxis& axis, int bin);

std::string Describe(const DecodedBin& d);

#endif
