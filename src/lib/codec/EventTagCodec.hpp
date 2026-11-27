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
