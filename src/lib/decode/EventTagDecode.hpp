#ifndef EVENTTAGGER_EVENTTAGDECODE_HPP
#define EVENTTAGGER_EVENTTAGDECODE_HPP

#include <string>

#include "config/EventTagConfig.hpp"

struct DecodedBin {
  const TagAxis* axis{nullptr};
  int bin{0};
  double lo{0}, hi{0};
  bool underflow{false}, overflow{false};
};

DecodedBin DecodeBin(const TagAxis& axis, int bin);

std::string Describe(const DecodedBin& d);

#endif
