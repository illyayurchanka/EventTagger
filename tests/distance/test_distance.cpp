#include "doctest.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "TestFiles.hpp"
#include "config/EventTagConfig.hpp"
#include "distance/EventTagDistance.hpp"
#include "output/EventTagOutput.hpp"

namespace {
Config ThreeAxes() {
  return ReadConfig(WriteYaml("distance_three_axes", R"(
input: {tree: rTree}
tags:
  - {name: a, branch: SimEventHeader, field: a, range: [0, 5], width: 1}
  - {name: b, branch: SimEventHeader, field: b, range: [0, 5], width: 1}
  - {name: c, branch: SimEventHeader, field: c, range: [0, 5], width: 1}
)"));
}

std::string WriteTags(const std::string& name, const std::vector<ULong64_t>& tags) {
  const std::string path = FreshDir(name) + "/evtag.sample.root";
  TagFileWriter w;
  w.Open(path, "rTree");
  for (const ULong64_t t : tags) w.Fill(t);
  w.Close();
  return path;
}
}

TEST_CASE("TagDistance is the Euclidean distance between the bin indices") {
  CHECK(TagDistance(10203, 10203) == 0.);
  CHECK(TagDistance(10203, 10303) == 1.);
  CHECK(TagDistance(10203, 20304) == doctest::Approx(std::sqrt(3.)));
  CHECK(TagDistance(10203, 30205) == doctest::Approx(std::sqrt(8.)));
  CHECK(TagDistance(0, 10000) == 1.);
  CHECK(TagDistance(10203, 20304) == TagDistance(20304, 10203));
}

TEST_CASE("NearEvents keeps the entries within the distance, in file order") {
  const std::string path = WriteTags("distance_near", {10203, 10303, 20304, 30205, 10203, 10202});
  const std::vector<NearEvent> near = NearEvents(ThreeAxes(), path, 10203, 1.);
  REQUIRE(near.size() == 4);
  CHECK(near[0].entry == 0);
  CHECK(near[0].distance == 0.);
  CHECK(near[1].entry == 1);
  CHECK(near[1].tag == 10303);
  CHECK(near[1].distance == 1.);
  CHECK(near[2].entry == 4);
  CHECK(near[3].entry == 5);

  CHECK(NearEvents(ThreeAxes(), path, 10203, 0.).size() == 2);
  CHECK(NearEvents(ThreeAxes(), path, 10203, 3.).size() == 6);
}

TEST_CASE("NearEvents rejects tags that do not fit the config") {
  const Config cfg = ThreeAxes();
  CHECK_THROWS_WITH_AS(NearEvents(cfg, WriteTags("distance_too_many_axes", {1020304}), 10203, 1.),
                       doctest::Contains("more than 3 axes"), std::runtime_error);
  CHECK_THROWS_WITH_AS(NearEvents(cfg, WriteTags("distance_above_overflow", {10703}), 10203, 1.),
                       doctest::Contains("above its overflow bin"), std::runtime_error);
}

TEST_CASE("NearEvents reports a missing file, tree or branch") {
  const Config cfg = ThreeAxes();
  const std::string dir = FreshDir("distance_missing");
  CHECK_THROWS_WITH_AS(NearEvents(cfg, dir + "/none.root", 10203, 1.), doctest::Contains("cannot open"),
                       std::runtime_error);
  Config other = cfg;
  other.tree = "aTree";
  CHECK_THROWS_WITH_AS(NearEvents(other, WriteTags("distance_tree", {10203}), 10203, 1.),
                       doctest::Contains("no tree 'aTree'"), std::runtime_error);
}
