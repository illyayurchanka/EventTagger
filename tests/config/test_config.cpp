#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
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

std::string OneTag(const std::string& body) {
  return "input: {tree: rTree}\ntags:\n  - {branch: SimEventHeader, field: b, " + body + "}\n";
}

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
  CHECK_CONFIG_ERROR("tags_missing", "input: {tree: rTree}\n", "needs 'tags'");
  CHECK_CONFIG_ERROR("tags_empty", "input: {tree: rTree}\ntags: []\n", "tags: needs at least one tag");
  CHECK_CONFIG_ERROR("tags_map", "input: {tree: rTree}\ntags: {branch: SimEventHeader, field: b}\n", "tags: expected a list");
  CHECK_CONFIG_ERROR("tags_scalar", "input: {tree: rTree}\ntags: b\n", "tags: expected a list");
}

TEST_CASE("every tag entry is a map with branch and field, named by name, field or position") {
  CHECK_CONFIG_ERROR("entry_scalar", "input: {tree: rTree}\ntags:\n  - b\n", "tags[0]: expected a map {name, branch, field, edges, range, width} (line 3");
  CHECK_CONFIG_ERROR("entry_list", "input: {tree: rTree}\ntags:\n  - [SimEventHeader, b]\n", "tags[0]: expected a map");
  CHECK_CONFIG_ERROR("no_branch", "input: {tree: rTree}\ntags:\n  - {field: b, edges: [0, 1]}\n", "tag 'b': needs 'branch'");
  CHECK_CONFIG_ERROR("no_field", "input: {tree: rTree}\ntags:\n  - {branch: SimEventHeader, edges: [0, 1]}\n", "tags[0]: needs 'field'");
}

TEST_CASE("unknown keys and duplicate names are errors") {
  CHECK_CONFIG_ERROR("unknown_key", OneTag("edges: [0, 1], bins: 4"), "unknown key 'bins'");
  CHECK_CONFIG_ERROR("duplicate",
                     "input: {tree: rTree}\ntags:\n"
                     "  - {name: x, branch: SimEventHeader, field: b, edges: [0, 1]}\n"
                     "  - {name: x, branch: SimEventHeader, field: psi, edges: [0, 1]}\n",
                     "duplicate tag name 'x'");
  CHECK_CONFIG_ERROR("duplicate_default",
                     "input: {tree: rTree}\ntags:\n"
                     "  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n"
                     "  - {branch: RecEventHeader, field: b, edges: [0, 1]}\n",
                     "duplicate tag name 'b'");
}

TEST_CASE("a tag needs edges or range") {
  CHECK_CONFIG_ERROR("no_binning", OneTag("name: imp"), "tag 'imp': needs 'edges', or 'range' and 'width'");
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
                           "output: {dir: out}\n"
                           "tags:\n  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n");
  CHECK(full.tree == "rTree");
  CHECK(full.filelist == "files.list");
  CHECK(full.output_dir == "out");

  const Config bare = Load("io_bare", OneTag("edges: [0, 1]"));
  CHECK(bare.tree == "rTree");
  CHECK(bare.filelist.empty());
  CHECK(bare.output_dir.empty());

  const Config partial = Load("io_partial", "input: {tree: rTree, filelist: f.list}\noutput: {}\n"
                                            "tags:\n  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n");
  CHECK(partial.filelist == "f.list");
  CHECK(partial.output_dir.empty());
}

TEST_CASE("range and width give exact edges") {
  const Config c = Load("range_exact", OneTag("range: [0, 16], width: 2"));
  REQUIRE(c.axes.size() == 1);
  CHECK(c.axes[0].edges == std::vector<double>{0, 2, 4, 6, 8, 10, 12, 14, 16});

  const Config neg = Load("range_negative", OneTag("range: [-1, 1], width: 0.25"));
  CHECK(neg.axes[0].edges == std::vector<double>{-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1});

  for (const auto& [range, width, list] : std::vector<std::tuple<std::string, std::string, std::string>>{
           {"[-0.3, 0.3]", "0.1", "[-0.3, -0.2, -0.1, 0, 0.1, 0.2, 0.3]"},
           {"[0, 1]", "0.1", "[0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1]"},
           {"[-1, 1]", "0.2", "[-1, -0.8, -0.6, -0.4, -0.2, 0, 0.2, 0.4, 0.6, 0.8, 1]"}}) {
    CAPTURE(range);
    const TagAxis built = Load("range_decimal", OneTag("range: " + range + ", width: " + width)).axes.at(0);
    const TagAxis written = Load("range_as_list", OneTag("edges: " + list)).axes.at(0);
    REQUIRE(built.edges.size() == written.edges.size());
    for (std::size_t i = 0; i < built.edges.size(); ++i) {
      CAPTURE(i);
      CHECK(built.edges[i] == written.edges[i]);
      CHECK(built.Bin(written.edges[i]) == written.Bin(written.edges[i]));
      CHECK(built.Bin(written.edges[i]) == static_cast<int>(i) + 1);
    }
  }
}

TEST_CASE("bad range or width is an error") {
  CHECK_CONFIG_ERROR("range_uneven", OneTag("name: imp, range: [0, 10], width: 3"),
                     "tag 'imp'.width: 3 does not divide [0, 10] evenly");
  CHECK_CONFIG_ERROR("range_uneven_decimal", OneTag("range: [0, 1], width: 0.3"), "width: 0.3 does not divide [0, 1] evenly");
  const char* const bad_range = "tag 'b'.range: expected [lo, hi] with finite lo < hi";
  const char* const bad_width = "tag 'b'.width: expected a finite number > 0";
  CHECK_CONFIG_ERROR("range_equal", OneTag("range: [2, 2], width: 1"), bad_range);
  CHECK_CONFIG_ERROR("range_reversed", OneTag("range: [3, 1], width: 1"), bad_range);
  CHECK_CONFIG_ERROR("width_zero", OneTag("range: [0, 1], width: 0"), bad_width);
  CHECK_CONFIG_ERROR("width_negative", OneTag("range: [0, 1], width: -0.5"), bad_width);
  CHECK_CONFIG_ERROR("width_missing", OneTag("range: [0, 1]"), "tag 'b': needs 'width'");
  CHECK_CONFIG_ERROR("range_one", OneTag("range: [1], width: 1"), bad_range);
  CHECK_CONFIG_ERROR("range_three", OneTag("range: [0, 1, 2], width: 1"), bad_range);
  CHECK_CONFIG_ERROR("range_empty", OneTag("range: [], width: 1"), bad_range);
}

TEST_CASE("edges are taken as written") {
  const Config c = Load("edges_exact", OneTag("edges: [-3.5, 0, 0.1, 0.3, 2.75, 1e3]"));
  REQUIRE(c.axes.size() == 1);
  CHECK(c.axes[0].edges == std::vector<double>{-3.5, 0, 0.1, 0.3, 2.75, 1000});
}

TEST_CASE("bad edges name the edge and why") {
  CHECK_CONFIG_ERROR("edges_unsorted", OneTag("name: imp, edges: [0, 2, 1]"), "tag 'imp'.edges: edge 2 (1) is not above edge 1 (2) (line 3");
  CHECK_CONFIG_ERROR("edges_duplicate", OneTag("name: imp, edges: [0, 1, 1, 2]"), "tag 'imp'.edges: edge 2 (1) is not above edge 1 (1)");
  CHECK_CONFIG_ERROR("edges_nan", OneTag("name: imp, edges: [0, .nan, 2]"), "tag 'imp'.edges: edge 1 (nan) is not finite");
  CHECK_CONFIG_ERROR("edges_inf", OneTag("name: imp, edges: [0, 1, .inf]"), "tag 'imp'.edges: edge 2 (inf) is not finite");
  CHECK_CONFIG_ERROR("edges_minus_inf", OneTag("name: imp, edges: [-.inf, 0, 1]"), "tag 'imp'.edges: edge 0 (-inf) is not finite");
  CHECK_CONFIG_ERROR("edges_one", OneTag("name: imp, edges: [1]"), "tag 'imp'.edges: needs at least 2 edges");
  CHECK_CONFIG_ERROR("edges_empty", OneTag("name: imp, edges: []"), "tag 'imp'.edges: needs at least 2 edges");
}

TEST_CASE("TagAxis::Bin puts edges in the upper bin and NaN in overflow") {
  const Config c = Load("bin", OneTag("edges: [0, 1, 2]"));
  TagAxis axis = c.axes.at(0);
  axis.type = AnalysisTree::Types::kDouble;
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
  std::string tags = "input: {tree: rTree}\ntags:\n";
  for (int i = 0; i < 9; ++i)
    tags += "  - {name: t" + std::to_string(i) + ", branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK(Load("nine_tags", tags).axes.size() == 9);
  tags += "  - {name: t9, branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK_CONFIG_ERROR("ten_tags", tags, "no more than 9 tags");
}

TEST_CASE("at most 98 bins per tag") {
  CHECK(Load("edges_98", OneTag("edges: " + EdgeList(99))).axes.at(0).edges.size() == 99);
  CHECK_CONFIG_ERROR("edges_99", OneTag("name: imp, edges: " + EdgeList(100)),
                     "tag 'imp'.edges: 99 bins, at most 98 fit in a 2-digit tag");
  CHECK(Load("range_98", OneTag("range: [0, 9.8], width: 0.1")).axes.at(0).edges.size() == 99);
  CHECK_CONFIG_ERROR("range_99", OneTag("name: imp, range: [0, 99], width: 1"), "tag 'imp'.range: 99 bins");
}

TEST_CASE("empty values name the key") {
  const std::string tag = "\n  - {name: x, branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK_CONFIG_ERROR("null_dir", "input: {tree: rTree}\noutput:\n  dir:\ntags:" + tag, "output.dir: no value (line 4");
  CHECK_CONFIG_ERROR("tilde_tree", "input:\n  tree: ~\ntags:" + tag, "input.tree: no value (line 2");
  CHECK_CONFIG_ERROR("empty_tree", "input: {tree: \"\"}\ntags:" + tag, "input.tree: no value");
  CHECK_CONFIG_ERROR("null_filelist", "input: {tree: rTree, filelist: }\ntags:" + tag, "input.filelist: no value");
  CHECK_CONFIG_ERROR("empty_filelist", "input: {tree: rTree, filelist: \"\"}\ntags:" + tag, "input.filelist: no value");
  CHECK_CONFIG_ERROR("empty_dir", "input: {tree: rTree}\noutput: {dir: ''}\ntags:" + tag, "output.dir: no value");
  CHECK_CONFIG_ERROR("null_output", "input: {tree: rTree}\noutput:\ntags:" + tag, "output: no value");
  const std::string head = "input: {tree: rTree}\ntags:\n  - {name: x, ";
  CHECK_CONFIG_ERROR("null_branch", head + "branch: , field: b, edges: [0, 1]}\n", "tag 'x'.branch: no value");
  CHECK_CONFIG_ERROR("null_field", head + "branch: S, field: ~, edges: [0, 1]}\n", "tag 'x'.field: no value");
  CHECK_CONFIG_ERROR("null_name", "input: {tree: rTree}\ntags:\n  - {name: , branch: S, field: b, edges: [0, 1]}\n",
                     "tag 'b'.name: no value");
  CHECK_CONFIG_ERROR("empty_name", OneTag("name: \"\", edges: [0, 1]"), "tag 'b'.name: no value");
  CHECK_CONFIG_ERROR("empty_branch", head + "branch: \"\", field: b, edges: [0, 1]}\n", "tag 'x'.branch: no value");
  CHECK_CONFIG_ERROR("empty_field", head + "branch: S, field: '', edges: [0, 1]}\n", "tag 'x'.field: no value");
  CHECK_CONFIG_ERROR("null_edges", OneTag("name: x, edges: "), "tag 'x'.edges: no value");
  CHECK_CONFIG_ERROR("null_range", OneTag("name: x, range: ~, width: 1"), "tag 'x'.range: no value");
  CHECK_CONFIG_ERROR("null_width", OneTag("name: x, range: [0, 1], width: "), "tag 'x'.width: no value");
  CHECK(Load("name_default", OneTag("edges: [0, 1]")).axes.at(0).name == "b");
}

TEST_CASE("duplicate keys are errors with their line") {
  const std::string tag = "  - {name: a, branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK_CONFIG_ERROR("dup_tags", "input: {tree: rTree}\ntags:\n" + tag + "tags:\n" + tag, "duplicate key 'tags' (line 4");
  CHECK_CONFIG_ERROR("dup_input", "input: {tree: a}\ninput: {tree: b}\ntags:\n" + tag, "duplicate key 'input' (line 2");
  CHECK_CONFIG_ERROR("dup_in_tag", OneTag("name: a, name: z, edges: [0, 1]"), "duplicate key 'name' (line 3");
  CHECK_CONFIG_ERROR("dup_in_input", "input: {tree: a, tree: b}\ntags:\n" + tag, "duplicate key 'tree' (line 1");
}

TEST_CASE("unknown keys and wrong shapes outside tags are errors") {
  const std::string tags = "tags:\n  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK_CONFIG_ERROR("top_typo", "input: {tree: rTree}\ninputs: 3\n" + tags, "unknown key 'inputs' (allowed: input, output, tags)");
  CHECK_CONFIG_ERROR("input_typo", "input: {tree: rTree, file_list: x}\n" + tags,
                     "input: unknown key 'file_list' (allowed: tree, filelist)");
  CHECK_CONFIG_ERROR("output_typo", "input: {tree: rTree}\noutput: {directory: out}\n" + tags,
                     "output: unknown key 'directory' (allowed: dir)");
  CHECK_CONFIG_ERROR("input_scalar", "input: rTree\n" + tags, "input: expected a map {tree, filelist} (line 1");
  CHECK_CONFIG_ERROR("input_list", "input: [rTree]\n" + tags, "input: expected a map {tree, filelist}");
  CHECK_CONFIG_ERROR("output_scalar", "input: {tree: rTree}\noutput: out\n" + tags, "output: expected a map {dir}");
  CHECK_CONFIG_ERROR("tree_list", "input: {tree: [a, b]}\n" + tags, "input.tree: expected text");
}

TEST_CASE("input.tree is required") {
  const std::string tags = "tags:\n  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK_CONFIG_ERROR("tree_missing", tags, "input: needs 'tree'");
  CHECK_CONFIG_ERROR("tree_missing_with_input", "input: {filelist: f.list}\n" + tags, "input: needs 'tree' (line 1");
}

TEST_CASE("bin count is checked before the edges are built") {
  CHECK_CONFIG_ERROR("wrap", OneTag("name: imp, range: [0, 4294967301], width: 1"), "tag 'imp'.range: 4294967301 bins, at most 98");
  CHECK_CONFIG_ERROR("huge", OneTag("name: imp, range: [0, 1e12], width: 1"), "tag 'imp'.range: 1000000000000 bins");
  CHECK_CONFIG_ERROR("tiny", OneTag("name: imp, range: [0, 1], width: 1e-8"), "tag 'imp'.range: 100000000 bins");
  CHECK_CONFIG_ERROR("just_over", OneTag("name: imp, range: [0, 9.9], width: 0.1"), "tag 'imp'.range: 99 bins");
}

TEST_CASE("wrong value types name the path down to the list item, and the line") {
  CHECK_CONFIG_ERROR("name_list", OneTag("name: [a], edges: [0, 1]"), "tag 'b'.name: expected text (line 3, column");
  CHECK_CONFIG_ERROR("edges_scalar", OneTag("name: x, edges: 5"), "tag 'x'.edges: expected a list of numbers (line 3");
  CHECK_CONFIG_ERROR("edges_map", OneTag("name: x, edges: {a: 1}"), "tag 'x'.edges: expected a list of numbers");
  CHECK_CONFIG_ERROR("edges_word", OneTag("name: x, edges: [0, abc]"), "tag 'x'.edges[1]: 'abc' is not a number (line 3");
  CHECK_CONFIG_ERROR("edges_nested", OneTag("name: x, edges: [[0], [1]]"), "tag 'x'.edges[0]: expected a number");
  CHECK_CONFIG_ERROR("width_list", OneTag("name: x, range: [0, 1], width: [1]"), "tag 'x'.width: expected a number (line 3");
  CHECK_CONFIG_ERROR("width_word", OneTag("name: x, range: [0, 1], width: abc"), "tag 'x'.width: 'abc' is not a number");
  CHECK_CONFIG_ERROR("width_nan", OneTag("name: x, range: [0, 1], width: .nan"), "tag 'x'.width: expected a finite number > 0");
  CHECK_CONFIG_ERROR("width_inf", OneTag("name: x, range: [0, 1], width: .inf"), "tag 'x'.width: expected a finite number > 0");
  CHECK_CONFIG_ERROR("range_inf", OneTag("name: x, range: [0, .inf], width: 1"), "tag 'x'.range: expected [lo, hi] with finite lo < hi");
  CHECK_CONFIG_ERROR("range_nan", OneTag("name: x, range: [.nan, 1], width: 1"), "tag 'x'.range: expected [lo, hi] with finite lo < hi");
}

TEST_CASE("a leading ~ in output.dir and input.filelist is the home directory") {
  const std::string home = std::getenv("HOME");
  const Config c = Load("tilde", "input: {tree: rTree, filelist: ~/files.list}\noutput: {dir: ~/tagout}\n"
                                 "tags:\n  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n");
  CHECK(c.filelist == home + "/files.list");
  CHECK(c.output_dir == home + "/tagout");
  const Config other = Load("tilde_inside", "input: {tree: rTree, filelist: a~/f}\noutput: {dir: ~user/x}\n"
                                            "tags:\n  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n");
  CHECK(other.filelist == "a~/f");
  CHECK(other.output_dir == "~user/x");
}

TEST_CASE("TagAxis::Bin compares float fields in float precision") {
  TagAxis axis;
  axis.edges = {0, 0.7, 1};
  axis.type = AnalysisTree::Types::kFloat;
  CHECK(axis.Bin(0.7f) == 2);
  CHECK(axis.Bin(std::nextafter(0.7f, 0.f)) == 1);
  CHECK(axis.Bin(0.f) == 1);
  CHECK(axis.Bin(1.f) == 3);
  CHECK(axis.Bin(std::nanf("")) == 3);
  axis.type = AnalysisTree::Types::kDouble;
  CHECK(axis.Bin(0.7f) == 1);
  CHECK(axis.Bin(0.7) == 2);
  CHECK(axis.Bin(std::nan("")) == 3);
}
