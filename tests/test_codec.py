import random

from support import *

INF = math.inf


def make_axis(name, edges):
    axis = cpp.TagAxis()
    axis.name = name
    axis.edges = cpp.std.vector["double"](edges)
    return axis


def make_config(*axes):
    config = cpp.Config()
    for axis in axes:
        config.axes.push_back(axis)
    return config


def encode(config, *values):
    array = cpp.std.array["double", 9]()
    for k, value in enumerate(values):
        array[k] = value
    return cpp.Encode(config, array)


def expected_bin(edges, x):
    if math.isnan(x):
        return len(edges)
    return sum(1 for edge in edges if edge <= x)


@pytest.mark.parametrize("x, tag", [
    (-INF, 0),
    (-1, 0),
    (0, 1),
    (0.5, 1),
    (1, 2),
    (1.999, 2),
    (2, 3),
    (5, 3),
    (NAN, 3),
    (INF, 3),
])
def test_encode_with_one_axis_puts_edges_into_the_upper_bin_and_nan_and_inf_into_overflow(x, tag):
    config = make_config(make_axis("x", [0, 1, 2]))
    assert encode(config, x) == tag


@pytest.mark.parametrize("a, c, tag", [
    (10, 0, 201),
    (-5, 1, 2),
    (30, -1, 401),
    (NAN, -INF, 400),
    (29.999, INF, 302),
    (-INF, -2, 0),
])
def test_encode_with_two_axes_puts_the_first_axis_in_the_most_significant_digits(a, c, tag):
    config = make_config(make_axis("a", [0, 10, 20, 30]), make_axis("c", [-1, 1]))
    assert encode(config, a, c) == tag


@pytest.mark.parametrize("values, tag", [
    ([-1, 0, 97.5, 98, NAN, INF, -INF, 42, 9.99], 198999999004310),
    ([INF] * 9, 999999999999999999),
    ([-1] * 8 + [0], 1),
    ([1, 2, 3, 4, 5, 6, 7, 8, 9], 20304050607080910),
])
def test_encode_with_nine_axes_of_98_bins_fills_all_18_digits(values, tag):
    steps = list(range(cpp.kMaxBin))
    config = make_config(*[make_axis(f"a{k}", steps) for k in range(cpp.kMaxAxes)])
    assert encode(config, *values) == tag


def test_encode_file_tags_each_sample_event_from_float_double_int_and_bool_fields(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    config = read_config(tmp_path, """
input: {tree: rTree}
tags:
  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], width: 4}
  - {name: psi, branch: SimEventHeader, field: psi, edges: [0, 1, 2, 3]}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}
  - {name: trig, branch: RecEventHeader, field: trig, edges: [0, 1, 2]}
  - {name: E, branch: RecEventHeader, field: E, edges: [0, 25, 50]}
""")
    result = cpp.EncodeFile(sample, config, str(tmp_path))
    assert result.events == 8
    assert read_tags(result.output) == [1010100, 101010201, 102020101, 102020201,
                                        403030102, 503030202, 504050103, 204050203]


def random_config(rng):
    axes = []
    for k in range(rng.randint(1, cpp.kMaxAxes)):
        edges = [rng.uniform(-100, 100)]
        for _ in range(rng.randint(1, cpp.kMaxBin - 1)):
            edges.append(edges[-1] + 0.01 + 10 * rng.random())
        axes.append(make_axis(f"ax{k}", edges))
    return make_config(*axes)


def random_value(rng, edges):
    kind = rng.randint(0, 9)
    if kind == 0:
        return NAN
    if kind == 1:
        return -INF if rng.random() < 0.5 else INF
    if kind <= 4:
        return rng.choice(edges)
    return edges[0] - 5 + (edges[-1] - edges[0] + 10) * rng.random()


def check_decoded_bin(axis, bin, x):
    name = str(axis.name)
    n = len(axis.edges) - 1
    decoded = cpp.DecodeBin(axis, bin)
    assert decoded.axis == axis
    assert decoded.bin == bin
    text = str(cpp.Describe(decoded))
    assert name in text
    if decoded.underflow:
        assert not decoded.overflow
        assert decoded.lo == -INF
        assert x < decoded.hi
        assert f"{name} < {cpp.Show(decoded.hi)}  (underflow)" == text
    elif decoded.overflow:
        assert decoded.hi == INF
        assert math.isnan(x) or x >= decoded.lo
        assert f"{name} >= {cpp.Show(decoded.lo)}  (overflow or NaN)" == text
    else:
        assert decoded.lo <= x < decoded.hi
        assert f"{cpp.Show(decoded.lo)} <= {name} < {cpp.Show(decoded.hi)}  (bin {decoded.bin} of {n})" == text


def test_describe_prints_the_edges_with_the_precision_the_config_reader_prints():
    axis = make_axis("x", [1.0000001, 1.0000002, 1.0000003])
    assert str(cpp.Describe(cpp.DecodeBin(axis, 1))) == "1.0000001 <= x < 1.0000002  (bin 1 of 2)"


def test_random_values_survive_encode_format_tag_parse_tag_bins_and_decode_bin():
    rng = random.Random(20261121)
    for _ in range(300):
        config = random_config(rng)
        n_axes = config.axes.size()
        for _ in range(20):
            values = [random_value(rng, list(axis.edges)) for axis in config.axes]
            tag = encode(config, *values)
            text = str(cpp.FormatTag(config, tag))
            assert len(text) == n_axes * cpp.kDigitsPerAxis
            assert cpp.ParseTag(config, text) == tag
            bins = cpp.Bins(tag, n_axes)
            for k, axis in enumerate(config.axes):
                assert bins[k] == expected_bin(list(axis.edges), values[k])
                assert cpp.BinOf(tag, n_axes, k) == bins[k]
                check_decoded_bin(axis, bins[k], values[k])


@pytest.mark.parametrize("bin, text", [
    (0, "b < 0  (underflow)"),
    (1, "0 <= b < 2  (bin 1 of 2)"),
    (2, "2 <= b < 4  (bin 2 of 2)"),
    (3, "b >= 4  (overflow or NaN)"),
])
def test_describe_shows_the_bin_range_and_the_underflow_and_overflow_words(bin, text):
    axis = make_axis("b", [0, 2, 4])
    assert cpp.Describe(cpp.DecodeBin(axis, bin)) == text


@pytest.mark.parametrize("bin", [-1, 4, cpp.kMaxBin])
def test_decode_bin_throws_for_a_bin_below_0_or_above_the_overflow_bin(bin):
    axis = make_axis("b", [0, 2, 4])
    with raises(f"axis 'b': bin index {bin} outside 0..3"):
        cpp.DecodeBin(axis, bin)


def test_decode_bin_accepts_the_overflow_bin():
    axis = make_axis("b", [0, 2, 4])
    assert cpp.DecodeBin(axis, 3).overflow


@pytest.mark.parametrize("text, message", [
    ("010", "3 digits, the config's 2 axes need exactly 4"),
    ("01020", "5 digits, the config's 2 axes need exactly 4"),
    ("", "0 digits, the config's 2 axes need exactly 4"),
    ("01a2", "only digits allowed"),
    ("-102", "only digits allowed"),
    ("0502", "bin 5 of axis 'a' is above its overflow bin 4"),
    ("0403", "bin 3 of axis 'c' is above its overflow bin 2"),
])
def test_parse_tag_throws_for_a_bad_tag(text, message):
    config = make_config(make_axis("a", [0, 1, 2, 3]), make_axis("c", [0, 1]))
    with raises(message):
        cpp.ParseTag(config, text)


def test_parse_tag_reads_the_highest_valid_tag():
    config = make_config(make_axis("a", [0, 1, 2, 3]), make_axis("c", [0, 1]))
    assert cpp.ParseTag(config, "0402") == 402


def test_bins_and_bin_of_throw_for_a_tag_with_more_axes_than_given():
    with raises("tag 10402 has more than 2 axes"):
        cpp.Bins(10402, 2)
    with raises("tag 10402 has more than 2 axes"):
        cpp.BinOf(10402, 2, 0)
