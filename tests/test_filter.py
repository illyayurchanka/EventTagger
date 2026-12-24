from support import *


@pytest.mark.parametrize("tag, passes", [
    (10203, True),
    (10303, True),
    (20304, False),
    (10202, True),
    (30205, False),
])
def test_near_passes_the_tags_within_the_distance_of_the_center(tag, passes):
    assert cpp.TagFilter("010203", 1.).Pass(tag) == passes


def test_a_distance_of_0_passes_only_the_center():
    cut = cpp.TagFilter("010203", 0.)
    assert cut.Pass(10203)
    assert not cut.Pass(10204)


def test_leading_zero_axes_count_like_any_other_bin():
    cut = cpp.TagFilter("000001", 1.)
    assert cut.Pass(1)
    assert cut.Pass(10001)
    assert not cut.Pass(10101)


def test_pass_rejects_a_tag_with_more_axes_than_the_center():
    with raises("tag 1010203 has more axes than the center '010203'"):
        cpp.TagFilter("010203", 1.).Pass(1010203)


@pytest.mark.parametrize("center, distance, message", [
    ("", 1., "tag '': 0 digits"),
    ("01020", 1., "tag '01020': 5 digits, needs two per axis"),
    ("01" * 10, 1., "20 digits"),
    ("01a203", 1., "only digits allowed"),
    ("010203", -1., "must be a number >= 0"),
])
def test_a_bad_center_or_distance_throws(center, distance, message):
    with raises(message):
        cpp.TagFilter(center, distance)


@pytest.mark.parametrize("tag, passes", [
    (10203, True),
    (19903, True),
    (10003, True),
    (10204, False),
    (29903, False),
])
def test_a_wildcard_axis_takes_any_bin(tag, passes):
    assert cpp.TagFilter("01--03", 0.).Pass(tag) == passes


@pytest.mark.parametrize("tag, distance2", [
    (10203, 0),
    (19903, 0),
    (29904, 2),
    (39905, 8),
])
def test_a_wildcard_axis_adds_nothing_to_the_distance(tag, distance2):
    assert cpp.TagFilter("01--03", 0.).Distance2(tag) == distance2


def test_a_center_of_only_wildcards_passes_every_tag():
    cut = cpp.TagFilter("------", 0.)
    assert cut.Pass(0)
    assert cut.Pass(999999)


def test_a_wildcard_center_is_shown_as_written():
    with raises("tag 1010203 has more axes than the center '01--03'"):
        cpp.TagFilter("01--03", 1.).Pass(1010203)


@pytest.mark.parametrize("center", ["0-0203", "-10203", "01--0-", "01---3"])
def test_a_wildcard_must_fill_a_whole_axis(center):
    with raises("only digits allowed (two digits per axis, -- for any bin)"):
        cpp.TagFilter(center, 1.)


def test_near_events_with_a_wildcard_center(tmp_path):
    path = write_tags(tmp_path / "evtag.sample.root", [10203, 19903, 10204, 20303])
    near = cpp.NearEvents(path, cpp.TagFilter("01--03", 0.))
    event = cpp.NearEvent()
    entries = []
    while near.Next(event):
        entries.append((event.entry, event.distance2))
    assert entries == [(0, 0), (1, 0)]


@pytest.mark.parametrize("tag, passes", [
    (40203, True),
    (30201, True),
    (50205, True),
    (40206, False),
    (60203, False),
    (40303, False),
])
def test_a_box_keeps_each_axis_within_its_width_of_the_center(tag, passes):
    assert cpp.TagFilter("040203", [1, 0, 2]).Pass(tag) == passes


def test_a_box_of_zero_widths_passes_only_the_center():
    cut = cpp.TagFilter("040203", [0, 0, 0])
    assert cut.Pass(40203)
    assert not cut.Pass(40204)


def test_a_box_ignores_wildcard_axes():
    cut = cpp.TagFilter("04--03", [1, 0, 0])
    assert cut.Pass(39903)
    assert not cut.Pass(39904)


def test_a_box_rejects_a_tag_with_more_axes_than_the_center():
    with raises("tag 1010203 has more axes than the center '010203'"):
        cpp.TagFilter("010203", [1, 1, 1]).Pass(1010203)


@pytest.mark.parametrize("widths, message", [
    ([1, 1], "TagFilter: 3 axes, 2 widths"),
    ([1, 1, 1, 1], "TagFilter: 3 axes, 4 widths"),
    ([1, -1, 1], "TagFilter: width -1 of axis 1: must be >= 0"),
])
def test_a_box_needs_one_non_negative_width_per_axis(widths, message):
    with raises(message):
        cpp.TagFilter("010203", widths)


def test_near_events_with_a_box_yields_the_events_inside_and_their_distance(tmp_path):
    path = write_tags(tmp_path / "evtag.sample.root", [40203, 50205, 40303, 60203])
    near = cpp.NearEvents(path, cpp.TagFilter("040203", [1, 0, 2]))
    event = cpp.NearEvent()
    entries = []
    while near.Next(event):
        entries.append((event.entry, event.distance2))
    assert entries == [(0, 0), (1, 5)]


@pytest.mark.parametrize("tag, center, distance2", [
    (10203, 10203, 0),
    (10203, 10303, 1),
    (10203, 20304, 3),
    (20304, 10203, 3),
    (10203, 30205, 8),
    (0, 10000, 1),
    (999999, 0, 3 * 99 * 99),
])
def test_distance2_is_the_squared_euclidean_distance_between_the_bin_indices(tag, center, distance2):
    assert cpp.TagFilter(center, 3, 0.).Distance2(tag) == distance2


@pytest.mark.parametrize("tag, center, distance, passes", [
    (10203, 10203, 0., True),
    (10203, 10303, 0., False),
    (10203, 30205, 2.9, True),
    (10203, 30205, 2.8, False),
])
def test_pass_compares_the_squared_distance_with_the_squared_limit(tag, center, distance, passes):
    assert cpp.TagFilter(center, 3, distance).Pass(tag) == passes


def test_a_distance_beyond_the_largest_possible_passes_every_tag():
    cut = cpp.TagFilter("99" * 9, 1e300)
    assert cut.Pass(0)
    assert cut.Distance2(0) == 9 * 99 * 99


@pytest.mark.parametrize("center, n_axes, message", [
    (10203, 0, "TagFilter: 0 axes, needs 1 to 9"),
    (10203, 10, "TagFilter: 10 axes, needs 1 to 9"),
    (1010203, 3, "tag 1010203 has more than 3 axes"),
])
def test_a_center_that_does_not_fit_its_axes_throws(center, n_axes, message):
    with raises(message):
        cpp.TagFilter(center, n_axes, 1.)


@pytest.mark.parametrize("distance", [0., 1.5])
def test_a_filter_accepts_zero_and_positive_distances(distance):
    cpp.TagFilter("010203", distance)


@pytest.mark.parametrize("distance, message", [
    (-1., "distance -1: must be a number >= 0"),
    (math.inf, "distance inf: must be a number >= 0"),
    (NAN, "distance nan: must be a number >= 0"),
])
def test_a_filter_rejects_negative_and_non_finite_distances(distance, message):
    with raises(message):
        cpp.TagFilter("010203", distance)


def normalised_filters(distance, norm):
    return [cpp.TagFilter("040203", distance, norm), cpp.TagFilter(40203, 3, distance, norm)]


@pytest.mark.parametrize("tag, distance2", [
    (40203, 0.),
    (50203, 0.25),
    (40303, 1.),
    (40205, 16.),
    (70005, 2.25 + 4. + 16.),
    (40200, 36.),
    (49903, 97. ** 2),
])
def test_a_norm_divides_the_bin_difference_of_its_axis(tag, distance2):
    for cut in normalised_filters(0., [2., 1., 0.5]):
        assert cut.Distance2(tag) == distance2


@pytest.mark.parametrize("tag, distance, passes", [
    (70203, 0.3, True),
    (70203, 0.29, False),
    (40204, 1.9, False),
    (40204, 2., True),
    (70303, 1., False),
    (70303, 1.05, True),
])
def test_pass_uses_the_normalised_distance(tag, distance, passes):
    for cut in normalised_filters(distance, [10., 1., 0.5]):
        assert cut.Pass(tag) == passes


@pytest.mark.parametrize("tag", [0, 40203, 50104, 70005, 999999])
def test_a_norm_of_ones_equals_no_norm(tag):
    for cut in normalised_filters(2., [1., 1., 1.]):
        assert cut.Distance2(tag) == cpp.TagFilter("040203", 2.).Distance2(tag)
        assert cut.Pass(tag) == cpp.TagFilter("040203", 2.).Pass(tag)


def test_a_wildcard_axis_ignores_its_norm():
    cut = cpp.TagFilter("04--03", 0.5, [2., 0.1, 1.])
    assert cut.Distance2(59903) == 0.25
    assert cut.Pass(59903)
    assert not cut.Pass(49904)


@pytest.mark.parametrize("norm, message", [
    ([], "TagFilter: 3 axes, 0 norms"),
    ([1., 1.], "TagFilter: 3 axes, 2 norms"),
    ([1., 1., 1., 1.], "TagFilter: 3 axes, 4 norms"),
    ([1., 0., 1.], "TagFilter: norm 0 of axis 1: must be a number > 0"),
    ([1., -2., 1.], "TagFilter: norm -2 of axis 1: must be a number > 0"),
    ([1., NAN, 1.], "TagFilter: norm nan of axis 1: must be a number > 0"),
    ([1., math.inf, 1.], "TagFilter: norm inf of axis 1: must be a number > 0"),
])
def test_a_norm_needs_one_positive_number_per_axis(norm, message):
    norm = cpp.std.vector["double"](norm)
    with raises(message):
        cpp.TagFilter("040203", 1., norm)
    with raises(message):
        cpp.TagFilter("04--03", 1., norm)
    with raises(message):
        cpp.TagFilter(40203, 3, 1., norm)


def test_near_events_with_a_norm_yields_the_normalised_distance(tmp_path):
    path = write_tags(tmp_path / "evtag.sample.root", [40203, 50203, 40303, 60203, 70203])
    near = cpp.NearEvents(path, cpp.TagFilter("040203", 1., [2., 0.5, 1.]))
    event = cpp.NearEvent()
    events = []
    while near.Next(event):
        events.append((event.entry, event.distance2))
    assert events == [(0, 0.), (1, 0.25), (3, 1.)]


def near_events(path, center, distance):
    near = cpp.NearEvents(path, cpp.TagFilter(center, 3, distance))
    event = cpp.NearEvent()
    events = []
    while near.Next(event):
        events.append((event.entry, event.tag, event.distance2))
    return events


def test_near_events_yields_the_entries_within_the_distance_in_file_order(tmp_path):
    path = write_tags(tmp_path / "evtag.sample.root", [10203, 10303, 20304, 30205, 10203, 10202])
    assert near_events(path, 10203, 1.) == [(0, 10203, 0), (1, 10303, 1), (4, 10203, 0), (5, 10202, 1)]


@pytest.mark.parametrize("distance, count", [
    (0., 2),
    (2., 5),
    (2.8, 5),
    (2.9, 6),
    (3., 6),
])
def test_near_events_count_grows_with_the_distance(tmp_path, distance, count):
    path = write_tags(tmp_path / "evtag.sample.root", [10203, 10303, 20304, 30205, 10203, 10202])
    assert len(near_events(path, 10203, distance)) == count


def test_near_events_rejects_a_tag_with_more_axes_than_the_center(tmp_path):
    path = write_tags(tmp_path / "evtag.sample.root", [10203, 1010203])
    with raises("tag 1010203 has more axes than the center '010203'"):
        near_events(path, 10203, 1.)


def test_near_events_reports_a_missing_file(tmp_path):
    with raises("cannot open"):
        near_events(str(tmp_path / "none.root"), 10203, 1.)


def test_near_events_reports_a_file_without_the_tag_tree(tmp_path):
    sample = write_sample(tmp_path / "input.root")
    with raises("no tree 'evTree'"):
        near_events(sample, 10203, 1.)


NORMED_AXES = """
input: {tree: rTree}
tags:
  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], n_bins: 8, norm: 2}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}
"""


@pytest.mark.parametrize("cut, found", [
    (("0202", 0.5), [(102, 0.25), (202, 0.)]),
    ((202, 2, 0.5), [(102, 0.25), (202, 0.)]),
    (("0202", 0.5, [1., 1.]), [(202, 0.)]),
    (("0202", [1, 0]), [(102, 1.), (202, 0.)]),
])
def test_near_events_uses_the_norm_of_the_tag_file_unless_the_filter_has_its_own_or_is_a_box(tmp_path, cut, found):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    cpp.EncodeFile(sample, read_config(tmp_path, NORMED_AXES), str(tmp_path))
    near = cpp.NearEvents(cpp.TagFilePath(str(tmp_path), sample), cpp.TagFilter(*cut))
    event = cpp.NearEvent()
    events = []
    while near.Next(event):
        events.append((event.tag, event.distance2))
    assert events == found


def test_near_events_throws_when_the_tag_file_has_another_number_of_axes(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    cpp.EncodeFile(sample, read_config(tmp_path, NORMED_AXES), str(tmp_path))
    with raises("TagFilter: 3 axes, 2 norms"):
        cpp.NearEvents(cpp.TagFilePath(str(tmp_path), sample), cpp.TagFilter("000202", 1.))


def test_an_empty_default_norm_puts_every_axis_back_to_one():
    cut = cpp.TagFilter("0202", 1.)
    cut.SetDefaultNorm([2., 1.])
    assert cut.Distance2(402) == 1.
    cut.SetDefaultNorm(cpp.std.vector["double"]())
    assert cut.Distance2(402) == 4.
