from support import *


def test_sample_file_encodes_to_the_sample_tags(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    config = read_config(tmp_path, "input: {tree: rTree}\n" + SAMPLE_AXES)
    (tmp_path / "out").mkdir()
    assert cpp.EncodeFile(sample, config, str(tmp_path / "out")) == 8
    assert read_tags(cpp.TagFilePath(str(tmp_path / "out"), sample)) == SAMPLE_TAGS


@needs_task
def test_task_runs_in_the_task_manager(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    files = write_file_list(tmp_path / "files.txt", [sample])
    tagger = cpp.EventTagTask(write(tmp_path / "c.yaml", f"input: {{tree: rTree}}\noutput: {{dir: {tmp_path}/out}}\n" + SAMPLE_AXES))
    manager = AT.TaskManager.GetInstance()
    manager.SetOwnsTasks(False)
    manager.ClearTasks()
    manager.AddTask(tagger)
    manager.Init([files], ["rTree"])
    manager.Run(-1)
    manager.Finish()
    manager.ClearTasks()
    assert read_tags(cpp.TagFilePath(f"{tmp_path}/out", sample)) == SAMPLE_TAGS


@needs_apps
def test_decode_app(tmp_path):
    config = write(tmp_path / "c.yaml", "input: {tree: rTree}\ntags:\n  - {name: x, branch: H, field: x, edges: [0, 1, 2, 3]}\n")
    code, out = run(app("EventTagCodec"), "decode", "-i", config, "02")
    assert code == 0
    assert "H.x  1 <= x < 2" in out


@needs_task
@needs_root
def test_a_root_macro_can_include_only_the_selection_header(tmp_path):
    macro = write(tmp_path / "only_selection.C", """#include "EventTagSelection.hpp"
R__LOAD_LIBRARY(libEventTagTask)
void only_selection() {
  TagSelection selection(TagFilter("040203", 1.));
  std::cout << "bin " << BinOf(40201, 3, 1) << std::endl;
}
""")
    code, out = run_root(macro)
    assert "bin 2" in out, out
    assert "error:" not in out, out
