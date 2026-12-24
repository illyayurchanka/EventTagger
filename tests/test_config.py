import os

import numpy as np

from support import *

INPUT = "input: {tree: rTree}\n"
ONE_TAG = "  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n"
NAMED_TAG = "  - {name: x, branch: SimEventHeader, field: b, edges: [0, 1]}\n"
BAD_RANGE = "expected [lo, hi] with lo < hi"
BAD_WIDTH = "expected a number > 0"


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


@pytest.mark.parametrize("yaml, message", [
    (INPUT, "config: needs 'tags'"),
    (INPUT + "tags: []\n", "tags: expected a non-empty list"),
    (INPUT + "tags: {branch: SimEventHeader, field: b}\n", "tags: expected a non-empty list"),
    (INPUT + "tags: b\n", "tags: expected a non-empty list"),
])
def test_tags_list_is_required(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml)


@pytest.mark.parametrize("yaml, message", [
    (INPUT + "tags:\n  - b\n", "tags[0]: expected a map"),
    (INPUT + "tags:\n  - [SimEventHeader, b]\n", "tags[0]: expected a map"),
    (INPUT + "tags:\n  - {field: b, edges: [0, 1]}\n", "tags[0]: needs 'branch'"),
    (INPUT + "tags:\n" + NAMED_TAG + "  - {branch: SimEventHeader, edges: [0, 1]}\n", "tags[1]: needs 'field'"),
])
def test_every_tag_entry_is_a_map_with_branch_and_field_named_by_position(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml)


@pytest.mark.parametrize("yaml, message", [
    (one_tag("edges: [0, 1], bin: 4"), "tags[0]: unknown key 'bin'"),
    (INPUT + "tags:\n"
             "  - {name: x, branch: SimEventHeader, field: b, edges: [0, 1]}\n"
             "  - {name: x, branch: SimEventHeader, field: psi, edges: [0, 1]}\n", "tags[1]: duplicate tag name 'x'"),
    (INPUT + "tags:\n"
             "  - {branch: SimEventHeader, field: b, edges: [0, 1]}\n"
             "  - {branch: RecEventHeader, field: b, edges: [0, 1]}\n", "duplicate tag name 'b'"),
])
def test_unknown_keys_and_duplicate_names_are_errors(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml)


@pytest.mark.parametrize("body", ["name: imp", "n_bins: 4", "width: 2"])
def test_a_tag_needs_edges_or_range(tmp_path, body):
    with raises("tags[0]: needs 'edges', or 'range' with 'width' or 'n_bins'"):
        read_config(tmp_path, one_tag(body))


def test_a_missing_config_file_is_named_in_the_error(tmp_path):
    missing = str(tmp_path / "nothing.yaml")
    with raises(missing):
        cpp.ReadConfig(missing)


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
    ("range: [0, 10], width: 3", "tags[0].width: 3 does not divide [0, 10] evenly"),
    ("range: [0, 1], width: 0.3", "tags[0].width: 0.3 does not divide [0, 1] evenly"),
    ("range: [2, 2], width: 1", "tags[0].range: " + BAD_RANGE),
    ("range: [3, 1], width: 1", "tags[0].range: " + BAD_RANGE),
    ("range: [1], width: 1", "tags[0].range: " + BAD_RANGE),
    ("range: [0, 1, 2], width: 1", "tags[0].range: " + BAD_RANGE),
    ("range: [], width: 1", "tags[0].range: " + BAD_RANGE),
    ("range: [0, 1], width: 0", "tags[0].width: " + BAD_WIDTH),
    ("range: [0, 1], width: -0.5", "tags[0].width: " + BAD_WIDTH),
    ("range: [0, 1]", "tags[0]: 'range' needs exactly one of 'width' and 'n_bins'"),
    ("range: [0, 1], width: 0.5, n_bins: 2", "tags[0]: 'range' needs exactly one of 'width' and 'n_bins'"),
])
def test_bad_range_or_width_is_an_error(tmp_path, body, message):
    with raises(message):
        read_config(tmp_path, one_tag(body))


@pytest.mark.parametrize("range_, bins, written", [
    ("[0, 16]", 8, [0, 2, 4, 6, 8, 10, 12, 14, 16]),
    ("[0, 1]", 10, [0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1]),
    ("[-0.3, 0.3]", 6, [-0.3, -0.2, -0.1, 0, 0.1, 0.2, 0.3]),
    ("[-3, -1]", 4, [-3, -2.5, -2, -1.5, -1]),
    ("[0, 6.283185307179586]", 1, [0, 6.283185307179586]),
])
def test_range_and_bins_give_the_same_edges_as_the_written_list(tmp_path, range_, bins, written):
    assert edges(read_config(tmp_path, one_tag(f"range: {range_}, n_bins: {bins}"))) == written


def test_range_and_bins_keep_the_exact_last_edge_when_the_width_is_not_a_round_number(tmp_path):
    built = edges(read_config(tmp_path, one_tag("range: [0, 6.283185307179586], n_bins: 7")))
    assert len(built) == 8
    assert built[-1] == 6.283185307179586
    assert built == pytest.approx([i * 6.283185307179586 / 7 for i in range(8)], abs=1e-13)


def test_range_and_bins_equal_range_and_width(tmp_path):
    assert edges(read_config(tmp_path, one_tag("range: [0, 16], n_bins: 8"))) == \
        edges(read_config(tmp_path, one_tag("range: [0, 16], width: 2")))


@pytest.mark.parametrize("body, message", [
    ("range: [0, 1], n_bins: 0", "tags[0].n_bins: expected a whole number >= 1"),
    ("range: [0, 1], n_bins: -2", "tags[0].n_bins: expected a whole number >= 1"),
    ("range: [0, 1], n_bins: 2.5", "tags[0].n_bins: expected a whole number >= 1"),
    ("range: [0, 1], n_bins: .nan", "tags[0].n_bins: expected a whole number >= 1"),
    ("range: [0, 1], n_bins: abc", "tags[0].n_bins: yaml-cpp: error at line 3"),
    ("range: [0, 1], n_bins: ", "tags[0].n_bins: no value"),
    ("range: [0, 99], n_bins: 99", "tags[0].n_bins: 99 bins, at most 98 fit in a 2-digit tag"),
    ("range: [0, 1], n_bins: 1e12", "tags[0].n_bins: 1000000000000 bins, at most 98"),
    ("range: [1, 0], n_bins: 2", "tags[0].range: " + BAD_RANGE),
    ("range: [0, .inf], n_bins: 2", "tags[0].range: expected finite numbers"),
])
def test_bad_bins_is_an_error(tmp_path, body, message):
    with raises(message):
        read_config(tmp_path, one_tag(body))


def test_98_bins_from_range_and_bins_are_allowed(tmp_path):
    assert len(edges(read_config(tmp_path, one_tag("range: [0, 9.8], n_bins: 98")))) == 99


@pytest.mark.parametrize("body, norm", [("", 1), (", norm: 2", 2), (", norm: 0.25", 0.25)])
def test_norm_is_one_number_per_tag_and_defaults_to_1(tmp_path, body, norm):
    config = read_config(tmp_path, one_tag("edges: [0, 1, 2]" + body))
    assert config.axes[0].norm == norm
    assert edges(config) == [0, 1, 2]


@pytest.mark.parametrize("norm, message", [
    ("0", "expected a finite number > 0"),
    ("-1", "expected a finite number > 0"),
    (".nan", "expected a finite number > 0"),
    (".inf", "expected a finite number > 0"),
    ("abc", "yaml-cpp: error at line 3"),
    ("[1, 2]", "yaml-cpp: error at line 3"),
    ("", "no value"),
])
def test_bad_norm_is_an_error(tmp_path, norm, message):
    with raises("tags[0].norm: " + message):
        read_config(tmp_path, one_tag(f"edges: [0, 1, 2], norm: {norm}"))


def test_edges_are_taken_as_written(tmp_path):
    config = read_config(tmp_path, one_tag("edges: [-3.5, 0, 0.1, 0.3, 2.75, 1e3]"))
    assert config.axes.size() == 1
    assert edges(config) == [-3.5, 0, 0.1, 0.3, 2.75, 1000]


@pytest.mark.parametrize("edge_list_, message", [
    ("[0, 2, 1]", "tags[0].edges: edge 2 (1) is not above edge 1 (2)"),
    ("[0, 1, 1, 2]", "tags[0].edges: edge 2 (1) is not above edge 1 (1)"),
    ("[1]", "tags[0].edges: needs at least 2 edges"),
    ("[]", "tags[0].edges: needs at least 2 edges"),
])
def test_bad_edges_name_the_edge_and_why(tmp_path, edge_list_, message):
    with raises(message):
        read_config(tmp_path, one_tag(f"edges: {edge_list_}"))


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
    with raises("tags[0].edges: 99 bins, at most 98 fit in a 2-digit tag"):
        read_config(tmp_path, one_tag("edges: " + edge_list(100)))


def test_98_bins_from_a_range_are_allowed(tmp_path):
    config = read_config(tmp_path, one_tag("range: [0, 9.8], width: 0.1"))
    assert config.axes.at(0).edges.size() == 99


def test_99_bins_from_a_range_are_too_many(tmp_path):
    with raises("tags[0].range: 99 bins"):
        read_config(tmp_path, one_tag("range: [0, 99], width: 1"))


@pytest.mark.parametrize("yaml, message", [
    (INPUT + "inputs: 3\n", "config: unknown key 'inputs'"),
    ("input: {tree: rTree, file_list: x}\n", "input: unknown key 'file_list'"),
    (INPUT + "output: {directory: out}\n", "output: unknown key 'directory'"),
    ("input: rTree\n", "input: expected a map"),
    ("input: [rTree]\n", "input: expected a map"),
    (INPUT + "output: out\n", "output: expected a map"),
    ("input: {tree: [a, b]}\n", "input.tree: yaml-cpp: error at line 1"),
])
def test_unknown_keys_and_wrong_shapes_outside_tags_are_errors(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml + "tags:\n" + ONE_TAG)


@pytest.mark.parametrize("input_, message", [
    ("", "config: needs 'input'"),
    ("input: {filelist: f.list}\n", "input: needs 'tree'"),
])
def test_input_tree_is_required(tmp_path, input_, message):
    with raises(message):
        read_config(tmp_path, input_ + "tags:\n" + ONE_TAG)


@pytest.mark.parametrize("yaml, message", [
    ("input:\n  tree: ~\ntags:\n" + NAMED_TAG, "input.tree: no value"),
    ("input:\n  tree: \"\"\ntags:\n" + NAMED_TAG, "input.tree: no value"),
    (INPUT + "output:\n  dir:\ntags:\n" + NAMED_TAG, "output.dir: no value"),
    (one_tag("name: x, range: [0, 1], width: "), "tags[0].width: no value"),
])
def test_a_blank_value_is_an_error_not_the_text_null(tmp_path, yaml, message):
    with raises(message):
        read_config(tmp_path, yaml)


@pytest.mark.parametrize("range_, width, message", [
    ("[0, 1e12]", "1", "tags[0].range: 1000000000000 bins, at most 98"),
    ("[0, 9.9]", "0.1", "tags[0].range: 99 bins"),
])
def test_bin_count_is_checked_before_the_edges_are_built(tmp_path, range_, width, message):
    with raises(message):
        read_config(tmp_path, one_tag(f"range: {range_}, width: {width}"))


@pytest.mark.parametrize("body, message", [
    ("name: [a], edges: [0, 1]", "tags[0].name: yaml-cpp: error at line 3"),
    ("edges: 5", "tags[0].edges: yaml-cpp: error at line 3"),
    ("edges: [0, abc]", "tags[0].edges: yaml-cpp: error at line 3"),
    ("range: [0, 1], width: abc", "tags[0].width: yaml-cpp: error at line 3"),
])
def test_wrong_value_types_name_the_key_and_the_line(tmp_path, body, message):
    with raises(message):
        read_config(tmp_path, one_tag(body))


@pytest.mark.parametrize("body", [
    "name: x, edges: [0, 1], range: [0, 50], width: 1",
    "name: x, edges: [0, 1], range: [0, 50]",
    "name: x, edges: [0, 1], width: 1",
    "name: x, edges: [0, 1], n_bins: 1",
])
def test_edges_together_with_range_width_or_bins_names_the_tag_and_refuses(tmp_path, body):
    with raises("tags[0]: 'edges' excludes 'range', 'width' and 'n_bins'"):
        read_config(tmp_path, one_tag(body))


def test_a_leading_tilde_in_output_dir_and_input_filelist_is_the_home_directory(tmp_path):
    home = os.environ["HOME"]
    config = read_config(tmp_path, "input: {tree: rTree, filelist: ~/files.list}\noutput: {dir: ~/tagout}\ntags:\n" + ONE_TAG)
    assert config.filelist == home + "/files.list"
    assert config.output_dir == home + "/tagout"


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
