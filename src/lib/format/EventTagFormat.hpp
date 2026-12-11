/*
 * A tag as text: FormatTag writes it zero-padded, two digits per axis ("070401").
 * ParseTag reads such text back, either against a Config (exact digit count, no bin above an
 * axis's overflow bin) or without one (two digits per axis, at most 9 axes), as filter/'s TagFilter does.
 * Used wherever a user gives or reads a tag on the command line.
 */
#ifndef EVENTTAGGER_EVENTTAGFORMAT_HPP
#define EVENTTAGGER_EVENTTAGFORMAT_HPP

#include <string>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"

std::string FormatTag(const Config& cfg, ULong64_t tag);

ULong64_t ParseTag(const Config& cfg, const std::string& text);
ULong64_t ParseTag(const std::string& text);

#endif
