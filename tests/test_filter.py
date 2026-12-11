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
