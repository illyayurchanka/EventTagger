#ifndef EVENTTAGGER_EVENTTAGFORMAT_HPP
#define EVENTTAGGER_EVENTTAGFORMAT_HPP

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "config/EventTagConfig.hpp"

std::string FormatTag(const std::vector<int>& bins);

std::vector<int> ParseTag(const std::string& text);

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

#endif
