#ifndef EVENTTAGGER_EVENTTAGFORMAT_HPP
#define EVENTTAGGER_EVENTTAGFORMAT_HPP

#include <string>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"

std::string FormatTag(const Config& cfg, ULong64_t tag);

ULong64_t ParseTag(const Config& cfg, const std::string& text);

double TagDistance(ULong64_t a, ULong64_t b);

#endif
