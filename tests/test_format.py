from support import *

ONE_AXIS = "tags:\n  - {name: b, branch: SimEventHeader, field: b, edges: [0, 2, 16]}\n"
TWO_AXES = ("tags:\n"
            "  - {name: b, branch: SimEventHeader, field: b, edges: [0, 2, 16]}\n"
            "  - {name: M, branch: RecEventHeader, field: M, range: [0, 12], width: 1}\n")
NINE_WIDE_AXES = "tags:\n" + "".join(
    f"  - {{name: a{k}, branch: SimEventHeader, field: b, range: [0, 98], width: 1}}\n" for k in range(9))


def load(tmp_path, tags):
    return read_config(tmp_path, "input: {tree: rTree}\n" + tags)


@pytest.fixture
def one_axis(tmp_path):
    return load(tmp_path, ONE_AXIS)


@pytest.fixture
def three_axes(tmp_path):
    return load(tmp_path, SAMPLE_AXES)


def tag_of(bins):
    tag = 0
    for bin_ in bins:
        tag = cpp.AppendBin(tag, bin_)
    return tag


def test_format_tag_zero_pads_every_axis_to_two_digits(three_axes):
    assert cpp.FormatTag(three_axes, 70401) == "070401"
    assert cpp.FormatTag(three_axes, 0) == "000000"
    assert cpp.FormatTag(three_axes, 10001) == "010001"


def test_format_tag_and_parse_tag_invert_each_other_for_one_axis(one_axis):
    for tag in range(4):
        assert cpp.ParseTag(one_axis, cpp.FormatTag(one_axis, tag)) == tag
    assert cpp.FormatTag(one_axis, 0) == "00"
    assert cpp.FormatTag(one_axis, 3) == "03"
    assert cpp.ParseTag(one_axis, "02") == 2


def test_format_tag_and_parse_tag_invert_each_other_for_two_axes(tmp_path):
    config = load(tmp_path, TWO_AXES)
    for b in range(4):
        for m in range(14):
            tag = tag_of([b, m])
            assert cpp.ParseTag(config, cpp.FormatTag(config, tag)) == tag
    assert cpp.FormatTag(config, 0) == "0000"
    assert cpp.FormatTag(config, 313) == "0313"
    assert cpp.ParseTag(config, "0313") == 313


def test_format_tag_and_parse_tag_invert_each_other_for_nine_axes(tmp_path):
    config = load(tmp_path, NINE_WIDE_AXES)
    assert config.axes.size() == cpp.kMaxAxes
    assert config.axes[0].edges.size() == 99
    zeros = "0" * 18
    nines = "9" * 18
    assert cpp.FormatTag(config, 0) == zeros
    assert cpp.ParseTag(config, zeros) == 0
    assert cpp.FormatTag(config, 999999999999999999) == nines
    assert cpp.ParseTag(config, nines) == 999999999999999999
    assert cpp.ParseTag(config, "010203040506070899") == 10203040506070899
    assert cpp.FormatTag(config, 10203040506070899) == "010203040506070899"
    for k in range(9):
        tag = tag_of([99 if i == k else 0 for i in range(9)])
        assert cpp.ParseTag(config, cpp.FormatTag(config, tag)) == tag


def test_bins_exactly_at_the_overflow_bin_are_accepted(three_axes):
    assert cpp.FormatTag(three_axes, 90503) == "090503"
    assert cpp.ParseTag(three_axes, "090503") == 90503


@pytest.mark.parametrize("text", ["07040", "0704010", "", " 070401", "070401 ", "70401"])
def test_parse_tag_rejects_the_wrong_number_of_digits(three_axes, text):
    with raises("need exactly 6"):
        cpp.ParseTag(three_axes, text)


@pytest.mark.parametrize("text", ["07a401", "-70401", "07 401", "+70401"])
def test_parse_tag_rejects_non_digit_characters(three_axes, text):
    with raises("only digits"):
        cpp.ParseTag(three_axes, text)


@pytest.mark.parametrize("text, message", [
    ("100401", "axis 'b'"),
    ("070601", "axis 'M'"),
    ("070604", "axis 'M'"),
    ("070404", "axis 'trig'"),
    ("070499", "overflow bin 3"),
])
def test_parse_tag_rejects_a_bin_above_the_overflow_bin_and_names_the_axis(three_axes, text, message):
    with raises(message):
        cpp.ParseTag(three_axes, text)


def test_format_tag_rejects_a_tag_with_too_many_digits(three_axes, one_axis):
    with pytest.raises(cpp.std.runtime_error):
        cpp.FormatTag(three_axes, 1000000)
    with pytest.raises(cpp.std.runtime_error):
        cpp.FormatTag(one_axis, 100)


@pytest.mark.parametrize("tag, message", [
    (100401, "axis 'b'"),
    (70601, "axis 'M'"),
    (70404, "axis 'trig'"),
])
def test_format_tag_rejects_a_bin_above_the_overflow_bin_and_names_the_axis(three_axes, tag, message):
    with raises(message):
        cpp.FormatTag(three_axes, tag)
