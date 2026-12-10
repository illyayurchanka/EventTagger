from support import *


@pytest.fixture
def config(tmp_path):
    return read_config(tmp_path, "input: {tree: rTree}\n" + SAMPLE_AXES)


@pytest.mark.parametrize("tag", [0, 10203, 90503])
def test_an_empty_filter_passes_every_tag(config, tag):
    assert cpp.TagFilter(config).Pass(tag)


@pytest.mark.parametrize("tag, passes", [
    (10203, True),
    (10303, True),
    (20304, False),
    (10202, True),
    (30205, False),
])
def test_near_passes_the_tags_within_the_distance_of_the_center(config, tag, passes):
    assert cpp.TagFilter(config).Near("010203", 1.).Pass(tag) == passes


@pytest.mark.parametrize("tag, passes", [
    (10203, False),
    (20203, True),
    (40203, True),
    (50203, False),
    (30000, True),
])
def test_bin_range_passes_the_tags_with_the_axis_bin_inside_the_inclusive_range(config, tag, passes):
    assert cpp.TagFilter(config).BinRange("b", 2, 4).Pass(tag) == passes


def test_bin_range_includes_underflow_and_overflow_bins(config):
    only_flows = cpp.TagFilter(config).BinRange("M", 0, 0)
    assert only_flows.Pass(10001)
    assert not only_flows.Pass(10101)
    assert cpp.TagFilter(config).BinRange("M", 5, 5).Pass(10501)


@pytest.mark.parametrize("tag, passes", [
    (20202, True),
    (20302, False),
    (30202, False),
    (10202, True),
    (10102, False),
])
def test_all_cuts_must_pass(config, tag, passes):
    cut = cpp.TagFilter(config).BinRange("b", 1, 2).BinRange("M", 2, 2).Near("020202", 1.)
    assert cut.Pass(tag) == passes


def test_the_filter_keeps_its_own_copy_of_the_config(tmp_path):
    cut = cpp.TagFilter(read_config(tmp_path, "input: {tree: rTree}\n" + SAMPLE_AXES)).BinRange("trig", 1, 1)
    assert cut.Pass(10101)
    assert not cut.Pass(10102)


def test_pass_rejects_a_tag_with_more_axes_than_the_config(config):
    with raises("has more than 3 axes"):
        cpp.TagFilter(config).Pass(1010101)


@pytest.mark.parametrize("lo, hi", [(-1, 2), (3, 2), (0, 10)])
def test_bin_range_rejects_a_range_outside_underflow_to_overflow(config, lo, hi):
    with raises("axis 'b': bin range"):
        cpp.TagFilter(config).BinRange("b", lo, hi)


def test_bin_range_rejects_an_unknown_axis_and_lists_the_known_ones(config):
    with raises("no axis 'psi' in the config, it has: b, M, trig"):
        cpp.TagFilter(config).BinRange("psi", 1, 2)


@pytest.mark.parametrize("center, distance, message", [
    ("0102", 1., "the config's 3 axes need exactly 6"),
    ("011003", 1., "above its overflow bin"),
    ("010203", -1., "must be a number >= 0"),
])
def test_near_rejects_a_bad_center_or_distance(config, center, distance, message):
    with raises(message):
        cpp.TagFilter(config).Near(center, distance)
