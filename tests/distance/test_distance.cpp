#include "doctest.h"

#include <stdexcept>
#include <string>
#include <vector>

#include "TestFiles.hpp"
#include "distance/EventTagDistance.hpp"
#include "output/EventTagOutput.hpp"

namespace {
std::string WriteTags(const std::string& name, const std::vector<ULong64_t>& tags) {
  const std::string path = FreshDir(name) + "/evtag.sample.root";
  TagFileWriter w;
  w.Open(path, "rTree");
  for (const ULong64_t t : tags) w.Fill(t);
  w.Close();
  return path;
}
}

TEST_CASE("TagDistance2 is the squared Euclidean distance between the bin indices") {
  CHECK(TagDistance2(10203, 10203) == 0);
  CHECK(TagDistance2(10203, 10303) == 1);
  CHECK(TagDistance2(10203, 20304) == 3);
  CHECK(TagDistance2(10203, 30205) == 8);
  CHECK(TagDistance2(0, 10000) == 1);
  CHECK(TagDistance2(10203, 20304) == TagDistance2(20304, 10203));
  CHECK(TagDistance2(999999, 0) == 3 * 99 * 99);
}

TEST_CASE("NearEvents keeps the entries within the distance, in file order") {
  const std::string path = WriteTags("distance_near", {10203, 10303, 20304, 30205, 10203, 10202});
  const std::vector<NearEvent> near = NearEvents(path, "rTree", 10203, 1.);
  REQUIRE(near.size() == 4);
  CHECK(near[0].entry == 0);
  CHECK(near[0].distance2 == 0);
  CHECK(near[1].entry == 1);
  CHECK(near[1].tag == 10303);
  CHECK(near[1].distance2 == 1);
  CHECK(near[2].entry == 4);
  CHECK(near[3].entry == 5);

  CHECK(NearEvents(path, "rTree", 10203, 0.).size() == 2);
  CHECK(NearEvents(path, "rTree", 10203, 3.).size() == 6);
  CHECK(NearEvents(path, "rTree", 10203, 2.).size() == 5);
  CHECK(NearEvents(path, "rTree", 10203, 2.8).size() == 5);
  CHECK(NearEvents(path, "rTree", 10203, 2.9).size() == 6);
}

TEST_CASE("NearEvents reports a missing file, tree or branch") {
  const std::string dir = FreshDir("distance_missing");
  CHECK_THROWS_WITH_AS(NearEvents(dir + "/none.root", "rTree", 10203, 1.), doctest::Contains("cannot open"),
                       std::runtime_error);
  CHECK_THROWS_WITH_AS(NearEvents(WriteTags("distance_tree", {10203}), "aTree", 10203, 1.),
                       doctest::Contains("no tree 'aTree'"), std::runtime_error);
}
