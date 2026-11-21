#include "tag/EventTagLayout.hpp"

#include <stdexcept>
#include <string>

namespace {
void CheckFits(ULong64_t tag, std::size_t n_axes) {
  ULong64_t rest = tag;
  for (std::size_t i = 0; i < n_axes; ++i) rest /= kAxisBase;
  if (rest != 0)
    throw std::runtime_error("tag " + std::to_string(tag) + " has more than " + std::to_string(n_axes) + " axes");
}
}

int BinOf(ULong64_t tag, std::size_t n_axes, std::size_t k) {
  if (k >= n_axes)
    throw std::runtime_error("BinOf: axis index " + std::to_string(k) + ", tag has " + std::to_string(n_axes) + " axes");
  CheckFits(tag, n_axes);
  for (std::size_t i = k + 1; i < n_axes; ++i) tag /= kAxisBase;
  return static_cast<int>(tag % kAxisBase);
}

std::array<int, kMaxAxes> Bins(ULong64_t tag, std::size_t n_axes) {
  CheckFits(tag, n_axes);
  std::array<int, kMaxAxes> bins{};
  for (std::size_t k = n_axes; k-- > 0; tag /= kAxisBase) bins[k] = static_cast<int>(tag % kAxisBase);
  return bins;
}
