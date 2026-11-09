// Unit tests for the parts of EventTagEncoder.cpp that need no ROOT file:
// Tag::Bin, ReadConfig and ReadFileList.
// EventTagEncoder.cpp is included directly (its functions are static); main() is
// compiled out with EVENTTAGGER_NO_MAIN, so the tool stays a single source file.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#define EVENTTAGGER_NO_MAIN
#include "../EventTagEncoder.cpp"

#include <limits>

namespace {
// writes `text` to a fresh temp file and returns its path
std::string TempFile(const std::string& name, const std::string& text) {
  const fs::path p = fs::temp_directory_path() / ("evtag_test_" + name);
  std::ofstream(p) << text;
  return p.string();
}

Tag MakeTag(std::vector<double> edges) {
  Tag t;
  t.name = "x";
  t.edges = std::move(edges);
  return t;
}

const char* kTag = "[[tag]]\nbranch = \"SimEventHeader\"\nfield = \"b\"\n";
}// namespace

// ---------------------------------------------------------------- Tag::Bin

TEST_CASE("Bin: underflow, bins, overflow") {
  const Tag t = MakeTag({0, 2, 4, 6});// 3 bins
  CHECK(t.Bin(-0.1) == 0);
  CHECK(t.Bin(0.0) == 1);
  CHECK(t.Bin(1.9) == 1);
  CHECK(t.Bin(3.0) == 2);
  CHECK(t.Bin(5.9) == 3);
  CHECK(t.Bin(6.0) == 4);// last edge is overflow, bins are [lo, hi)
  CHECK(t.Bin(100) == 4);
}

TEST_CASE("Bin: value on an inner edge goes to the upper bin") {
  const Tag t = MakeTag({0, 2, 4, 6});
  CHECK(t.Bin(2.0) == 2);
  CHECK(t.Bin(4.0) == 3);
}

TEST_CASE("Bin: NaN and infinities") {
  const Tag t = MakeTag({0, 1, 2});
  CHECK(t.Bin(std::numeric_limits<double>::quiet_NaN()) == 3);// NaN -> overflow
  CHECK(t.Bin(std::numeric_limits<double>::infinity()) == 3);
  CHECK(t.Bin(-std::numeric_limits<double>::infinity()) == 0);
}

TEST_CASE("Bin: bool and int values") {
  const Tag t = MakeTag({0, 1, 2});
  CHECK(t.Bin(double(false)) == 1);
  CHECK(t.Bin(double(true)) == 2);
  CHECK(t.Bin(double(int(1))) == 2);
}

TEST_CASE("Bin: example config, b in [0,16) width 2") {
  const Config c = ReadConfig(TempFile("b.toml", std::string(kTag) + "range = [0.0, 16.0]\nwidth = 2.0\n"));
  const Tag& t = c.tags.at(0);
  CHECK(t.Bin(7.3) == 4);
  CHECK(t.Bin(15.99) == 8);
  CHECK(t.Bin(16.0) == 9);
}

// ---------------------------------------------------------------- ReadConfig

TEST_CASE("ReadConfig: range + width builds uniform edges") {
  const Config c = ReadConfig(TempFile("rw.toml", std::string(kTag) + "range = [0.0, 16.0]\nwidth = 2.0\n"));
  REQUIRE(c.tags.size() == 1);
  const auto& e = c.tags[0].edges;
  REQUIRE(e.size() == 9);
  CHECK(e.front() == 0.0);
  CHECK(e.back() == 16.0);
  CHECK(e[3] == 6.0);
}

TEST_CASE("ReadConfig: range not divisible by width is rounded (documents current behaviour)") {
  const Config c = ReadConfig(TempFile("round.toml", std::string(kTag) + "range = [0.0, 10.0]\nwidth = 3.0\n"));
  CHECK(c.tags[0].edges == std::vector<double>{0, 3, 6, 9});
}

TEST_CASE("ReadConfig: explicit edges, integers accepted, edges win over range") {
  const Config c = ReadConfig(TempFile("edges.toml", std::string(kTag) + "edges = [0, 50, 100]\nrange = [0.0, 1.0]\nwidth = 0.5\n"));
  CHECK(c.tags[0].edges == std::vector<double>{0, 50, 100});
}

TEST_CASE("ReadConfig: tags keep TOML order, name defaults to field") {
  const Config c = ReadConfig(TempFile("order.toml",
                                       "[[tag]]\nname = \"first\"\nbranch = \"A\"\nfield = \"f1\"\nedges = [0, 1]\n"
                                       "[[tag]]\nbranch = \"B\"\nfield = \"f2\"\nedges = [0, 1]\n"));
  REQUIRE(c.tags.size() == 2);
  CHECK(c.tags[0].name == "first");
  CHECK(c.tags[0].branch == "A");
  CHECK(c.tags[1].name == "f2");
  CHECK(c.tags[1].branch == "B");
}

TEST_CASE("ReadConfig: [input]/[output] keys and defaults") {
  SUBCASE("defaults") {
    const Config c = ReadConfig(TempFile("def.toml", std::string(kTag) + "edges = [0, 1]\n"));
    CHECK(c.tree.empty());
    CHECK(c.csv == "evtag.db.csv");
    CHECK(c.filelist.empty());
    CHECK(c.output_dir.empty());
  }
  SUBCASE("all set") {
    const Config c = ReadConfig(TempFile("io.toml",
                                         "[input]\ntree = \"rTree\"\nfilelist = \"list.txt\"\n"
                                         "[output]\ndir = \"out\"\ncsv = \"db.csv\"\n" +
                                             std::string(kTag) + "edges = [0, 1]\n"));
    CHECK(c.tree == "rTree");
    CHECK(c.filelist == "list.txt");
    CHECK(c.output_dir == "out");
    CHECK(c.csv == "db.csv");
  }
}

TEST_CASE("ReadConfig: invalid configs are rejected") {
  auto bad = [](const std::string& name, const std::string& text) {
    CHECK_THROWS_AS(ReadConfig(TempFile(name, text)), std::exception);
  };
  bad("none.toml", "[input]\ntree = \"rTree\"\n");                                         // no [[tag]]
  bad("nobranch.toml", "[[tag]]\nfield = \"b\"\nedges = [0, 1]\n");                        // no branch
  bad("nofield.toml", "[[tag]]\nbranch = \"SimEventHeader\"\nedges = [0, 1]\n");           // no field
  bad("unsorted.toml", std::string(kTag) + "edges = [0, 2, 1]\n");                         // unsorted
  bad("oneedge.toml", std::string(kTag) + "edges = [1]\n");                                // < 2 edges
  bad("nobinning.toml", std::string(kTag));                                                // neither edges nor range
  bad("w0.toml", std::string(kTag) + "range = [0.0, 1.0]\nwidth = 0.0\n");                 // width <= 0
  bad("wneg.toml", std::string(kTag) + "range = [0.0, 1.0]\nwidth = -1.0\n");              // width <= 0
  bad("hilo.toml", std::string(kTag) + "range = [1.0, 0.0]\nwidth = 0.5\n");               // hi <= lo
  bad("nonnum.toml", std::string(kTag) + "edges = [0, \"a\", 2]\n");                       // non-numeric edge
  bad("syntax.toml", "[[tag]\nbranch = ");                                                 // TOML syntax error
}

TEST_CASE("ReadConfig: duplicate tag names are not detected yet (documents current behaviour)") {
  const Config c = ReadConfig(TempFile("dup.toml",
                                       "[[tag]]\nname = \"b\"\nbranch = \"A\"\nfield = \"x\"\nedges = [0, 1]\n"
                                       "[[tag]]\nname = \"b\"\nbranch = \"A\"\nfield = \"y\"\nedges = [0, 1]\n"));
  CHECK(c.tags.size() == 2);
}

// ---------------------------------------------------------------- ReadFileList

TEST_CASE("ReadFileList: trims, skips blanks and comments") {
  const auto files = ReadFileList(TempFile("list.txt",
                                           "  a.root  \n"
                                           "\tb.root\r\n"
                                           "\n"
                                           "   \n"
                                           "# commented.root\n"
                                           "c.root # trailing comment\n"));
  CHECK(files == std::vector<std::string>{"a.root", "b.root", "c.root"});
}

TEST_CASE("ReadFileList: missing file throws") {
  CHECK_THROWS_AS(ReadFileList("/nonexistent/evtag/list.txt"), std::exception);
}
