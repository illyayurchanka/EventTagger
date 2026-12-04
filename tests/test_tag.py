from support import *

ULONG64_MAX = 2**64 - 1


def tag_of(bins):
    tag = 0
    for bin_ in bins:
        tag = cpp.AppendBin(tag, bin_)
    return tag


def bin_patterns(n):
    yield [k * 11 + 1 for k in range(n)]
    yield [0] * n
    yield [99] * n
    for k in range(n):
        yield [99 if i == k else 0 for i in range(n)]
        yield [0 if i == k else 99 for i in range(n)]


def test_the_layout_constants_are_consistent():
    assert cpp.kDigitsPerAxis == 2
    assert cpp.kAxisBase == cpp.Pow10(cpp.kDigitsPerAxis)
    assert cpp.kMaxAxes == 9
    assert cpp.std.numeric_limits["ULong64_t"].digits10 >= cpp.kMaxAxes * cpp.kDigitsPerAxis


def test_append_bin_puts_the_first_axis_in_the_most_significant_digits():
    assert cpp.AppendBin(0, 7) == 7
    assert tag_of([7, 4]) == 704
    assert tag_of([7, 4, 1]) == 70401
    assert tag_of([0, 99]) == 99
    assert tag_of([99, 0]) == 9900


@pytest.mark.parametrize("n", range(1, 10))
def test_bins_and_bin_of_decode_1_through_9_axes(n):
    for bins in bin_patterns(n):
        tag = tag_of(bins)
        assert list(cpp.Bins(tag, n)) == bins + [0] * (cpp.kMaxAxes - n)
        for k in range(n):
            assert cpp.BinOf(tag, n, k) == bins[k]


def test_the_maximum_9_axis_tag_fits_in_ulong64():
    max_tag = tag_of([99] * cpp.kMaxAxes)
    assert max_tag == 999999999999999999
    assert max_tag == cpp.Pow10(cpp.kMaxAxes * cpp.kDigitsPerAxis) - 1
    assert list(cpp.Bins(max_tag, cpp.kMaxAxes)) == [99] * cpp.kMaxAxes
    assert cpp.BinOf(max_tag, cpp.kMaxAxes, 0) == 99
    assert cpp.BinOf(max_tag, cpp.kMaxAxes, cpp.kMaxAxes - 1) == 99


@pytest.mark.parametrize("decode", [
    lambda: cpp.Bins(10000, 2),
    lambda: cpp.BinOf(10000, 2, 0),
    lambda: cpp.Bins(100, 1),
    lambda: cpp.BinOf(100, 1, 0),
    lambda: cpp.Bins(cpp.Pow10(cpp.kDigitsPerAxis * 8), 8),
    lambda: cpp.BinOf(ULONG64_MAX, cpp.kMaxAxes, 0),
    lambda: cpp.Bins(ULONG64_MAX, cpp.kMaxAxes),
])
def test_a_tag_with_more_digits_than_its_axes_throws(decode):
    with pytest.raises(cpp.std.runtime_error):
        decode()


def test_a_tag_with_exactly_as_many_digits_as_its_axes_decodes():
    assert list(cpp.Bins(9999, 2))[:2] == [99, 99]
    assert cpp.BinOf(9999, 2, 1) == 99


@pytest.mark.parametrize("tag, n_axes, k", [
    (70401, 3, 3),
    (70401, 3, 100),
    (0, 1, 1),
    (0, 9, 9),
])
def test_an_axis_index_past_the_last_axis_throws(tag, n_axes, k):
    with pytest.raises(cpp.std.runtime_error):
        cpp.BinOf(tag, n_axes, k)


def test_the_last_axis_index_decodes():
    assert cpp.BinOf(70401, 3, 2) == 1
