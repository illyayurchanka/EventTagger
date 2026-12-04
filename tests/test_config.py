import os

import numpy as np

from support import *

INPUT = "input: {tree: rTree}\n"
ONE_TAG = "  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n"
NAMED_TAG = "  - {name: x, branch: SimEventHeader, field: b, edges: [0, 1]}\n"
TAG_X = "input: {tree: rTree}\ntags:\n  - {name: x, "
BAD_RANGE = "expected [lo, hi] with finite lo < hi"
BAD_WIDTH = "expected a finite number > 0"


def one_tag(body):
    return INPUT + "tags:\n  - {branch: SimEventHeader, field: b, " + body + "}\n"


def edge_list(n_edges):
    return "[" + ", ".join(str(i) for i in range(n_edges)) + "]"


def many_tags(n):
    return INPUT + "tags:\n" + "".join(
        f"  - {{name: t{i}, branch: SimEventHeader, field: b, edges: [0, 1]}}\n" for i in range(n))


def edges(config, axis=0):
    return list(config.axes[axis].edges)


def float32(x):
    return float(np.float32(x))


def test_comments_are_ignored_everywhere(tmp_path):
    config = read_config(tmp_path,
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
                         "    width: 50\n")
    assert config.tree == "rTree"
    assert config.axes.size() == 2
    assert config.axes[0].name == "imp"
    assert edges(config, 0) == [0, 2, 16]
    assert config.axes[1].name == "mult"
    assert config.axes[1].field == "M"
    assert edges(config, 1) == [0, 50, 100]


@pytest.mark.parametrize("yaml, message", [
    (INPUT, "needs 'tags'"),
    (INPUT + "tags: []\n", "tags: needs at least one tag"),
    (INPUT + "tags: {branch: SimEventHeader, field: b}\n", "tags: expected a list"),
    (INPUT + "tags: b\n", "tags: expected a list"),
])
def test_tags_list_is_required(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml)


@pytest.mark.parametrize("yaml, message", [
    (INPUT + "tags:\n  - b\n", "tags[0]: expected a map {name, branch, field, edges, range, width} (line 3"),
    (INPUT + "tags:\n  - [SimEventHeader, b]\n", "tags[0]: expected a map"),
    (INPUT + "tags:\n  - {field: b, edges: [0, 1]}\n", "tag 'b': needs 'branch'"),
    (INPUT + "tags:\n  - {branch: SimEventHeader, edges: [0, 1]}\n", "tags[0]: needs 'field'"),
])
def test_every_tag_entry_is_a_map_with_branch_and_field_named_by_name_field_or_position(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml)


@pytest.mark.parametrize("yaml, message", [
    (one_tag("edges: [0, 1], bins: 4"), "unknown key 'bins'"),
    (INPUT + "tags:\n"
             "  - {name: x, branch: SimEventHeader, field: b, edges: [0, 1]}\n"
             "  - {name: x, branch: SimEventHeader, field: psi, edges: [0, 1]}\n", "duplicate tag name 'x'"),
    (INPUT + "tags:\n"
             "  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n"
             "  - {branch: RecEventHeader, field: b, edges: [0, 1]}\n", "duplicate tag name 'b'"),
])
def test_unknown_keys_and_duplicate_names_are_errors(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml)


def test_a_tag_needs_edges_or_range(tmp_path):
    with raises("tag 'imp': needs 'edges', or 'range' and 'width'"):
        read_config(tmp_path, one_tag("name: imp"))


def test_a_missing_config_file_is_named_in_the_error(tmp_path):
    missing = str(tmp_path / "nothing.yaml")
    with raises(missing):
        cpp.ReadConfig(missing)


def test_a_broken_yaml_file_is_named_in_the_error(tmp_path):
    broken = write(tmp_path / "broken.yaml", "tags: [ {branch: SimEventHeader\n")
    with raises(broken):
        cpp.ReadConfig(broken)


def test_name_defaults_to_field(tmp_path):
    config = read_config(tmp_path, one_tag("edges: [0, 1]"))
    assert config.axes.size() == 1
    assert config.axes[0].name == "b"
    assert config.axes[0].branch == "SimEventHeader"
    assert config.axes[0].field == "b"


def test_input_and_output_are_read(tmp_path):
    config = read_config(tmp_path, "input: {tree: rTree, filelist: files.list}\noutput: {dir: out}\ntags:\n" + ONE_TAG)
    assert config.tree == "rTree"
    assert config.filelist == "files.list"
    assert config.output_dir == "out"


def test_filelist_and_output_dir_default_to_empty(tmp_path):
    config = read_config(tmp_path, one_tag("edges: [0, 1]"))
    assert config.tree == "rTree"
    assert config.filelist == ""
    assert config.output_dir == ""


def test_an_empty_output_map_leaves_output_dir_empty(tmp_path):
    config = read_config(tmp_path, "input: {tree: rTree, filelist: f.list}\noutput: {}\ntags:\n" + ONE_TAG)
    assert config.filelist == "f.list"
    assert config.output_dir == ""


def test_range_and_width_give_exact_edges(tmp_path):
    config = read_config(tmp_path, one_tag("range: [0, 16], width: 2"))
    assert config.axes.size() == 1
    assert edges(config) == [0, 2, 4, 6, 8, 10, 12, 14, 16]


def test_range_and_width_give_exact_negative_edges(tmp_path):
    config = read_config(tmp_path, one_tag("range: [-1, 1], width: 0.25"))
    assert edges(config) == [-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1]


@pytest.mark.parametrize("range_, width, written", [
    ("[-0.3, 0.3]", "0.1", "[-0.3, -0.2, -0.1, 0, 0.1, 0.2, 0.3]"),
    ("[0, 1]", "0.1", "[0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1]"),
    ("[-1, 1]", "0.2", "[-1, -0.8, -0.6, -0.4, -0.2, 0, 0.2, 0.4, 0.6, 0.8, 1]"),
])
def test_decimal_range_and_width_give_the_same_edges_as_the_written_list(tmp_path, range_, width, written):
    built_config = read_config(tmp_path, one_tag(f"range: {range_}, width: {width}"))
    listed_config = read_config(tmp_path, one_tag(f"edges: {written}"))
    built = built_config.axes.at(0)
    listed = listed_config.axes.at(0)
    assert built.edges.size() == listed.edges.size()
    for i, edge in enumerate(listed.edges):
        assert built.edges[i] == edge
        assert built.Bin(edge) == listed.Bin(edge)
        assert built.Bin(edge) == i + 1


@pytest.mark.parametrize("body, message", [
    ("name: imp, range: [0, 10], width: 3", "tag 'imp'.width: 3 does not divide [0, 10] evenly"),
    ("range: [0, 1], width: 0.3", "width: 0.3 does not divide [0, 1] evenly"),
    ("range: [2, 2], width: 1", "tag 'b'.range: " + BAD_RANGE),
    ("range: [3, 1], width: 1", "tag 'b'.range: " + BAD_RANGE),
    ("range: [0, 1], width: 0", "tag 'b'.width: " + BAD_WIDTH),
    ("range: [0, 1], width: -0.5", "tag 'b'.width: " + BAD_WIDTH),
    ("range: [0, 1]", "tag 'b': needs 'width'"),
    ("range: [1], width: 1", "tag 'b'.range: " + BAD_RANGE),
    ("range: [0, 1, 2], width: 1", "tag 'b'.range: " + BAD_RANGE),
    ("range: [], width: 1", "tag 'b'.range: " + BAD_RANGE),
])
def test_bad_range_or_width_is_an_error(tmp_path, body, message):
    with raises(message):
        read_config(tmp_path, one_tag(body))


def test_edges_are_taken_as_written(tmp_path):
    config = read_config(tmp_path, one_tag("edges: [-3.5, 0, 0.1, 0.3, 2.75, 1e3]"))
    assert config.axes.size() == 1
    assert edges(config) == [-3.5, 0, 0.1, 0.3, 2.75, 1000]


@pytest.mark.parametrize("edge_list_, message", [
    ("[0, 2, 1]", "tag 'imp'.edges: edge 2 (1) is not above edge 1 (2) (line 3"),
    ("[0, 1, 1, 2]", "tag 'imp'.edges: edge 2 (1) is not above edge 1 (1)"),
    ("[0, .nan, 2]", "tag 'imp'.edges: edge 1 (nan) is not finite"),
    ("[0, 1, .inf]", "tag 'imp'.edges: edge 2 (inf) is not finite"),
    ("[-.inf, 0, 1]", "tag 'imp'.edges: edge 0 (-inf) is not finite"),
    ("[1]", "tag 'imp'.edges: needs at least 2 edges"),
    ("[]", "tag 'imp'.edges: needs at least 2 edges"),
])
def test_bad_edges_name_the_edge_and_why(tmp_path, edge_list_, message):
    with raises(message):
        read_config(tmp_path, one_tag(f"name: imp, edges: {edge_list_}"))


@pytest.mark.parametrize("x, bin_", [
    (-math.inf, 0),
    (-0.5, 0),
    (math.nextafter(0., -1.), 0),
    (0, 1),
    (0.5, 1),
    (1, 2),
    (math.nextafter(2., 0.), 2),
    (2, 3),
    (5, 3),
    (math.inf, 3),
    (NAN, 3),
])
def test_bin_puts_edges_in_the_upper_bin_and_nan_in_overflow(tmp_path, x, bin_):
    config = read_config(tmp_path, one_tag("edges: [0, 1, 2]"))
    axis = config.axes.at(0)
    axis.type = AT.Types.kDouble
    assert axis.Bin(x) == bin_


def test_nine_tags_are_allowed(tmp_path):
    config = read_config(tmp_path, many_tags(9))
    assert config.axes.size() == 9


def test_ten_tags_are_too_many(tmp_path):
    with raises("no more than 9 tags"):
        read_config(tmp_path, many_tags(10))


def test_98_bins_from_edges_are_allowed(tmp_path):
    config = read_config(tmp_path, one_tag("edges: " + edge_list(99)))
    assert config.axes.at(0).edges.size() == 99


def test_99_bins_from_edges_are_too_many(tmp_path):
    with raises("tag 'imp'.edges: 99 bins, at most 98 fit in a 2-digit tag"):
        read_config(tmp_path, one_tag("name: imp, edges: " + edge_list(100)))


def test_98_bins_from_a_range_are_allowed(tmp_path):
    config = read_config(tmp_path, one_tag("range: [0, 9.8], width: 0.1"))
    assert config.axes.at(0).edges.size() == 99


def test_99_bins_from_a_range_are_too_many(tmp_path):
    with raises("tag 'imp'.range: 99 bins"):
        read_config(tmp_path, one_tag("name: imp, range: [0, 99], width: 1"))


@pytest.mark.parametrize("yaml, message", [
    (INPUT + "output:\n  dir:\ntags:\n" + NAMED_TAG, "output.dir: no value (line 4"),
    ("input:\n  tree: ~\ntags:\n" + NAMED_TAG, "input.tree: no value (line 2"),
    ("input: {tree: \"\"}\ntags:\n" + NAMED_TAG, "input.tree: no value"),
    ("input: {tree: rTree, filelist: }\ntags:\n" + NAMED_TAG, "input.filelist: no value"),
    ("input: {tree: rTree, filelist: \"\"}\ntags:\n" + NAMED_TAG, "input.filelist: no value"),
    (INPUT + "output: {dir: ''}\ntags:\n" + NAMED_TAG, "output.dir: no value"),
    (INPUT + "output:\ntags:\n" + NAMED_TAG, "output: no value"),
    (TAG_X + "branch: , field: b, edges: [0, 1]}\n", "tag 'x'.branch: no value"),
    (TAG_X + "branch: S, field: ~, edges: [0, 1]}\n", "tag 'x'.field: no value"),
    (INPUT + "tags:\n  - {name: , branch: S, field: b, edges: [0, 1]}\n", "tag 'b'.name: no value"),
    (one_tag("name: \"\", edges: [0, 1]"), "tag 'b'.name: no value"),
    (TAG_X + "branch: \"\", field: b, edges: [0, 1]}\n", "tag 'x'.branch: no value"),
    (TAG_X + "branch: S, field: '', edges: [0, 1]}\n", "tag 'x'.field: no value"),
    (one_tag("name: x, edges: "), "tag 'x'.edges: no value"),
    (one_tag("name: x, range: ~, width: 1"), "tag 'x'.range: no value"),
    (one_tag("name: x, range: [0, 1], width: "), "tag 'x'.width: no value"),
])
def test_empty_values_name_the_key(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml)


def test_a_missing_name_is_not_an_empty_value(tmp_path):
    config = read_config(tmp_path, one_tag("edges: [0, 1]"))
    assert config.axes.at(0).name == "b"


@pytest.mark.parametrize("yaml, message", [
    (INPUT + "tags:\n" + NAMED_TAG + "tags:\n" + NAMED_TAG, "duplicate key 'tags' (line 4"),
    ("input: {tree: a}\ninput: {tree: b}\ntags:\n" + NAMED_TAG, "duplicate key 'input' (line 2"),
    (one_tag("name: a, name: z, edges: [0, 1]"), "duplicate key 'name' (line 3"),
    ("input: {tree: a, tree: b}\ntags:\n" + NAMED_TAG, "duplicate key 'tree' (line 1"),
])
def test_duplicate_keys_are_errors_with_their_line(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml)


@pytest.mark.parametrize("yaml, message", [
    (INPUT + "inputs: 3\n", "unknown key 'inputs' (allowed: input, output, tags)"),
    ("input: {tree: rTree, file_list: x}\n", "input: unknown key 'file_list' (allowed: tree, filelist)"),
    (INPUT + "output: {directory: out}\n", "output: unknown key 'directory' (allowed: dir)"),
    ("input: rTree\n", "input: expected a map {tree, filelist} (line 1"),
    ("input: [rTree]\n", "input: expected a map {tree, filelist}"),
    (INPUT + "output: out\n", "output: expected a map {dir}"),
    ("input: {tree: [a, b]}\n", "input.tree: expected text"),
])
def test_unknown_keys_and_wrong_shapes_outside_tags_are_errors(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml + "tags:\n" + ONE_TAG)


@pytest.mark.parametrize("input_, message", [
    ("", "input: needs 'tree'"),
    ("input: {filelist: f.list}\n", "input: needs 'tree' (line 1"),
])
def test_input_tree_is_required(tmp_path, input_, message):
    with raises(message):
        read_config(tmp_path, input_ + "tags:\n" + ONE_TAG)


@pytest.mark.parametrize("range_, width, message", [
    ("[0, 4294967301]", "1", "tag 'imp'.range: 4294967301 bins, at most 98"),
    ("[0, 1e12]", "1", "tag 'imp'.range: 1000000000000 bins"),
    ("[0, 1]", "1e-8", "tag 'imp'.range: 100000000 bins"),
    ("[0, 9.9]", "0.1", "tag 'imp'.range: 99 bins"),
])
def test_bin_count_is_checked_before_the_edges_are_built(tmp_path, range_, width, message):
    with raises(message):
        read_config(tmp_path, one_tag(f"name: imp, range: {range_}, width: {width}"))


@pytest.mark.parametrize("body, message", [
    ("name: [a], edges: [0, 1]", "tag 'b'.name: expected text (line 3, column"),
    ("name: x, edges: 5", "tag 'x'.edges: expected a list of numbers (line 3"),
    ("name: x, edges: {a: 1}", "tag 'x'.edges: expected a list of numbers"),
    ("name: x, edges: [0, abc]", "tag 'x'.edges[1]: 'abc' is not a number (line 3"),
    ("name: x, edges: [[0], [1]]", "tag 'x'.edges[0]: expected a number"),
    ("name: x, range: [0, 1], width: [1]", "tag 'x'.width: expected a number (line 3"),
    ("name: x, range: [0, 1], width: abc", "tag 'x'.width: 'abc' is not a number"),
    ("name: x, range: [0, 1], width: .nan", "tag 'x'.width: " + BAD_WIDTH),
    ("name: x, range: [0, 1], width: .inf", "tag 'x'.width: " + BAD_WIDTH),
    ("name: x, range: [0, .inf], width: 1", "tag 'x'.range: " + BAD_RANGE),
    ("name: x, range: [.nan, 1], width: 1", "tag 'x'.range: " + BAD_RANGE),
])
def test_wrong_value_types_name_the_path_down_to_the_list_item_and_the_line(tmp_path, body, message):
    with raises(message):
        read_config(tmp_path, one_tag(body))


@pytest.mark.parametrize("body", [
    "name: x, edges: [0, 1], range: [0, 50], width: 1",
    "name: x, edges: [0, 1], range: [0, 50]",
    "name: x, edges: [0, 1], width: 1",
])
def test_edges_together_with_range_or_width_names_the_tag_and_refuses(tmp_path, body):
    with raises("tag 'x': needs 'edges' or 'range' and 'width', not both"):
        read_config(tmp_path, one_tag(body))


def test_a_leading_tilde_in_output_dir_and_input_filelist_is_the_home_directory(tmp_path):
    home = os.environ["HOME"]
    config = read_config(tmp_path, "input: {tree: rTree, filelist: ~/files.list}\noutput: {dir: ~/tagout}\ntags:\n" + ONE_TAG)
    assert config.filelist == home + "/files.list"
    assert config.output_dir == home + "/tagout"


def test_a_tilde_that_is_not_leading_or_not_alone_is_kept(tmp_path):
    config = read_config(tmp_path, "input: {tree: rTree, filelist: a~/f}\noutput: {dir: ~user/x}\ntags:\n" + ONE_TAG)
    assert config.filelist == "a~/f"
    assert config.output_dir == "~user/x"


def test_bin_compares_every_field_type_in_double_against_the_configured_edges():
    axis = cpp.TagAxis()
    axis.edges = cpp.std.vector["double"]([0, 0.7, 1])
    below = float(np.nextafter(np.float32(0.7), np.float32(0)))
    for kind in (AT.Types.kFloat, AT.Types.kDouble, AT.Types.kInteger, AT.Types.kBool):
        axis.type = kind
        assert axis.Bin(float32(0.7)) == 1
        assert axis.Bin(below) == 1
        assert axis.Bin(0.7) == 2
        assert axis.Bin(0) == 1
        assert axis.Bin(1) == 3
        assert axis.Bin(NAN) == 3
