#ifndef EVENTTAGGER_EVENTTAGCODEC_HPP
#define EVENTTAGGER_EVENTTAGCODEC_HPP

#include <array>
#include <string>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"
#include "tag/EventTagLayout.hpp"

ULong64_t Encode(const Config& cfg, const std::array<double, kMaxAxes>& values);

class AxisCoverage {
 public:
  void Reset();
  void Add(const Config& cfg, const std::array<double, kMaxAxes>& values);
  void Check(const Config& cfg) const;

 private:
  bool seen_{false};
  std::array<bool, kMaxAxes> inside_{};
  std::array<double, kMaxAxes> min_{};
  std::array<double, kMaxAxes> max_{};
  std::array<bool, kMaxAxes> finite_{};
};

struct DecodedBin {
  const TagAxis* axis{nullptr};
  int bin{0};
  double lo{0}, hi{0};
  bool underflow{false}, overflow{false};
};

DecodedBin DecodeBin(const TagAxis& axis, int bin);

std::string Describe(const DecodedBin& d);

#endif
