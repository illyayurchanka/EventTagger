import array
import math
import os
import struct

from support import *

FOUR_AXES = """
  - {name: b, branch: SimEventHeader, field: b, edges: [0, 16]}
  - {name: psi, branch: SimEventHeader, field: psi, edges: [0, 6]}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 1000]}
  - {name: trig, branch: RecEventHeader, field: trig, edges: [0, 1, 2]}
"""


ROOT.gInterpreter.Declare("int TypeOfAxis(const TagAxis& axis) { return static_cast<int>(axis.type); }")


def sample_config(folder, tags):
    return read_config(folder, "input: {tree: rTree}\ntags:\n" + tags)


def sample_file(folder):
    return write_sample(folder / "sample.analysistree.root")


def resolve(config, path):
    file = ROOT.TFile.Open(path, "READ")
    configuration = file.Get("Configuration")
    assert configuration
    cpp.ResolveFields(config, configuration)
    file.Close()


def encode_tags(path, config, folder):
    return read_tags(cpp.EncodeFile(str(path), config, str(folder)).output)


def encode_sample(folder, tags):
    return cpp.EncodeFile(sample_file(folder), sample_config(folder, tags), str(folder))


def as_float32(value):
    return struct.unpack("f", struct.pack("f", value))[0]


def address(pointer):
    return ROOT.addressof(pointer)


def write_header_file(path, branch, x, vtx_z):
    assert len(x) == len(vtx_z)
    file = ROOT.TFile.Open(str(path), "RECREATE")
    assert not file.IsZombie()
    tree = ROOT.TTree("rTree", "header tree")
    config = AT.BranchConfig("Hdr", AT.DetType.kEventHeader)
    config.AddField["float"]("x")
    header = AT.EventHeader(config.GetId())
    header.Init(config)
    tree.Branch(branch, header)
    x_id = config.GetFieldId("x")
    for x_value, z_value in zip(x, vtx_z):
        header.SetField["float"](x_value, x_id)
        header.SetVertexPosition3(ROOT.TVector3(0, 0, z_value))
        tree.Fill()
    tree.Write()
    configuration = AT.Configuration("test")
    configuration.AddBranchConfig(config)
    configuration.Write("Configuration")
    file.Close()
    return str(path)


def test_resolve_fields_sets_type_and_field_id_of_every_axis(tmp_path):
    path = sample_file(tmp_path)
    config = sample_config(tmp_path, FOUR_AXES)
    resolve(config, path)

    file = ROOT.TFile.Open(path, "READ")
    configuration = file.Get("Configuration")
    expected_types = [int(AT.Types.kFloat), int(AT.Types.kDouble), int(AT.Types.kInteger), int(AT.Types.kBool)]
    for axis, expected_type in zip(config.axes, expected_types):
        assert cpp.TypeOfAxis(axis) == expected_type, axis.name
        assert axis.field_id == configuration.GetBranchConfig(axis.branch).GetFieldId(axis.field), axis.name
    file.Close()


def test_tree_headers_shares_one_header_between_axes_on_the_same_branch(tmp_path):
    path = sample_file(tmp_path)
    config = sample_config(tmp_path, FOUR_AXES)
    resolve(config, path)
    file = ROOT.TFile.Open(path, "READ")
    headers = cpp.TreeHeaders(cpp.FindTree(file, config.tree), config)
    sim, sim_again, rec, rec_again = [address(headers.ByAxis()[k]) for k in range(4)]
    assert sim != 0
    assert rec != 0
    assert sim == sim_again
    assert rec == rec_again
    assert sim != rec


def test_tree_branch_name_finds_dotted_and_plain_branches():
    tree = ROOT.TTree("t", "t")
    plain = array.array("i", [0])
    dotted = array.array("i", [0])
    tree.Branch("Plain", plain, "Plain/I")
    tree.Branch("Dotted.", dotted, "Dotted/I")
    assert cpp.TreeBranchName(tree, "Plain") == "Plain"
    assert cpp.TreeBranchName(tree, "Dotted") == "Dotted."
    with raises("branch Nope not in tree"):
        cpp.TreeBranchName(tree, "Nope")


def test_read_values_returns_every_field_type_per_event(tmp_path):
    path = sample_file(tmp_path)
    config = sample_config(tmp_path, FOUR_AXES)
    resolve(config, path)
    file = ROOT.TFile.Open(path, "READ")
    tree = cpp.FindTree(file, config.tree)
    headers = cpp.TreeHeaders(tree, config)
    b = SAMPLE_HEADERS["SimEventHeader"]["b"][1]
    psi = SAMPLE_HEADERS["SimEventHeader"]["psi"][1]
    multiplicity = SAMPLE_HEADERS["RecEventHeader"]["M"][1]
    trigger = SAMPLE_HEADERS["RecEventHeader"]["trig"][1]
    assert tree.GetEntries() == len(b)
    for event in range(tree.GetEntries()):
        tree.GetEntry(event)
        values = cpp.ReadValues(headers.ByAxis(), config)
        if math.isnan(b[event]):
            assert math.isnan(values[0]), event
        else:
            assert values[0] == as_float32(b[event]), event
        assert values[1] == psi[event], event
        assert values[2] == multiplicity[event], event
        assert values[3] == trigger[event], event


@pytest.mark.parametrize("tags, messages", [
    ("  - {name: x, branch: Nope, field: b, edges: [0, 1]}\n",
     ["tag 'x'.branch: no branch Nope in the file"]),
    ("  - {name: x, branch: SimEventHeader, field: zz, edges: [0, 1]}\n",
     ["tag 'x'.field: no field zz in SimEventHeader"]),
    ("  - {name: w, branch: SimParticles, field: w, edges: [0, 10]}\n",
     ["tag 'w'.branch: SimParticles is not an event header"]),
], ids=["missing branch", "missing field", "branch that is not an event header"])
def test_resolve_fields_rejects_a_bad_axis(tmp_path, tags, messages):
    config = sample_config(tmp_path, tags)
    with pytest.raises(Exception) as error:
        resolve(config, sample_file(tmp_path))
    for message in messages:
        assert message in str(error.value)


def test_tree_headers_rejects_a_branch_missing_from_the_tree(tmp_path):
    path = sample_file(tmp_path)
    config = sample_config(tmp_path, "  - {name: x, branch: Nope, field: b, edges: [0, 1]}\n")
    file = ROOT.TFile.Open(path, "READ")
    tree = cpp.FindTree(file, config.tree)
    with raises("branch Nope not in tree"):
        cpp.TreeHeaders(tree, config)


def test_find_tree_rejects_a_missing_tree_and_an_empty_name(tmp_path):
    file = ROOT.TFile.Open(sample_file(tmp_path), "READ")
    assert cpp.FindTree(file, "rTree")
    with raises("tree 'nope' not found"):
        cpp.FindTree(file, "nope")
    with raises("input.tree is required"):
        cpp.FindTree(file, "")


def test_read_file_list_rejects_a_missing_file(tmp_path):
    with raises("cannot open file list"):
        cpp.ReadFileList(str(tmp_path / "missing.list"))


def test_read_file_list_skips_blank_lines_comments_and_whitespace(tmp_path):
    path = write(tmp_path / "files.list", "a.root\n\n   \n# comment\n  b.root  \t\n\tc.root # note\r\nd.root\r\n")
    assert list(cpp.ReadFileList(path)) == ["a.root", "b.root", "c.root", "d.root"]


def test_encode_file_rejects_a_file_without_configuration(tmp_path):
    path = write_tree(tmp_path / "noconf.analysistree.root", headers=SAMPLE_HEADERS,
                      particles=SAMPLE_PARTICLES, configuration=False)
    config = sample_config(tmp_path, "  - {name: b, branch: SimEventHeader, field: b, edges: [0, 16]}\n")
    with raises("no Configuration"):
        cpp.EncodeFile(path, config, str(tmp_path))


def test_encode_file_accepts_a_field_with_only_some_values_out_of_range(tmp_path):
    config = sample_config(tmp_path, "  - {name: b, branch: SimEventHeader, field: b, edges: [0, 16]}\n")
    assert encode_tags(sample_file(tmp_path), config, tmp_path) == [0, 1, 1, 1, 1, 2, 2, 1]


def test_encode_file_reads_a_header_branch_written_without_a_trailing_dot(tmp_path):
    path = write_header_file(tmp_path / "plain.analysistree.root", "Hdr", [-1, 0.5, 1.5, 3], [0, 0, 0, 0])
    config = sample_config(tmp_path, "  - {name: x, branch: Hdr, field: x, edges: [0, 1, 2]}\n")
    assert encode_tags(path, config, tmp_path) == [0, 1, 2, 3]


def test_encode_file_tags_the_built_in_field_vtx_z(tmp_path):
    path = write_header_file(tmp_path / "vtx.analysistree.root", "Hdr.", [0, 0, 0, 0], [-50, -5, 5, 50])
    config = sample_config(tmp_path, """
  - {name: x, branch: Hdr, field: x, edges: [-1, 1]}
  - {name: z, branch: Hdr, field: vtx_z, edges: [-10, 0, 10]}
""")
    assert encode_tags(path, config, tmp_path) == [100, 101, 102, 103]


def test_encode_file_puts_infinite_and_too_large_float_values_into_underflow_and_overflow(tmp_path):
    path = write_tree(tmp_path / "inf.analysistree.root",
                      headers={"H": {"x": floats(math.inf, -math.inf, 1e39, -1e39, 0.5)}})
    config = sample_config(tmp_path, "  - {name: x, branch: H, field: x, edges: [0, 1, 2]}\n")
    assert encode_tags(path, config, tmp_path) == [3, 0, 3, 0, 1]


def test_encode_file_writes_an_empty_tag_file_for_an_input_without_events(tmp_path):
    path = write_tree(tmp_path / "empty.analysistree.root", headers={"H": {"x": floats()}})
    config = sample_config(tmp_path, "  - {name: x, branch: H, field: x, edges: [0, 1]}\n")
    result = cpp.EncodeFile(path, config, str(tmp_path))
    assert result.events == 0
    assert read_tags(result.output) == []


def test_encode_file_finds_fields_by_name_when_files_order_them_differently(tmp_path):
    a = floats(0.5, 1.5)
    c = ints(2, 0)
    a_first = write_tree(tmp_path / "ac.analysistree.root", headers={"H": {"a": a, "c": c}})
    c_first = write_tree(tmp_path / "ca.analysistree.root", headers={"H": {"c": c, "a": a}})
    config = sample_config(tmp_path, """
  - {name: a, branch: H, field: a, edges: [0, 1, 2]}
  - {name: c, branch: H, field: c, edges: [0, 1, 2, 3]}
""")
    assert encode_tags(a_first, config, tmp_path) == [103, 201]
    assert encode_tags(c_first, config, tmp_path) == [103, 201]


@pytest.mark.parametrize("tags, messages", [
    ("  - {name: b, branch: SimEventHeader., field: b, edges: [0, 16]}\n",
     ["tag 'b'", "SimEventHeader."]),
    ("  - {name: mult, branch: RecEventHeader, field: M, edges: [0, 49.5, 100]}\n",
     ["tag 'mult'.edges: RecEventHeader.M is an integer field", "49.5 bins the same as 50"]),
    ("  - {name: mult, branch: RecEventHeader, field: M, range: [0, 10], width: 2.5}\n",
     ["tag 'mult'", "2.5"]),
    ("  - {name: trigger, branch: RecEventHeader, field: trig, edges: [0, 0.5, 1]}\n",
     ["trigger", "bool"]),
    ("  - {name: energy, branch: RecEventHeader, field: E, edges: [100, 200]}\n",
     ["tag 'energy'.edges: every value of RecEventHeader.E is outside the edges [100, 200]",
      "the values go from -5 to 60"]),
], ids=[
    "config branch written with a trailing dot",
    "fractional edges on an integer field",
    "range and width that make fractional edges on an integer field",
    "fractional edges on a bool field",
    "field with every value out of range",
])
def test_encode_file_rejects_a_bad_axis(tmp_path, tags, messages):
    with pytest.raises(Exception) as error:
        encode_sample(tmp_path, tags)
    for message in messages:
        assert message in str(error.value)


@pytest.mark.parametrize("tags", [
    "  - {name: mult, branch: RecEventHeader, field: M, edges: [0, 50.0, 100]}\n",
    "  - {name: energy, branch: RecEventHeader, field: E, edges: [55, 100]}\n",
], ids=[
    "whole-number edges written as decimals on an integer field",
    "one value inside the edges is enough",
])
def test_encode_file_accepts_a_good_axis(tmp_path, tags):
    assert encode_sample(tmp_path, tags).events == 8


def test_the_all_out_of_range_error_names_the_input_and_removes_its_tag_file(tmp_path):
    path = sample_file(tmp_path)
    config = sample_config(tmp_path, "  - {name: energy, branch: RecEventHeader, field: E, edges: [100, 200]}\n")
    with raises(path):
        cpp.EncodeFile(path, config, str(tmp_path))
    assert not os.path.exists(cpp.TagFilePath(str(tmp_path), path))


def test_a_field_with_only_nan_values_is_out_of_range(tmp_path):
    path = write_tree(tmp_path / "nan.analysistree.root", headers={"H": {"x": floats(NAN, NAN)}})
    config = sample_config(tmp_path, "  - {name: x, branch: H, field: x, edges: [0, 1]}\n")
    with raises("no value is a finite number"):
        cpp.EncodeFile(path, config, str(tmp_path))
