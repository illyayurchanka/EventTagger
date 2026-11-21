#include "distance/EventTagDistance.hpp"

#include <cmath>

#include "tag/EventTagLayout.hpp"

double TagDistance(ULong64_t a, ULong64_t b) {
  double sum = 0.;
  for (; a != 0 || b != 0; a /= kAxisBase, b /= kAxisBase) {
    const double d = static_cast<double>(a % kAxisBase) - static_cast<double>(b % kAxisBase);
    sum += d * d;
  }
  return std::sqrt(sum);
}
