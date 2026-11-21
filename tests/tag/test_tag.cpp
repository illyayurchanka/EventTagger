#include "doctest.h"

#include <array>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

#include "tag/EventTagLayout.hpp"

namespace {
ULong64_t TagOf(const std::vector<int>& bins) {
  ULong64_t tag = 0;
  for (const int bin : bins) tag = AppendBin(tag, bin);
  return tag;
}

void CheckDecodes(const std::vector<int>& bins) {
  const ULong64_t tag = TagOf(bins);
  const std::size_t n = bins.size();
  const std::array<int, kMaxAxes> got = Bins(tag, n);
  for (std::size_t k = 0; k < kMaxAxes; ++k) {
    CAPTURE(n);
    CAPTURE(k);
    CHECK(got[k] == (k < n ? bins[k] : 0));
    if (k < n) CHECK(BinOf(tag, n, k) == bins[k]);
  }
}
}

TEST_CASE("the layout constants are consistent") {
  CHECK(kDigitsPerAxis == 2);
  CHECK(kAxisBase == Pow10(kDigitsPerAxis));
  CHECK(kMaxAxes == 9);
  CHECK(std::numeric_limits<ULong64_t>::digits10 >= kMaxAxes * kDigitsPerAxis);
}

TEST_CASE("AppendBin puts the first axis in the most significant digits") {
  CHECK(AppendBin(0, 7) == 7);
  CHECK(AppendBin(AppendBin(0, 7), 4) == 704);
  CHECK(AppendBin(AppendBin(AppendBin(0, 7), 4), 1) == 70401);
  CHECK(AppendBin(AppendBin(0, 0), 99) == 99);
  CHECK(AppendBin(AppendBin(0, 99), 0) == 9900);
}

TEST_CASE("Bins and BinOf decode 1 through 9 axes") {
  for (std::size_t n = 1; n <= kMaxAxes; ++n) {
    std::vector<int> bins(n);
    for (std::size_t k = 0; k < n; ++k) bins[k] = static_cast<int>(k * 11 + 1);
    CheckDecodes(bins);
    CheckDecodes(std::vector<int>(n, 0));
    CheckDecodes(std::vector<int>(n, 99));
    for (std::size_t k = 0; k < n; ++k) {
      std::vector<int> one(n, 0);
      one[k] = 99;
      CheckDecodes(one);
      std::vector<int> hole(n, 99);
      hole[k] = 0;
      CheckDecodes(hole);
    }
  }
}

TEST_CASE("the maximum 9-axis tag fits in ULong64_t") {
  const ULong64_t max_tag = TagOf(std::vector<int>(kMaxAxes, 99));
  CHECK(max_tag == 999999999999999999ULL);
  CHECK(max_tag == Pow10(kMaxAxes * kDigitsPerAxis) - 1);
  const std::array<int, kMaxAxes> bins = Bins(max_tag, kMaxAxes);
  for (const int bin : bins) CHECK(bin == 99);
  CHECK(BinOf(max_tag, kMaxAxes, 0) == 99);
  CHECK(BinOf(max_tag, kMaxAxes, kMaxAxes - 1) == 99);
}

TEST_CASE("a tag with more digits than its axes throws") {
  CHECK_THROWS_AS(Bins(10000, 2), std::runtime_error);
  CHECK_THROWS_AS(BinOf(10000, 2, 0), std::runtime_error);
  CHECK_THROWS_AS(Bins(100, 1), std::runtime_error);
  CHECK_THROWS_AS(BinOf(100, 1, 0), std::runtime_error);
  CHECK_THROWS_AS(Bins(Pow10(kDigitsPerAxis * 8), 8), std::runtime_error);
  CHECK_THROWS_AS(BinOf(std::numeric_limits<ULong64_t>::max(), kMaxAxes, 0), std::runtime_error);
  CHECK_THROWS_AS(Bins(std::numeric_limits<ULong64_t>::max(), kMaxAxes), std::runtime_error);
  CHECK_NOTHROW(Bins(9999, 2));
  CHECK_NOTHROW(BinOf(9999, 2, 1));
}

TEST_CASE("an axis index past the last axis throws") {
  CHECK_THROWS_AS(BinOf(70401, 3, 3), std::runtime_error);
  CHECK_THROWS_AS(BinOf(70401, 3, 100), std::runtime_error);
  CHECK_THROWS_AS(BinOf(0, 1, 1), std::runtime_error);
  CHECK_THROWS_AS(BinOf(0, kMaxAxes, kMaxAxes), std::runtime_error);
  CHECK(BinOf(70401, 3, 2) == 1);
}
