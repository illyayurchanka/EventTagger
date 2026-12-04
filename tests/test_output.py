import os
import stat

from support import *

AXES = """
input: {tree: rTree}
tags:
  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], width: 2}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}
"""


def regular_file(folder):
    return write(folder / "regular.txt", "x")


def write_sample_with(path, **options):
    return write_tree(path, headers=SAMPLE_HEADERS, particles=SAMPLE_PARTICLES, **options)


def test_tag_file_writer_open_in_a_folder_that_is_a_file_throws_cannot_create(tmp_path):
    writer = cpp.TagFileWriter()
    with raises("cannot create"):
        writer.Open(regular_file(tmp_path) + "/tags.root")
    assert not writer.IsOpen()


def test_tag_file_writer_open_in_a_missing_folder_throws_cannot_create(tmp_path):
    writer = cpp.TagFileWriter()
    with raises("cannot create"):
        writer.Open(str(tmp_path / "missing" / "tags.root"))
    assert not writer.IsOpen()


def test_tag_file_writer_open_in_a_read_only_folder_throws_cannot_create(tmp_path):
    locked = tmp_path / "locked"
    locked.mkdir()
    os.chmod(locked, stat.S_IRUSR | stat.S_IXUSR)
    try:
        with raises("cannot create"):
            cpp.TagFileWriter().Open(str(locked / "tags.root"))
    finally:
        os.chmod(locked, stat.S_IRWXU)


def test_encode_file_throws_on_a_missing_input(tmp_path):
    config = read_config(tmp_path, AXES)
    missing = str(tmp_path / "missing.root")
    with raises(f"cannot open {missing}"):
        cpp.EncodeFile(missing, config, str(tmp_path))


def test_encode_file_throws_on_an_input_that_is_not_a_root_file(tmp_path):
    config = read_config(tmp_path, AXES)
    regular = regular_file(tmp_path)
    with raises(f"cannot open {regular}"):
        cpp.EncodeFile(regular, config, str(tmp_path))


def test_encode_file_throws_on_a_damaged_basket(tmp_path):
    damaged = write_tree(tmp_path / "damaged.analysistree.root",
                         headers={"H": {"x": [i % 3 + 0.5 for i in range(10000)]}})
    with open(damaged, "r+b") as file:
        file.seek(os.path.getsize(damaged) * 2 // 5)
        file.write(b"\x5a" * 4000)
    config = read_config(tmp_path, "input: {tree: rTree}\ntags:\n  - {name: x, branch: H, field: x, edges: [0, 1, 2, 3]}\n")
    with raises("cannot read entry"):
        cpp.EncodeFile(damaged, config, str(tmp_path))
    assert not os.path.exists(cpp.TagFilePath(str(tmp_path), damaged))


def test_encode_file_throws_on_an_input_without_configuration(tmp_path):
    no_configuration = write_sample_with(tmp_path / "noconf.root", configuration=False)
    with raises("Configuration"):
        cpp.EncodeFile(no_configuration, read_config(tmp_path, AXES), str(tmp_path))


def test_encode_file_throws_when_the_input_tree_name_differs_from_the_config(tmp_path):
    other_tree = write_sample_with(tmp_path / "other.root", tree="aTree")
    with raises("rTree"):
        cpp.EncodeFile(other_tree, read_config(tmp_path, AXES), str(tmp_path))


def test_encode_file_throws_when_the_output_folder_cannot_be_written(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    with raises("cannot create"):
        cpp.EncodeFile(sample, read_config(tmp_path, AXES), regular_file(tmp_path))


def test_fill_before_open_throws():
    with raises("no tag file is open"):
        cpp.TagFileWriter().Fill(1)


def test_fill_after_close_throws(tmp_path):
    writer = cpp.TagFileWriter()
    writer.Open(str(tmp_path / "tags.root"))
    writer.Close()
    with raises("no tag file is open"):
        writer.Fill(1)


@pytest.mark.parametrize("out_dir, in_path, tag_file", [
    ("out", "/data/run/a.analysistree.root", "out/evtag.a.analysistree.root"),
    ("/tmp/o", "a.root", "/tmp/o/evtag.a.root"),
    ("/tmp/o", "../x/y/b.root", "/tmp/o/evtag.b.root"),
])
def test_tag_file_path_puts_evtag_and_the_input_file_name_inside_the_output_folder(out_dir, in_path, tag_file):
    assert cpp.TagFilePath(out_dir, in_path) == tag_file


def test_check_tag_file_paths_accepts_inputs_with_different_file_names():
    cpp.CheckTagFilePaths("out", ["/d1/a.root", "/d1/b.root", "/d2/c.root"])


@pytest.mark.parametrize("inputs, message", [
    (["/d1/a.root", "/d2/b.root", "/d2/a.root"], "would both write"),
    (["/d1/a.root", "/d2/a.root"], "/d1/a.root and /d2/a.root"),
    (["/d1/a.root", "/d1/a.root"], "evtag.a.root"),
])
def test_check_tag_file_paths_throws_on_two_inputs_with_the_same_file_name_and_names_both(inputs, message):
    with raises(message):
        cpp.CheckTagFilePaths("out", inputs)


def test_tag_file_writer_reports_is_open_path_and_entries(tmp_path):
    path = str(tmp_path / "tags.root")
    writer = cpp.TagFileWriter()
    assert not writer.IsOpen()
    assert writer.Entries() == 0
    writer.Open(path)
    assert writer.IsOpen()
    assert writer.Path() == path
    assert writer.Entries() == 0
    writer.Fill(5)
    writer.Fill(7)
    assert writer.Entries() == 2
    writer.Close()
    assert not writer.IsOpen()
    assert writer.Entries() == 0
    assert read_tags(path) == [5, 7]


def test_open_on_an_open_writer_closes_the_first_file(tmp_path):
    first, second = str(tmp_path / "first.root"), str(tmp_path / "second.root")
    writer = cpp.TagFileWriter()
    writer.Open(first)
    writer.Fill(11)
    writer.Fill(12)
    writer.Open(second)
    assert writer.Path() == second
    assert writer.Entries() == 0
    writer.Fill(21)
    writer.Close()
    assert read_tags(first) == [11, 12]
    assert read_tags(second) == [21]


def test_closing_twice_still_writes_the_file(tmp_path):
    path = str(tmp_path / "twice.root")
    writer = cpp.TagFileWriter()
    writer.Open(path)
    writer.Fill(3)
    writer.Close()
    writer.Close()
    del writer
    assert read_tags(path) == [3]


def test_destroying_without_close_removes_the_half_written_file(tmp_path):
    path = str(tmp_path / "dtor.root")
    writer = cpp.TagFileWriter()
    writer.Open(path)
    writer.Fill(4)
    writer.Fill(5)
    del writer
    assert not os.path.exists(path)
    assert not os.path.exists(path + ".tmp")


def test_the_file_appears_under_its_final_name_only_when_it_is_closed(tmp_path):
    path = str(tmp_path / "late.root")
    writer = cpp.TagFileWriter()
    writer.Open(path)
    writer.Fill(8)
    assert not os.path.exists(path)
    assert os.path.exists(path + ".tmp")
    writer.Close()
    assert not os.path.exists(path + ".tmp")
    assert read_tags(path) == [8]


def test_a_close_that_cannot_publish_the_file_throws_cannot_write_and_leaves_no_file(tmp_path):
    folder = tmp_path / "out"
    folder.mkdir()
    path = str(folder / "unpublishable.root")
    writer = cpp.TagFileWriter()
    writer.Open(path)
    writer.Fill(9)
    os.chmod(folder, stat.S_IRUSR | stat.S_IXUSR)
    try:
        with raises("cannot write " + path):
            writer.Close()
        assert not os.path.exists(path)
    finally:
        os.chmod(folder, stat.S_IRWXU)


def test_the_tag_file_holds_one_tree_evtree_with_one_ulong64_branch_evtag(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    result = cpp.EncodeFile(sample, read_config(tmp_path, AXES), str(tmp_path))
    file = ROOT.TFile.Open(str(result.output), "READ")
    assert file and not file.IsZombie()
    keys = list(file.GetListOfKeys())
    assert len(keys) == 1
    assert keys[0].GetClassName() == "TTree"
    assert keys[0].GetName() == cpp.kTagTree
    tree = file.Get(cpp.kTagTree)
    assert tree
    assert tree.GetListOfBranches().GetEntries() == 1
    leaf = tree.GetLeaf(cpp.kTagBranch)
    assert leaf
    assert leaf.GetTypeName() == "ULong64_t"
    file.Close()


def test_encode_file_output_is_a_friend_of_the_input_tree(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    config = read_config(tmp_path, AXES)
    (tmp_path / "tags").mkdir()
    result = cpp.EncodeFile(sample, config, str(tmp_path / "tags"))
    assert result.output == cpp.TagFilePath(str(tmp_path / "tags"), sample)

    file = ROOT.TFile.Open(sample, "READ")
    tree = file.Get("rTree")
    assert tree
    assert result.events == tree.GetEntries()
    assert tree.AddFriend("tags=evTree", str(result.output))
    assert tree.GetFriend("tags").GetEntries() == tree.GetEntries()

    configuration = file.Get("Configuration")
    assert configuration
    b_id = configuration.GetBranchConfig("SimEventHeader").GetFieldId("b")
    b_axis = config.axes[0]
    for event in tree:
        b = getattr(event, "SimEventHeader.").GetField["float"](b_id)
        assert cpp.BinOf(event.evtag, config.axes.size(), 0) == b_axis.Bin(b)
    file.Close()
