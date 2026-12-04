#include "doctest.h"

#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "TestFiles.hpp"
#include "TestTree.hpp"
#include "distance/EventTagDistance.hpp"
#include "output/EventTagOutput.hpp"

namespace fs = std::filesystem;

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

TEST_CASE("WithinDistance compares the squared distance with the squared limit") {
  CHECK(WithinDistance(10203, 10203, 0.));
  CHECK_FALSE(WithinDistance(10203, 10303, 0.));
  CHECK(WithinDistance(10203, 30205, 2.9));
  CHECK_FALSE(WithinDistance(10203, 30205, 2.8));
}

TEST_CASE("CheckDistance rejects negative and non-finite distances") {
  CHECK_NOTHROW(CheckDistance(0.));
  CHECK_NOTHROW(CheckDistance(1.5));
  CHECK_THROWS_WITH(CheckDistance(-1.), doctest::Contains("must be a number >= 0"));
  CHECK_THROWS(CheckDistance(std::numeric_limits<double>::infinity()));
  CHECK_THROWS(CheckDistance(std::numeric_limits<double>::quiet_NaN()));
}

TEST_CASE("MaskFilePath puts evmask. before the input file name") {
  CHECK(MaskFilePath("out", "/data/run1/a.analysistree.root") == "out/evmask.a.analysistree.root");
}

TEST_CASE("MaskFileWriter writes the mask on Close and removes the file on Discard or destruction") {
  const std::string dir = FreshDir("distance_mask");
  MaskFileWriter w;
  w.Open(dir + "/kept.root", "rTree");
  w.Fill(true);
  w.Fill(false);
  CHECK(w.Entries() == 2);
  w.Close();
  CHECK(ReadMask(dir + "/kept.root", "rTree") == std::vector<bool>{true, false});

  w.Open(dir + "/discarded.root", "rTree");
  w.Fill(true);
  w.Discard();
  CHECK_FALSE(fs::exists(dir + "/discarded.root"));
  {
    MaskFileWriter open;
    open.Open(dir + "/destroyed.root", "rTree");
    open.Fill(true);
  }
  CHECK_FALSE(fs::exists(dir + "/destroyed.root"));
  CHECK_THROWS_WITH(w.Fill(true), doctest::Contains("no mask file is open"));
}
