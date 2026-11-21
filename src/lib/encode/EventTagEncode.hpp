#ifndef EVENTTAGGER_EVENTTAGENCODE_HPP
#define EVENTTAGGER_EVENTTAGENCODE_HPP

#include <array>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"
#include "tag/EventTagLayout.hpp"

ULong64_t Encode(const Config& cfg, const std::array<double, kMaxAxes>& values);

#endif
