#ifndef EVENTTAGGER_EVENTTAGDECODE_HPP
#define EVENTTAGGER_EVENTTAGDECODE_HPP

#include <string>
#include <vector>

#include "config/EventTagConfig.hpp"

struct DecodedTag {
  const Tag* tag{nullptr};
  int bin{0};
  double lo{0}, hi{0};
  bool underflow{false}, overflow{false};
};

DecodedTag DecodeBin(const Tag& tag, int bin);

std::vector<DecodedTag> Decode(const Config& cfg, const std::vector<int>& bins);

std::string Describe(const DecodedTag& d);

#endif
