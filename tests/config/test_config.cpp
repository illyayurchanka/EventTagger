#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "TestFiles.hpp"
#include "config/EventTagConfig.hpp"

namespace {
Config Load(const std::string& name, const std::string& text) { return ReadConfig(WriteYaml("config_" + name, text)); }

std::string OneTag(const std::string& body) { return "tags:\n  - {branch: SimEventHeader, field: b, " + body + "}\n"; }

std::string EdgeList(int n_edges) {
  std::string s = "[";
  for (int i = 0; i < n_edges; ++i) s += (i ? ", " : "") + std::to_string(i);
  return s + "]";
}
}

#define CHECK_CONFIG_ERROR(name, text, message) \
  CHECK_THROWS_WITH_AS(Load(name, text), doctest::Contains(message), std::runtime_error)

TEST_CASE("comments are ignored everywhere") {
  const Config c = Load("comments",
                        "# whole-line comment\n"
                        "input:  # after a key\n"
                        "  tree: rTree # after a value\n"
                        "tags:\n"
                        "  # between entries\n"
                        "  - {name: imp, # inside a flow map\n"
                        "     branch: SimEventHeader, field: b,\n"
                        "     edges: [0, 2, # inside a flow list\n"
                        "             16]}\n"
                        "  - name: mult # block map\n"
                        "    branch: RecEventHeader\n"
                        "    field: M\n"
                        "    range: [0, 100] # range\n"
                        "    width: 50\n");
  CHECK(c.tree == "rTree");
  REQUIRE(c.axes.size() == 2);
  CHECK(c.axes[0].name == "imp");
  CHECK(c.axes[0].edges == std::vector<double>{0, 2, 16});
  CHECK(c.axes[1].name == "mult");
  CHECK(c.axes[1].field == "M");
  CHECK(c.axes[1].edges == std::vector<double>{0, 50, 100});
}

TEST_CASE("tags list is required") {
  CHECK_CONFIG_ERROR("tags_missing", "input: {tree: rTree}\n", "no 'tags' list");
  CHECK_CONFIG_ERROR("tags_empty", "tags: []\n", "no 'tags' list");
  CHECK_CONFIG_ERROR("tags_map", "tags: {branch: SimEventHeader, field: b}\n", "no 'tags' list");
  CHECK_CONFIG_ERROR("tags_scalar", "tags: b\n", "no 'tags' list");
}

TEST_CASE("every tag entry is a map with branch and field") {
  CHECK_CONFIG_ERROR("entry_scalar", "tags:\n  - b\n", "must be a map");
  CHECK_CONFIG_ERROR("entry_list", "tags:\n  - [SimEventHeader, b]\n", "must be a map");
  CHECK_CONFIG_ERROR("no_branch", "tags:\n  - {field: b, edges: [0, 1]}\n", "needs branch and field");
  CHECK_CONFIG_ERROR("no_field", "tags:\n  - {branch: SimEventHeader, edges: [0, 1]}\n", "needs branch and field");
}

TEST_CASE("unknown keys and duplicate names are errors") {
  CHECK_CONFIG_ERROR("unknown_key", OneTag("edges: [0, 1], bins: 4"), "unknown key 'bins'");
  CHECK_CONFIG_ERROR("duplicate",
                     "tags:\n"
                     "  - {name: x, branch: SimEventHeader, field: b, edges: [0, 1]}\n"
                     "  - {name: x, branch: SimEventHeader, field: psi, edges: [0, 1]}\n",
                     "duplicate tag name 'x'");
  CHECK_CONFIG_ERROR("duplicate_default",
                     "tags:\n"
                     "  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n"
                     "  - {branch: RecEventHeader, field: b, edges: [0, 1]}\n",
                     "duplicate tag name 'b'");
}

TEST_CASE("a tag needs edges or range") {
  CHECK_CONFIG_ERROR("no_binning", OneTag("name: imp"), "tag 'imp' needs sorted edges or range + width");
}

TEST_CASE("missing file and broken YAML name the path") {
  const std::string missing = FreshDir("config_missing") + "/nothing.yaml";
  CHECK_THROWS_WITH_AS(ReadConfig(missing), doctest::Contains(missing.c_str()), std::runtime_error);
  const std::string broken = WriteYaml("config_broken", "tags: [ {branch: SimEventHeader\n");
  CHECK_THROWS_WITH_AS(ReadConfig(broken), doctest::Contains(broken.c_str()), std::runtime_error);
}

TEST_CASE("name defaults to field") {
  const Config c = Load("default_name", OneTag("edges: [0, 1]"));
  REQUIRE(c.axes.size() == 1);
  CHECK(c.axes[0].name == "b");
  CHECK(c.axes[0].branch == "SimEventHeader");
  CHECK(c.axes[0].field == "b");
}

TEST_CASE("input and output are read and default to empty") {
  const Config full = Load("io_full",
                           "input: {tree: rTree, filelist: files.list}\n"
                           "output: {dir: out}\n" +
                               OneTag("edges: [0, 1]"));
  CHECK(full.tree == "rTree");
  CHECK(full.filelist == "files.list");
  CHECK(full.output_dir == "out");

  const Config bare = Load("io_bare", OneTag("edges: [0, 1]"));
  CHECK(bare.tree.empty());
  CHECK(bare.filelist.empty());
  CHECK(bare.output_dir.empty());

  const Config partial = Load("io_partial", "input: {filelist: f.list}\noutput: {}\n" + OneTag("edges: [0, 1]"));
  CHECK(partial.tree.empty());
  CHECK(partial.filelist == "f.list");
  CHECK(partial.output_dir.empty());
}

TEST_CASE("range and width give exact edges") {
  const Config c = Load("range_exact", OneTag("range: [0, 16], width: 2"));
  REQUIRE(c.axes.size() == 1);
  CHECK(c.axes[0].edges == std::vector<double>{0, 2, 4, 6, 8, 10, 12, 14, 16});

  const Config neg = Load("range_negative", OneTag("range: [-1, 1], width: 0.25"));
  CHECK(neg.axes[0].edges == std::vector<double>{-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1});

  for (const auto& [range, n_bins, hi] : std::vector<std::tuple<std::string, std::size_t, double>>{
           {"[0, 1]", 10, 1.0}, {"[0, 0.3]", 3, 0.3}, {"[0.1, 0.7]", 6, 0.7}, {"[-2.2, 1.1]", 33, 1.1}}) {
    CAPTURE(range);
    const Config d = Load("range_decimal", OneTag("range: " + range + ", width: 0.1"));
    const std::vector<double>& e = d.axes[0].edges;
    REQUIRE(e.size() == n_bins + 1);
    CHECK(e.back() == hi);
    CHECK(std::adjacent_find(e.begin(), e.end(), std::greater_equal<double>()) == e.end());
  }
}

TEST_CASE("bad range or width is an error") {
  CHECK_CONFIG_ERROR("range_uneven", OneTag("name: imp, range: [0, 10], width: 3"),
                     "tag 'imp': width 3.000000 does not divide the range evenly");
  CHECK_CONFIG_ERROR("range_uneven_decimal", OneTag("range: [0, 1], width: 0.3"), "does not divide the range evenly");
  const char* const needs = "needs range: [lo, hi] with hi > lo and width > 0";
  CHECK_CONFIG_ERROR("range_equal", OneTag("range: [2, 2], width: 1"), needs);
  CHECK_CONFIG_ERROR("range_reversed", OneTag("range: [3, 1], width: 1"), needs);
  CHECK_CONFIG_ERROR("width_zero", OneTag("range: [0, 1], width: 0"), needs);
  CHECK_CONFIG_ERROR("width_negative", OneTag("range: [0, 1], width: -0.5"), needs);
  CHECK_CONFIG_ERROR("width_missing", OneTag("range: [0, 1]"), needs);
  CHECK_CONFIG_ERROR("range_one", OneTag("range: [1], width: 1"), needs);
  CHECK_CONFIG_ERROR("range_three", OneTag("range: [0, 1, 2], width: 1"), needs);
  CHECK_CONFIG_ERROR("range_empty", OneTag("range: [], width: 1"), needs);
}

TEST_CASE("edges are taken as written") {
  const Config c = Load("edges_exact", OneTag("edges: [-3.5, 0, 0.1, 0.3, 2.75, 1e3]"));
  REQUIRE(c.axes.size() == 1);
  CHECK(c.axes[0].edges == std::vector<double>{-3.5, 0, 0.1, 0.3, 2.75, 1000});
}

TEST_CASE("bad edges are an error") {
  const char* const needs = "tag 'imp' needs sorted edges or range + width";
  CHECK_CONFIG_ERROR("edges_unsorted", OneTag("name: imp, edges: [0, 2, 1]"), needs);
  CHECK_CONFIG_ERROR("edges_duplicate", OneTag("name: imp, edges: [0, 1, 1, 2]"), needs);
  CHECK_CONFIG_ERROR("edges_nan", OneTag("name: imp, edges: [0, .nan, 2]"), needs);
  CHECK_CONFIG_ERROR("edges_inf", OneTag("name: imp, edges: [0, 1, .inf]"), needs);
  CHECK_CONFIG_ERROR("edges_minus_inf", OneTag("name: imp, edges: [-.inf, 0, 1]"), needs);
  CHECK_CONFIG_ERROR("edges_one", OneTag("name: imp, edges: [1]"), needs);
  CHECK_CONFIG_ERROR("edges_empty", OneTag("name: imp, edges: []"), needs);
}

TEST_CASE("TagAxis::Bin puts edges in the upper bin and NaN in overflow") {
  const Config c = Load("bin", OneTag("edges: [0, 1, 2]"));
  const TagAxis& axis = c.axes.at(0);
  const double inf = std::numeric_limits<double>::infinity();
  CHECK(axis.Bin(-inf) == 0);
  CHECK(axis.Bin(-0.5) == 0);
  CHECK(axis.Bin(std::nextafter(0., -1.)) == 0);
  CHECK(axis.Bin(0) == 1);
  CHECK(axis.Bin(0.5) == 1);
  CHECK(axis.Bin(1) == 2);
  CHECK(axis.Bin(std::nextafter(2., 0.)) == 2);
  CHECK(axis.Bin(2) == 3);
  CHECK(axis.Bin(5) == 3);
  CHECK(axis.Bin(inf) == 3);
  CHECK(axis.Bin(std::nan("")) == 3);
}

TEST_CASE("at most 9 tags") {
  std::string tags = "tags:\n";
  for (int i = 0; i < 9; ++i)
    tags += "  - {name: t" + std::to_string(i) + ", branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK(Load("nine_tags", tags).axes.size() == 9);
  tags += "  - {name: t9, branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK_CONFIG_ERROR("ten_tags", tags, "no more than 9 tags");
}

TEST_CASE("at most 98 bins per tag") {
  CHECK(Load("edges_98", OneTag("edges: " + EdgeList(99))).axes.at(0).edges.size() == 99);
  CHECK_CONFIG_ERROR("edges_99", OneTag("name: imp, edges: " + EdgeList(100)),
                     "tag 'imp' has 99 bins; at most 98 fit in a 2-digit tag");
  CHECK(Load("range_98", OneTag("range: [0, 9.8], width: 0.1")).axes.at(0).edges.size() == 99);
  CHECK_CONFIG_ERROR("range_99", OneTag("name: imp, range: [0, 99], width: 1"), "tag 'imp' has 99 bins");
}
