import os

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


@pytest.mark.parametrize("out_dir, in_path, tag_file", [
    ("out", "/data/run/00001.analysistree.root", "out/00001.evtag.root"),
    ("/tmp/o", "a.root", "/tmp/o/a.evtag.root"),
    ("/tmp/o", "../x/y/b", "/tmp/o/b.evtag.root"),
])
def test_tag_file_path_is_the_input_run_name_with_evtag_root_inside_the_output_folder(out_dir, in_path, tag_file):
    assert cpp.TagFilePath(out_dir, in_path) == tag_file


def keys_of(path):
    file = ROOT.TFile.Open(path, "READ")
    assert file and not file.IsZombie()
    keys = {key.GetName(): key.GetClassName() for key in file.GetListOfKeys()}
    file.Close()
    return keys


def test_the_root_format_tag_file_holds_only_the_tree_evtree(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    cpp.EncodeFile(sample, read_config(tmp_path, AXES), str(tmp_path))
    assert keys_of(cpp.TagFilePath(str(tmp_path), sample)) == {cpp.kTagTree: "TTree"}


def test_the_analysistree_format_tag_file_also_holds_an_empty_configuration(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    (tmp_path / "root").mkdir()
    (tmp_path / "at").mkdir()
    cpp.EncodeFile(sample, read_config(tmp_path, AXES), str(tmp_path / "root"))
    cpp.EncodeFile(sample, read_config(tmp_path, AXES), str(tmp_path / "at"), cpp.TagFileFormat.kAnalysisTree)
    tag_file = cpp.TagFilePath(str(tmp_path / "at"), sample)
    assert keys_of(tag_file) == {"Configuration": "AnalysisTree::Configuration", cpp.kTagTree: "TTree"}
    file = ROOT.TFile.Open(tag_file, "READ")
    assert file.Get("Configuration").GetBranchConfigs().size() == 0
    file.Close()
    assert read_tags(tag_file) == read_tags(cpp.TagFilePath(str(tmp_path / "root"), sample))


@pytest.mark.parametrize("text, format", [("root", "kRoot"), ("at", "kAnalysisTree")])
def test_parse_tag_file_format_reads_root_and_at(text, format):
    assert cpp.ParseTagFileFormat(text) == getattr(cpp.TagFileFormat, format)


def test_parse_tag_file_format_rejects_anything_else():
    with raises("tag file format 'AT': must be root or at"):
        cpp.ParseTagFileFormat("AT")


def test_the_tag_file_holds_one_tree_evtree_with_one_ulong64_branch_evtag(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    cpp.EncodeFile(sample, read_config(tmp_path, AXES), str(tmp_path))
    file = ROOT.TFile.Open(cpp.TagFilePath(str(tmp_path), sample), "READ")
    assert file and not file.IsZombie()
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
    events = cpp.EncodeFile(sample, config, str(tmp_path / "tags"))
    tag_file = cpp.TagFilePath(str(tmp_path / "tags"), sample)

    file = ROOT.TFile.Open(sample, "READ")
    tree = file.Get("rTree")
    assert tree
    assert events == tree.GetEntries()
    assert tree.AddFriend("tags=evTree", tag_file)
    assert tree.GetFriend("tags").GetEntries() == tree.GetEntries()

    configuration = file.Get("Configuration")
    assert configuration
    b_id = configuration.GetBranchConfig("SimEventHeader").GetFieldId("b")
    b_axis = config.axes[0]
    for event in tree:
        b = getattr(event, "SimEventHeader.").GetField["float"](b_id)
        assert cpp.BinOf(event.evtag, config.axes.size(), 0) == b_axis.Bin(b)
    file.Close()
