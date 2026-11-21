#ifndef EVENTTAGGER_EVENTTAGDECODE_HPP
#define EVENTTAGGER_EVENTTAGDECODE_HPP

#include <array>
#include <cstddef>
#include <string>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"

struct DecodedBin {
  const TagAxis* axis{nullptr};
  int bin{0};
  double lo{0}, hi{0};
  bool underflow{false}, overflow{false};
};

int BinOf(const Config& cfg, ULong64_t tag, std::size_t k);

std::array<int, kMaxAxes> Bins(const Config& cfg, ULong64_t tag);

DecodedBin DecodeBin(const TagAxis& axis, int bin);

std::string Describe(const DecodedBin& d);

#endif
