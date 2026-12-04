from support import *


def write_tags(path, tags):
    writer = cpp.TagFileWriter()
    writer.Open(str(path))
    for tag in tags:
        writer.Fill(tag)
    writer.Close()
    return str(path)


@pytest.mark.parametrize("a, b, distance2", [
    (10203, 10203, 0),
    (10203, 10303, 1),
    (10203, 20304, 3),
    (20304, 10203, 3),
    (10203, 30205, 8),
    (0, 10000, 1),
    (999999, 0, 3 * 99 * 99),
])
def test_tag_distance2_is_the_squared_euclidean_distance_between_the_bin_indices(a, b, distance2):
    assert cpp.TagDistance2(a, b) == distance2


def test_near_events_keeps_the_entries_within_the_distance_in_file_order(tmp_path):
    path = write_tags(tmp_path / "evtag.sample.root", [10203, 10303, 20304, 30205, 10203, 10202])
    near = cpp.NearEvents(path, 10203, 1.)
    assert [event.entry for event in near] == [0, 1, 4, 5]
    assert near[0].distance2 == 0
    assert near[1].tag == 10303
    assert near[1].distance2 == 1


@pytest.mark.parametrize("distance, count", [
    (0., 2),
    (2., 5),
    (2.8, 5),
    (2.9, 6),
    (3., 6),
])
def test_near_events_count_grows_with_the_distance(tmp_path, distance, count):
    path = write_tags(tmp_path / "evtag.sample.root", [10203, 10303, 20304, 30205, 10203, 10202])
    assert len(cpp.NearEvents(path, 10203, distance)) == count


def test_near_events_reports_a_missing_file(tmp_path):
    with raises("cannot open"):
        cpp.NearEvents(str(tmp_path / "none.root"), 10203, 1.)


def test_near_events_reports_a_file_without_the_tag_tree(tmp_path):
    sample = write_sample(tmp_path / "input.root")
    with raises("no tree 'evTree'"):
        cpp.NearEvents(sample, 10203, 1.)


@pytest.mark.parametrize("tag, center, distance, within", [
    (10203, 10203, 0., True),
    (10203, 10303, 0., False),
    (10203, 30205, 2.9, True),
    (10203, 30205, 2.8, False),
])
def test_within_distance_compares_the_squared_distance_with_the_squared_limit(tag, center, distance, within):
    assert cpp.WithinDistance(tag, center, distance) == within


@pytest.mark.parametrize("distance", [0., 1.5])
def test_check_distance_accepts_zero_and_positive_distances(distance):
    cpp.CheckDistance(distance)


@pytest.mark.parametrize("distance, message", [
    (-1., "distance -1: must be a number >= 0"),
    (math.inf, "distance inf: must be a number >= 0"),
    (NAN, "distance nan: must be a number >= 0"),
])
def test_check_distance_rejects_negative_and_non_finite_distances(distance, message):
    with raises(message):
        cpp.CheckDistance(distance)


def test_mask_file_path_puts_evmask_before_the_input_file_name():
    assert cpp.MaskFilePath("out", "/data/run1/a.analysistree.root") == "out/evmask.a.analysistree.root"


def test_mask_file_writer_writes_the_mask_on_close(tmp_path):
    writer = cpp.MaskFileWriter()
    writer.Open(str(tmp_path / "kept.root"))
    writer.Fill(True)
    writer.Fill(False)
    assert writer.Entries() == 2
    writer.Close()
    assert read_mask(tmp_path / "kept.root") == [True, False]


def test_mask_file_writer_removes_the_file_on_discard(tmp_path):
    writer = cpp.MaskFileWriter()
    writer.Open(str(tmp_path / "discarded.root"))
    writer.Fill(True)
    writer.Discard()
    assert not (tmp_path / "discarded.root").exists()
    with raises("no mask file is open"):
        writer.Fill(True)


def test_mask_file_writer_removes_the_file_when_destroyed(tmp_path):
    writer = cpp.MaskFileWriter()
    writer.Open(str(tmp_path / "destroyed.root"))
    writer.Fill(True)
    del writer
    assert not (tmp_path / "destroyed.root").exists()
