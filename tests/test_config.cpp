#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "config/EventTagConfig.hpp"

namespace {
std::string Write(const std::string& name, const std::string& yaml) {
  const auto p = std::filesystem::temp_directory_path() / ("evtag_config_test_" + name + ".yaml");
  std::ofstream(p) << yaml;
  return p.string();
}

Config Read(const std::string& name, const std::string& yaml) { return ReadConfig(Write(name, yaml)); }

void Rejects(const std::string& name, const std::string& yaml, const std::string& part) {
  CAPTURE(name);
  CHECK_THROWS_WITH_AS(Read(name, yaml), doctest::Contains(part.c_str()), std::runtime_error);
}

std::string NAxes(int n) {
  std::string y = "tags:\n";
  for (int i = 0; i < n; ++i) y += "  - {name: b" + std::to_string(i) + ", branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  return y;
}

void CheckEdges(const std::vector<double>& got, const std::vector<double>& want) {
  REQUIRE(got.size() == want.size());
  for (size_t i = 0; i < want.size(); ++i) CHECK(got[i] == doctest::Approx(want[i]));
}
}

TEST_CASE("valid: input, output and every tag key") {
  const Config c = Read("full", R"(
input:
  filelist: files.txt
  tree: rTree
output:
  dir: evtag_out
tags:
  - {name: b,   branch: SimEventHeader, field: b,      range: [0.0, 16.0], width: 2.0}
  - {name: psi, branch: SimEventHeader, field: psi_RP, edges: [0.0, 1.5708, 3.1416, 4.7124, 6.2832]}
  - name: M
    branch: RecEventHeader
    field: M
    edges: [0, 50, 100, 200, 400, 1000]
)");
  CHECK(c.filelist == "files.txt");
  CHECK(c.tree == "rTree");
  CHECK(c.output_dir == "evtag_out");
  REQUIRE(c.axes.size() == 3);

  CHECK(c.axes[0].name == "b");
  CHECK(c.axes[0].branch == "SimEventHeader");
  CHECK(c.axes[0].field == "b");
  CheckEdges(c.axes[0].edges, {0, 2, 4, 6, 8, 10, 12, 14, 16});

  CHECK(c.axes[1].name == "psi");
  CHECK(c.axes[1].field == "psi_RP");
  CheckEdges(c.axes[1].edges, {0.0, 1.5708, 3.1416, 4.7124, 6.2832});

  CHECK(c.axes[2].name == "M");
  CHECK(c.axes[2].branch == "RecEventHeader");
  CheckEdges(c.axes[2].edges, {0, 50, 100, 200, 400, 1000});
}

TEST_CASE("valid: optional keys") {
  const Config c = Read("minimal", "tags:\n  - {branch: B, field: x, edges: [0, 1]}\n");
  CHECK(c.filelist.empty());
  CHECK(c.tree.empty());
  CHECK(c.output_dir.empty());
  REQUIRE(c.axes.size() == 1);
  CHECK(c.axes[0].name == "x");
}

TEST_CASE("valid: edges win over range + width") {
  const Config c = Read("both", "tags:\n  - {branch: B, field: x, edges: [0, 5, 7], range: [0, 10], width: 1}\n");
  CheckEdges(c.axes[0].edges, {0, 5, 7});
}

TEST_CASE("valid: negative range, width that divides it up to rounding") {
  CheckEdges(Read("r1", "tags:\n  - {branch: B, field: x, range: [-1.0, 1.0], width: 0.25}\n").axes[0].edges,
             {-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1});
  const std::vector<double> r2 = Read("r2", "tags:\n  - {branch: B, field: x, range: [0, 0.3], width: 0.1}\n").axes[0].edges;
  CheckEdges(r2, {0, 0.1, 0.2, 0.3});
  CHECK(r2.back() == 0.3);
}

TEST_CASE("valid: 98 bins, the most a 2-digit tag holds, and kMaxAxes tags") {
  CHECK(kMaxAxes == 9);
  CHECK(Read("bins98", "tags:\n  - {branch: B, field: x, range: [0, 98], width: 1}\n").axes[0].edges.size() == 99);
  CHECK(Read("tags9", NAxes(kMaxAxes)).axes.size() == static_cast<std::size_t>(kMaxAxes));
}

TEST_CASE("invalid: missing or empty tags") {
  Rejects("no_tags", "input:\n  tree: rTree\n", "no 'tags' list");
  Rejects("empty_tags", "tags: []\n", "no 'tags' list");
  Rejects("tags_not_list", "tags:\n  b: {branch: B, field: x, edges: [0, 1]}\n", "no 'tags' list");
  Rejects("empty_file", "", "no 'tags' list");
}

TEST_CASE("invalid: 10 or more tags") {
  Rejects("tags10", NAxes(kMaxAxes + 1), "no more than 9 tags are supported");
  Rejects("tags12", NAxes(12), "no more than 9 tags are supported");
}

TEST_CASE("invalid: duplicate tag names") {
  Rejects("dup_name", "tags:\n  - {name: b, branch: B, field: x, edges: [0, 1]}\n  - {name: b, branch: B, field: y, edges: [0, 1]}\n",
          "duplicate tag name 'b'");
  Rejects("dup_field", "tags:\n  - {branch: B, field: x, edges: [0, 1]}\n  - {branch: C, field: x, edges: [0, 1]}\n",
          "duplicate tag name 'x'");
}

TEST_CASE("invalid: width that does not divide the range") {
  Rejects("uneven", "tags:\n  - {name: r, branch: B, field: x, range: [0, 1], width: 0.3}\n",
          "tag 'r': width 0.300000 does not divide the range evenly");
  Rejects("uneven_big", "tags:\n  - {name: r, branch: B, field: x, range: [0, 16], width: 3}\n", "does not divide the range evenly");
}

TEST_CASE("invalid: more than 98 bins") {
  Rejects("bins99", "tags:\n  - {name: big, branch: B, field: x, range: [0, 99], width: 1}\n",
          "tag 'big' has 99 bins; at most 98 fit in a 2-digit tag");
}

TEST_CASE("invalid: bad edges") {
  const std::string msg = "needs sorted edges or range + width";
  Rejects("decreasing", "tags:\n  - {branch: B, field: x, edges: [0, 2, 1]}\n", msg);
  Rejects("equal", "tags:\n  - {branch: B, field: x, edges: [0, 1, 1, 2]}\n", msg);
  Rejects("one_edge", "tags:\n  - {branch: B, field: x, edges: [1]}\n", msg);
  Rejects("no_edges", "tags:\n  - {branch: B, field: x, edges: []}\n", msg);
  Rejects("nan_edge", "tags:\n  - {branch: B, field: x, edges: [0, .nan, 2]}\n", msg);
  Rejects("no_binning", "tags:\n  - {branch: B, field: x}\n", msg);
  Rejects("not_numbers", "tags:\n  - {branch: B, field: x, edges: [0, a, 2]}\n", "config ");
}

TEST_CASE("invalid: bad range + width") {
  const std::string msg = "needs range: [lo, hi] with hi > lo and width > 0";
  Rejects("no_width", "tags:\n  - {name: r, branch: B, field: x, range: [0, 1]}\n", msg);
  Rejects("zero_width", "tags:\n  - {name: r, branch: B, field: x, range: [0, 1], width: 0}\n", msg);
  Rejects("neg_width", "tags:\n  - {name: r, branch: B, field: x, range: [0, 1], width: -1}\n", msg);
  Rejects("hi_le_lo", "tags:\n  - {name: r, branch: B, field: x, range: [1, 1], width: 0.1}\n", msg);
  Rejects("three_values", "tags:\n  - {name: r, branch: B, field: x, range: [0, 1, 2], width: 0.1}\n", msg);
}

TEST_CASE("invalid: missing keys") {
  const std::string msg = "every entry in 'tags' needs branch and field";
  Rejects("no_branch", "tags:\n  - {field: x, edges: [0, 1]}\n", msg);
  Rejects("no_field", "tags:\n  - {branch: B, edges: [0, 1]}\n", msg);
  Rejects("empty_field", "tags:\n  - {branch: B, field: '', edges: [0, 1]}\n", msg);
}

TEST_CASE("invalid: unknown keys in a tag") {
  Rejects("typo_edges", "tags:\n  - {name: b, branch: B, field: x, edge: [0, 1]}\n",
          "tag 'b': unknown key 'edge' (allowed: name, branch, field, edges, range, width)");
  Rejects("typo_name", "tags:\n  - {nmae: b, branch: B, field: x, edges: [0, 1]}\n", "unknown key 'nmae'");
  Rejects("not_a_map", "tags:\n  - b\n", "every entry in 'tags' must be a map");
}

TEST_CASE("invalid: wrong value types and syntax, with file name and position") {
  Rejects("branch_list", "tags:\n  - {branch: [B], field: x, edges: [0, 1]}\n", "config ");
  Rejects("width_text", "tags:\n  - {branch: B, field: x, range: [0, 1], width: wide}\n", "config ");
  Rejects("syntax", "tags:\n  - {branch: B, field: x, edges: [0, 1\n", "line ");
  CHECK_THROWS_WITH_AS(ReadConfig("/no/such/dir/evtag.yaml"), doctest::Contains("config /no/such/dir/evtag.yaml"),
                       std::runtime_error);
}
