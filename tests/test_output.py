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


def test_the_tag_file_holds_tree_evtree_with_one_ulong64_branch_evtag_and_tmacro_readme(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    cpp.EncodeFile(sample, read_config(tmp_path, AXES), str(tmp_path))
    file = ROOT.TFile.Open(cpp.TagFilePath(str(tmp_path), sample), "READ")
    assert file and not file.IsZombie()
    keys = {key.GetName(): key.GetClassName() for key in file.GetListOfKeys()}
    assert keys == {cpp.kTagTree: "TTree", cpp.kReadMe: "TMacro"}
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


AXES_README = [
    "evtag: one ULong64_t per event, 2 decimal digits per axis, first axis in the most significant digits",
    "bin 0 = underflow, 1..N = bins, N+1 = overflow or NaN",
    "",
    "axis  branch.field      from    to  bins  bin =          edges",
    "b     SimEventHeader.b     0    16     8  evtag/100%100  0 2 4 6 8 10 12 14 16",
    "M     RecEventHeader.M     0  1000     4  evtag%100      0 50 100 400 1000",
    "",
    "norm per axis: 1 1",
]
AXES_WITH_NORMS = """
input: {tree: rTree}
tags:
  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], n_bins: 8, norm: 2}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}
  - {name: psi, branch: SimEventHeader, field: psi, edges: [0, 3, 6], norm: 0.0833}
"""


def write_readme(path, lines):
    file = ROOT.TFile.Open(str(path), "RECREATE")
    readme = ROOT.TMacro(cpp.kReadMe, "")
    for line in lines:
        readme.AddLine(line)
    file.WriteObject(readme, cpp.kReadMe)
    file.Close()
    return str(path)


def test_readme_lines_give_the_layout_then_an_aligned_table_with_one_row_per_axis_first_axis_first(tmp_path):
    assert list(cpp.ReadMeLines(read_config(tmp_path, AXES))) == AXES_README


def test_the_readme_in_the_tag_file_holds_the_readme_lines(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    cpp.EncodeFile(sample, read_config(tmp_path, AXES), str(tmp_path))
    assert read_readme(cpp.TagFilePath(str(tmp_path), sample)) == AXES_README


def test_the_last_readme_line_gives_the_norms_in_config_order(tmp_path):
    assert list(cpp.ReadMeLines(read_config(tmp_path, AXES_WITH_NORMS)))[-2:] == ["", "norm per axis: 2 1 0.0833"]


@pytest.mark.parametrize("yaml, norms", [(AXES, [1, 1]), (AXES_WITH_NORMS, [2, 1, 0.0833])])
def test_read_norms_gives_back_the_norms_of_the_config_that_encoded_the_file(tmp_path, yaml, norms):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    cpp.EncodeFile(sample, read_config(tmp_path, yaml), str(tmp_path))
    assert list(cpp.ReadNorms(cpp.TagFilePath(str(tmp_path), sample))) == norms


def test_norms_do_not_change_the_tags(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    tags = []
    for name, yaml in [("ones", AXES), ("norms", AXES.replace("width: 2", "width: 2, norm: 3"))]:
        (tmp_path / name).mkdir()
        cpp.EncodeFile(sample, read_config(tmp_path, yaml), str(tmp_path / name))
        tags.append(read_tags(cpp.TagFilePath(str(tmp_path / name), sample)))
    assert tags[0] == tags[1]


def test_read_norms_throws_on_a_missing_file(tmp_path):
    missing = str(tmp_path / "missing.evtag.root")
    with raises(f"cannot open {missing}"):
        cpp.ReadNorms(missing)


def test_read_norms_throws_on_a_file_without_readme(tmp_path):
    tag_file = write_tags(tmp_path / "bare.evtag.root", [101])
    with raises(f"no ReadMe in {tag_file}: encode again"):
        cpp.ReadNorms(tag_file)


@pytest.mark.parametrize("lines", [AXES_README[:-2], []])
def test_read_norms_throws_on_a_readme_without_norms(tmp_path, lines):
    tag_file = write_readme(tmp_path / "old.evtag.root", lines)
    with raises(f"no norms in the ReadMe of {tag_file}: encode again"):
        cpp.ReadNorms(tag_file)


@needs_root
def test_readme_print_in_root_dash_l_shows_the_readme(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    cpp.EncodeFile(sample, read_config(tmp_path, AXES), str(tmp_path))
    code, out = run(PATHS["root"], "-l", "-b", "-q", cpp.TagFilePath(str(tmp_path), sample), "-e", "ReadMe->Print();")
    assert code == 0, out
    for line in AXES_README[3:]:
        assert line in out
