// EventTagDecode.hpp — tag -> event properties (the inverse of Tag::Bin), used by EventTagDecoder.
// With the config the encoder used, each bin index maps back to the interval its value lies in:
//   0        underflow   value <  edges[0]
//   1..N     bin i       edges[i-1] <= value < edges[i]
//   N+1      overflow    value >= edges[N]   (the encoder also puts NaN here)
#ifndef EVENTTAGGER_EVENTTAGDECODE_HPP  // include guard, not #pragma once: ROOT macros may reach this file by two paths
#define EVENTTAGGER_EVENTTAGDECODE_HPP

#include <string>
#include <vector>

#include "EventTagConfig.hpp"

struct DecodedTag {
  const Tag* tag{nullptr};
  int bin{0};
  double lo{0}, hi{0};// value in [lo, hi); lo = -inf for underflow, hi = +inf for overflow
  bool underflow{false}, overflow{false};
};

// inverse of Tag::Bin; an index outside 0..N+1 throws std::runtime_error
DecodedTag DecodeBin(const Tag& tag, int bin);

// one DecodedTag per entry of cfg.tags; bins must have one index per tag
std::vector<DecodedTag> Decode(const Config& cfg, const std::vector<int>& bins);

// "6 <= b < 8  (bin 4 of 8)", "M < 0  (underflow)", "M >= 1000  (overflow or NaN)"
std::string Describe(const DecodedTag& d);

#endif  // EVENTTAGGER_EVENTTAGDECODE_HPP
