from support import *


def test_tag_returns_the_tag_of_each_entry_of_the_inputs_tag_file(tmp_path):
    write_tags(cpp.TagFilePath(str(tmp_path), "/data/00001.analysistree.root"), [101, 10102, 90302])
    reader = cpp.TagReader(str(tmp_path))
    assert [reader.Tag("/data/00001.analysistree.root", i) for i in range(3)] == [101, 10102, 90302]


def test_tag_switches_files_when_the_input_changes(tmp_path):
    write_tags(cpp.TagFilePath(str(tmp_path), "a/00001.analysistree.root"), [101, 202])
    write_tags(cpp.TagFilePath(str(tmp_path), "a/00002.analysistree.root"), [303])
    reader = cpp.TagReader(str(tmp_path))
    assert reader.Tag("a/00001.analysistree.root", 1) == 202
    assert reader.Tag("a/00002.analysistree.root", 0) == 303
    assert reader.Tag("a/00001.analysistree.root", 0) == 101


def test_tag_reads_what_encode_file_wrote(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    config = read_config(tmp_path, "input: {tree: rTree}\n" + SAMPLE_AXES)
    cpp.EncodeFile(sample, config, str(tmp_path))
    reader = cpp.TagReader(str(tmp_path))
    assert [reader.Tag(sample, i) for i in range(len(SAMPLE_TAGS))] == SAMPLE_TAGS


def test_tag_and_filter_select_events_of_a_tagged_file(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    config = read_config(tmp_path, "input: {tree: rTree}\n" + SAMPLE_AXES)
    cpp.EncodeFile(sample, config, str(tmp_path))
    reader = cpp.TagReader(str(tmp_path))
    cut = cpp.TagFilter(config).BinRange("b", 8, 9)
    assert [i for i in range(len(SAMPLE_TAGS)) if cut.Pass(reader.Tag(sample, i))] == [4, 5, 6]


@pytest.mark.parametrize("entry", [-1, 2])
def test_tag_rejects_an_entry_outside_the_tag_file(tmp_path, entry):
    write_tags(cpp.TagFilePath(str(tmp_path), "00001.analysistree.root"), [101, 202])
    with raises("its tag file"):
        cpp.TagReader(str(tmp_path)).Tag("00001.analysistree.root", entry)


def test_tag_reports_a_missing_tag_file(tmp_path):
    with raises("cannot open tag file"):
        cpp.TagReader(str(tmp_path)).Tag("00001.analysistree.root", 0)


def test_tag_reports_a_file_without_the_tag_tree(tmp_path):
    write_sample(cpp.TagFilePath(str(tmp_path), "00001.analysistree.root"))
    with raises("no tree 'evTree'"):
        cpp.TagReader(str(tmp_path)).Tag("00001.analysistree.root", 0)
