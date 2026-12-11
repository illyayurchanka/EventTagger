from support import *

pytestmark = needs_apps

ONE_AXIS = "input: {tree: rTree}\ntags:\n  - {name: x, branch: H, field: x, edges: [0, 1, 2, 3]}\n"


def run_in(folder, name, *arguments):
    write(pathlib.Path(folder) / "x.yaml", ONE_AXIS)
    return run(app(name), *arguments, cwd=folder)


def write_sample_config(folder):
    folder = pathlib.Path(folder)
    sample = write_sample(folder / "sample.analysistree.root")
    files = write_file_list(folder / "files.txt", [sample])
    config = write(folder / "sample.yaml",
                   f"input: {{tree: rTree, filelist: {files}}}\noutput: {{dir: {folder / 'out'}}}\n" + SAMPLE_AXES)
    return config, sample


@pytest.mark.parametrize("name, arguments, usage", [
    ("EventTagCodec", ["--help"], "encode -i config.yaml [-f files.txt] [-o output_dir]"),
    ("EventTagCodec", ["encode", "-h"], "encode -i config.yaml [-f files.txt] [-o output_dir]"),
    ("EventTagFilter", ["-h"], "-i config.yaml -t TAG -d DISTANCE"),
    ("EventTagViz", ["--help"], "-i config.yaml [-f files.txt] [-o output_dir]"),
])
def test_help_prints_the_usage_and_succeeds(tmp_path, name, arguments, usage):
    code, out = run_in(tmp_path, name, *arguments)
    assert code == 0
    assert out.startswith("Usage: ")
    assert usage in out


def test_codec_without_a_mode_prints_only_the_usage_and_fails(tmp_path):
    code, out = run_in(tmp_path, "EventTagCodec")
    assert code == 1
    assert out.startswith("Usage: ")


@pytest.mark.parametrize("name, arguments, message", [
    ("EventTagCodec", ["tag"], "unknown mode tag"),
    ("EventTagCodec", ["encode", "-x", "1"], "EventTagCodec encode: unknown option -x"),
    ("EventTagCodec", ["encode", "-i"], "EventTagCodec encode: missing value for -i"),
    ("EventTagCodec", ["decode", "-i", "a", "-i", "b", "01"], "EventTagCodec decode: -i given twice"),
    ("EventTagCodec", ["encode"], "EventTagCodec encode: missing -i"),
    ("EventTagCodec", ["encode", "-i", "x.yaml", "extra"], "EventTagCodec encode: unexpected argument extra"),
    ("EventTagCodec", ["encode", "-i", "x.yaml"], "EventTagCodec encode: no file list (-f or input.filelist in config)"),
    ("EventTagCodec", ["decode", "-i", "x.yaml"], "EventTagCodec decode: no TAG given"),
    ("EventTagFilter", ["-i", "x.yaml", "-t", "02", "-d", "abc"], "EventTagFilter: distance 'abc' is not a number"),
    ("EventTagFilter", ["-i", "x.yaml", "-t", "02", "-d", "1"], "EventTagFilter: no input.filelist in config"),
    ("EventTagViz", ["--out", "x"], "EventTagViz: unknown option --out"),
])
def test_usage_errors_print_the_message_and_the_usage_and_fail(tmp_path, name, arguments, message):
    code, out = run_in(tmp_path, name, *arguments)
    assert code == 1
    assert out.startswith(message + "\nUsage: ")


@pytest.mark.parametrize("name, arguments, message", [
    ("EventTagCodec", ["decode", "-i", "x.yaml", "2"], "EventTagCodec decode: tag '2'"),
    ("EventTagCodec", ["encode", "-i", "missing.yaml"], "EventTagCodec encode: config missing.yaml"),
    ("EventTagFilter", ["-i", "x.yaml", "-t", "02", "-d", "-1"], "EventTagFilter: distance -1"),
    ("EventTagFilter", ["-i", "x.yaml", "-t", "02", "-d", "-1"], "must be a number >= 0"),
])
def test_other_errors_print_the_message_without_the_usage_and_fail(tmp_path, name, arguments, message):
    code, out = run_in(tmp_path, name, *arguments)
    assert code == 1
    assert message in out
    assert "Usage:" not in out


def test_decode_prints_the_tag_and_the_interval_of_its_bin(tmp_path):
    code, out = run_in(tmp_path, "EventTagCodec", "decode", "-i", "x.yaml", "02")
    assert code == 0
    assert out.startswith("tag 02\n")
    assert "  H.x  1 <= x < 2  (bin 2 of 3)\n" in out


def test_decode_prints_one_interval_per_axis_for_each_tag(tmp_path):
    config, _ = write_sample_config(tmp_path)
    code, out = run(app("EventTagCodec"), "decode", "-i", config, "010201", "080301")
    assert code == 0
    assert out == ("tag 010201\n"
                   "  SimEventHeader.b     0 <= b < 2  (bin 1 of 8)\n"
                   "  RecEventHeader.M     50 <= M < 100  (bin 2 of 4)\n"
                   "  RecEventHeader.trig  0 <= trig < 1  (bin 1 of 2)\n"
                   "tag 080301\n"
                   "  SimEventHeader.b     14 <= b < 16  (bin 8 of 8)\n"
                   "  RecEventHeader.M     100 <= M < 400  (bin 3 of 4)\n"
                   "  RecEventHeader.trig  0 <= trig < 1  (bin 1 of 2)\n")


def test_encode_writes_the_sample_tags_to_the_tag_file(tmp_path):
    config, sample = write_sample_config(tmp_path)
    out_dir = str(tmp_path / "out")
    code, out = run(app("EventTagCodec"), "encode", "-i", config, "-f", tmp_path / "files.txt", "-o", out_dir)
    assert code == 0
    tag_file = str(cpp.TagFilePath(out_dir, sample))
    assert f"Tagging {sample}\n  8 events -> {tag_file}\n" in out
    assert read_tags(tag_file) == SAMPLE_TAGS


@pytest.mark.parametrize("flag, keys", [
    ([], ["evTree"]),
    (["-F", "root"], ["evTree"]),
    (["-F", "at"], ["Configuration", "evTree"]),
])
def test_encode_writes_the_tag_file_format_of_f(tmp_path, flag, keys):
    config, sample = write_sample_config(tmp_path)
    assert run(app("EventTagCodec"), "encode", "-i", config, *flag)[0] == 0
    tag_file = str(cpp.TagFilePath(str(tmp_path / "out"), sample))
    file = ROOT.TFile.Open(tag_file, "READ")
    assert sorted(key.GetName() for key in file.GetListOfKeys()) == keys
    file.Close()
    assert read_tags(tag_file) == SAMPLE_TAGS


def test_encode_rejects_an_unknown_format(tmp_path):
    config, sample = write_sample_config(tmp_path)
    code, out = run(app("EventTagCodec"), "encode", "-i", config, "-F", "csv")
    assert code != 0
    assert "tag file format 'csv': must be root or at" in out


def test_filter_prints_the_events_near_a_tag_and_their_count(tmp_path):
    config, sample = write_sample_config(tmp_path)
    assert run(app("EventTagCodec"), "encode", "-i", config)[0] == 0
    tag_file = str(cpp.TagFilePath(str(tmp_path / "out"), sample))
    code, out = run(app("EventTagFilter"), "-i", config, "-t", "010201", "-d", "1.5")
    assert code == 0
    assert out == (f"{tag_file}  0  000101  2\n"
                   f"{tag_file}  1  010102  2\n"
                   f"{tag_file}  2  010201  0\n"
                   f"{tag_file}  3  020202  2\n"
                   "4 events within distance 1.5 of 010201\n")


def test_viz_draws_the_sample_to_pdf_and_png(tmp_path):
    config, sample = write_sample_config(tmp_path)
    code, out = run(app("EventTagViz"), "-i", config)
    assert code == 0
    assert f"Reading {sample}\n  8 events\n" in out
    assert (tmp_path / "out" / "evtag_viz.pdf").exists()
    assert (tmp_path / "out" / "evtag_viz.png").exists()
