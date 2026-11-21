// EventTagFormat.hpp — the tag as text, and the distance between two tags.
//   FormatTag / ParseTag  {7, 4, 1} <-> "070401": two digits per entry of tags, in config order,
//                         zero-padded, no separators. Every bin index must be in 0..kMaxTagBin
//                         (ReadConfig enforces this: at most kMaxTagBin - 1 bins per tag).
//   TagDistance           Euclidean distance between two tags, in bin units
#ifndef EVENTTAGGER_EVENTTAGFORMAT_HPP  // include guard, not #pragma once: ROOT macros may reach this file by two paths
#define EVENTTAGGER_EVENTTAGFORMAT_HPP

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "EventTagConfig.hpp"

// {7, 4, 1} -> "070401"; an index outside 0..kMaxTagBin throws std::out_of_range
std::string FormatTag(const std::vector<int>& bins);

// "070401" -> {7, 4, 1}; surrounding whitespace is ignored, anything else must be digits,
// an even number of them (std::runtime_error otherwise)
std::vector<int> ParseTag(const std::string& text);

// Euclidean distance between two tags, d(a, b) = sqrt( sum_k (a_k - b_k)^2 ), over all tag
// properties k, in bin units. Works for any numeric element type, so decoded values (e.g. bin
// centres as std::vector<double>) can be compared the same way.
template <typename T>
double TagDistance(const std::vector<T>& a, const std::vector<T>& b) {
  static_assert(std::is_arithmetic_v<T>, "TagDistance: tag elements must be numeric");
  if (a.size() != b.size())
    throw std::invalid_argument("TagDistance: tags have different sizes (" + std::to_string(a.size()) + " vs " +
                                std::to_string(b.size()) + ")");
  double sum = 0.;
  for (std::size_t k = 0; k < a.size(); ++k) {
    const double d = double(a[k]) - double(b[k]);
    sum += d * d;
  }
  return std::sqrt(sum);
}

#endif  // EVENTTAGGER_EVENTTAGFORMAT_HPP
