// Unit tests for TagDistance (EventTagCommon.hpp). No ROOT file needed.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "../EventTagCommon.hpp"

#include <cmath>

TEST_CASE("TagDistance: identical tags are at distance 0") {
  const std::vector<int> a{3, 1, 4};
  CHECK(TagDistance(a, a) == 0.0);
}

TEST_CASE("TagDistance: Euclidean over all properties") {
  CHECK(TagDistance(std::vector<int>{1, 1}, std::vector<int>{4, 5}) == doctest::Approx(5.0));// 3-4-5
  CHECK(TagDistance(std::vector<int>{0, 0, 0}, std::vector<int>{1, 2, 2}) == doctest::Approx(3.0));
  CHECK(TagDistance(std::vector<int>{2}, std::vector<int>{7}) == doctest::Approx(5.0));// one property
}

TEST_CASE("TagDistance: symmetric and sign-independent") {
  const std::vector<int> a{0, 9, 2}, b{5, 1, 3};
  CHECK(TagDistance(a, b) == doctest::Approx(TagDistance(b, a)));
  CHECK(TagDistance(a, b) == doctest::Approx(std::sqrt(25.0 + 64.0 + 1.0)));
}

TEST_CASE("TagDistance: underflow/overflow bins count like any other index") {
  // config.toml: b has 8 bins -> overflow 9; underflow is 0
  CHECK(TagDistance(std::vector<int>{0, 1, 1}, std::vector<int>{9, 1, 1}) == doctest::Approx(9.0));
}

TEST_CASE("TagDistance: empty tags") {
  CHECK(TagDistance(std::vector<int>{}, std::vector<int>{}) == 0.0);
}

TEST_CASE("TagDistance: double-valued tags") {
  CHECK(TagDistance(std::vector<double>{0.5, 1.0}, std::vector<double>{3.5, 5.0}) == doctest::Approx(5.0));
}

TEST_CASE("TagDistance: different sizes throw") {
  CHECK_THROWS_AS(TagDistance(std::vector<int>{1, 2}, std::vector<int>{1, 2, 3}), std::invalid_argument);
}
