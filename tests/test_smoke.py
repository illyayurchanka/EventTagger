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
    near = cpp.EventDistanceTask(tagger, "010201", 1.5)
    manager = AT.TaskManager.GetInstance()
    manager.SetOwnsTasks(False)
    manager.ClearTasks()
    manager.AddTask(tagger)
    manager.AddTask(near)
    manager.Init([files], ["rTree"])
    manager.Run(-1)
    manager.Finish()
    manager.ClearTasks()
    assert read_tags(cpp.TagFilePath(f"{tmp_path}/out", sample)) == SAMPLE_TAGS
    assert read_mask(cpp.MaskFilePath(f"{tmp_path}/out", sample)) == [True] * 4 + [False] * 4


@needs_apps
def test_decode_app(tmp_path):
    config = write(tmp_path / "c.yaml", "input: {tree: rTree}\ntags:\n  - {name: x, branch: H, field: x, edges: [0, 1, 2, 3]}\n")
    code, out = run(app("EventTagCodec"), "decode", "-i", config, "02")
    assert code == 0
    assert "H.x  1 <= x < 2" in out
