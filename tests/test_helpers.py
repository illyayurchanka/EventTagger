from support import *


def test_write_sample_writes_the_sample_tree_with_its_configuration(tmp_path):
    file = ROOT.TFile.Open(write_sample(tmp_path / "sample.analysistree.root"), "READ")
    assert file and not file.IsZombie()
    tree = file.Get("rTree")
    assert tree
    assert tree.GetEntries() == 8
    configuration = file.Get("Configuration")
    assert configuration
    assert configuration.GetBranchConfig("SimEventHeader").HasField("b")
    assert configuration.GetBranchConfig("RecEventHeader").GetFieldType("trig") == AT.Types.kBool
    assert configuration.GetBranchConfig("SimParticles").GetType() == AT.DetType.kParticle
    file.Close()


def test_write_tree_without_configuration_writes_no_configuration(tmp_path):
    path = write_tree(tmp_path / "noconf.root", headers=SAMPLE_HEADERS, configuration=False)
    file = ROOT.TFile.Open(path, "READ")
    assert not file.Get("Configuration")
    file.Close()


def test_write_tree_refuses_fields_with_different_numbers_of_events(tmp_path):
    with raises("all fields need the same number of events"):
        write_tree(tmp_path / "unequal.root", headers={"H": {"x": [1., 2.], "y": [1.]}})


def test_read_tags_reads_back_what_tag_file_writer_wrote(tmp_path):
    writer = cpp.TagFileWriter()
    writer.Open(str(tmp_path / "tags.root"))
    writer.Fill(70401)
    writer.Fill(0)
    writer.Close()
    assert read_tags(tmp_path / "tags.root") == [70401, 0]


def test_read_mask_reads_back_what_mask_file_writer_wrote(tmp_path):
    writer = cpp.MaskFileWriter()
    writer.Open(str(tmp_path / "mask.root"))
    writer.Fill(False)
    writer.Fill(True)
    writer.Close()
    assert read_mask(tmp_path / "mask.root") == [False, True]


def test_write_file_list_writes_one_file_per_line(tmp_path):
    path = write_file_list(tmp_path / "files.txt", ["a.root", "b.root"])
    assert pathlib.Path(path).read_text() == "a.root\nb.root\n"
