import os

from support import *

X_AXIS = "tags:\n  - {name: x, branch: H, field: x, edges: [0, 1, 2, 3]}\n"

pytestmark = needs_task


def tagger_config(folder, name, out_dir, axes=SAMPLE_AXES):
    text = "input: {tree: rTree}\n"
    if out_dir:
        text += f"output: {{dir: {out_dir}}}\n"
    return write(folder / f"{name}.yaml", text + axes)


def write_x(path, values):
    return write_tree(path, headers={"H": {"x": values}})


def one_sample_file(folder):
    sample = write_sample(folder / "sample.analysistree.root")
    return sample, write_file_list(folder / "files.txt", [sample])


def files_in(folder):
    return len(os.listdir(folder))


def run_job(tasks, file_list, first=0, count=-1, trees=("rTree",)):
    manager = AT.TaskManager.GetInstance()
    manager.SetOwnsTasks(False)
    manager.ClearTasks()
    for task in tasks:
        manager.AddTask(task)
    try:
        file_lists = [file_list] if isinstance(file_list, str) else list(file_list)
        manager.Init(file_lists, list(trees))
        if first == 0:
            manager.Run(count)
        else:
            manager.Run(first, count)
        manager.Finish()
    except Exception:
        manager.Finish()
        raise
    finally:
        manager.ClearTasks()


def event_cuts(variable, low, high):
    cuts = AT.Cuts("ev", [AT.RangeCut(variable, low, high, "")])
    ROOT.SetOwnership(cuts, False)
    return cuts


if HAS_TASK:

    class TagConsumer(AT.Task):
        def __init__(self, tagger):
            super().__init__()
            self.tagger = tagger
            self.tags = []
            self.channels = []
            self.events_without_particles = 0
            self.AddInputBranch("SimParticles")

        def Init(self):
            pointer = AT.TaskManager.GetInstance().GetChain().GetPointerToBranch("SimParticles")
            self.particles = ROOT.std.get["AnalysisTree::Particles*"](pointer)

        def Exec(self):
            self.tags.append(int(self.tagger.GetTag()))
            if not self.particles:
                self.events_without_particles += 1
                return
            self.channels.append(int(self.particles.GetNumberOfChannels()))

        def Finish(self):
            pass

    class SelectedEvents(AT.Task):
        def __init__(self, selection):
            super().__init__()
            self.selection = selection
            self.seen = 0
            self.passed = []

        def Init(self):
            pass

        def Exec(self):
            if self.selection.Pass():
                self.passed.append(self.seen)
            self.seen += 1

        def Finish(self):
            pass


@pytest.fixture(autouse=True)
def clean_task_manager():
    yield
    AT.TaskManager.GetInstance().ClearTasks()


@pytest.mark.parametrize("format, keys", [
    ("kRoot", ["evTree"]),
    ("kAnalysisTree", ["Configuration", "evTree"]),
])
def test_event_tag_task_writes_the_format_it_is_set_to(tmp_path, format, keys):
    sample, files = one_sample_file(tmp_path)
    task = cpp.EventTagTask(tagger_config(tmp_path, "format", tmp_path / "out"))
    assert task.GetFormat() == cpp.TagFileFormat.kRoot
    task.SetFormat(getattr(cpp.TagFileFormat, format))
    run_job([task], files)
    file = ROOT.TFile.Open(cpp.TagFilePath(str(tmp_path / "out"), sample), "READ")
    assert sorted(key.GetName() for key in file.GetListOfKeys()) == keys
    file.Close()
    assert read_tags(cpp.TagFilePath(str(tmp_path / "out"), sample)) == SAMPLE_TAGS


def test_event_tag_task_alone_writes_the_hand_computed_tags(tmp_path):
    sample, files = one_sample_file(tmp_path)
    task = cpp.EventTagTask(tagger_config(tmp_path, "alone", tmp_path / "out"))
    run_job([task], files)
    assert read_tags(cpp.TagFilePath(str(tmp_path / "out"), sample)) == SAMPLE_TAGS
    assert task.GetTag() == SAMPLE_TAGS[-1]


def test_a_consumer_after_event_tag_task_sees_the_current_tag_and_sim_particles(tmp_path):
    sample, files = one_sample_file(tmp_path)
    task = cpp.EventTagTask(tagger_config(tmp_path, "after", tmp_path / "out"))
    consumer = TagConsumer(task)
    run_job([task, consumer], files)
    assert consumer.tags == SAMPLE_TAGS
    assert consumer.events_without_particles == 0
    assert consumer.channels == [1] * 8


def test_a_consumer_before_event_tag_task_sees_the_previous_tag(tmp_path):
    sample, files = one_sample_file(tmp_path)
    task = cpp.EventTagTask(tagger_config(tmp_path, "before", tmp_path / "out"))
    consumer = TagConsumer(task)
    run_job([consumer, task], files)
    assert consumer.tags == [0] + SAMPLE_TAGS[:-1]
    assert consumer.events_without_particles == 0
    assert consumer.channels == [1] * 8


def test_three_files_get_one_tag_file_each_with_the_same_tags_as_encode_file(tmp_path):
    slices = [(0, 8), (5, 3), (1, 5)]
    inputs = [write_sample(tmp_path / f"in{i}.analysistree.root", first, count)
              for i, (first, count) in enumerate(slices)]
    out = str(tmp_path / "out")
    config = tagger_config(tmp_path, "files", out)
    task = cpp.EventTagTask(config)
    consumer = TagConsumer(task)
    run_job([task, consumer], write_file_list(tmp_path / "files.txt", inputs))

    all_tags = []
    for i, (sample, (first, count)) in enumerate(zip(inputs, slices)):
        expected = SAMPLE_TAGS[first:first + count]
        tags = read_tags(cpp.TagFilePath(out, sample))
        assert len(tags) == count, sample
        assert tags == expected, sample
        all_tags += expected

        encode_dir = tmp_path / f"encode{i}"
        encode_dir.mkdir()
        cpp.EncodeFile(sample, cpp.ReadConfig(config), str(encode_dir))
        assert read_tags(cpp.TagFilePath(str(encode_dir), sample)) == tags, sample
    assert files_in(out) == 3
    assert consumer.tags == all_tags
    assert consumer.channels == [1] * len(all_tags)


def test_fractional_edges_on_an_integer_field_throw_in_init(tmp_path):
    sample, files = one_sample_file(tmp_path)
    axes = "tags:\n  - {name: mult, branch: RecEventHeader, field: M, edges: [0, 49.5]}\n"
    task = cpp.EventTagTask(tagger_config(tmp_path, "frac_int", tmp_path / "out", axes))
    with raises("tag 'mult'"):
        run_job([task], files)


def test_init_throws_without_an_output_dir(tmp_path):
    sample, files = one_sample_file(tmp_path)
    task = cpp.EventTagTask(tagger_config(tmp_path, "no_dir", ""))
    assert task.GetOutputDir() == ""
    with raises("no output dir"):
        run_job([task], files)


def test_set_output_dir_overrides_the_output_dir_of_the_config(tmp_path):
    sample, files = one_sample_file(tmp_path)
    task = cpp.EventTagTask(tagger_config(tmp_path, "override", tmp_path / "from_config"))
    assert task.GetOutputDir() == str(tmp_path / "from_config")
    task.SetOutputDir(str(tmp_path / "from_setter"))
    run_job([task], files)
    assert read_tags(cpp.TagFilePath(str(tmp_path / "from_setter"), sample)) == SAMPLE_TAGS
    assert not (tmp_path / "from_config").exists()


def test_a_config_with_10_tags_throws_in_the_constructor(tmp_path):
    axes = "tags:\n" + "".join(
        f"  - {{name: b{i}, branch: SimEventHeader, field: b, edges: [0, 1]}}\n" for i in range(10))
    with raises("no more than 9 tags"):
        cpp.EventTagTask(tagger_config(tmp_path, "ten", tmp_path / "out", axes))


@pytest.mark.parametrize("branch, field, message", [
    ("NoSuchHeader", "b", "NoSuchHeader"),
    ("SimEventHeader", "nope", "tag 'x'.field: no field nope in SimEventHeader"),
])
def test_a_missing_branch_or_field_throws_in_init(tmp_path, branch, field, message):
    sample, files = one_sample_file(tmp_path)
    axes = f"tags:\n  - {{name: x, branch: {branch}, field: {field}, edges: [0, 1]}}\n"
    task = cpp.EventTagTask(tagger_config(tmp_path, "missing", tmp_path / "out", axes))
    with raises(message):
        run_job([task], files)


def test_fields_are_looked_up_per_file_so_x_y_and_y_x_give_the_same_tags_as_encode_file(tmp_path):
    xy = write_tree(tmp_path / "xy.analysistree.root", headers={"H": {"x": [0.5, 1.5], "y": [2.5, 2.5]}})
    yx = write_tree(tmp_path / "yx.analysistree.root", headers={"H": {"y": [2.5, 2.5], "x": [0.5, 1.5]}})
    out = str(tmp_path / "out")
    config = tagger_config(tmp_path, "order", out, X_AXIS)
    task = cpp.EventTagTask(config)
    run_job([task], write_file_list(tmp_path / "files.txt", [xy, yx]))
    for i, sample in enumerate([xy, yx]):
        encode_dir = tmp_path / f"encode{i}"
        encode_dir.mkdir()
        cpp.EncodeFile(sample, cpp.ReadConfig(config), str(encode_dir))
        encoded = read_tags(cpp.TagFilePath(str(encode_dir), sample))
        assert read_tags(cpp.TagFilePath(out, sample)) == encoded, sample
        assert encoded == [1, 2], sample


def test_a_later_file_without_the_field_gives_an_error_that_names_the_file_and_the_tag(tmp_path):
    good = write_x(tmp_path / "good.analysistree.root", [0.5])
    bad = write_tree(tmp_path / "bad.analysistree.root", headers={"H": {"z": [0.5]}})
    task = cpp.EventTagTask(tagger_config(tmp_path, "later_missing", tmp_path / "out", X_AXIS))
    with raises(f"{bad}: tag 'x'.field: no field x in H"):
        run_job([task], write_file_list(tmp_path / "files.txt", [good, bad]))


def test_event_cuts_on_event_tag_task_throw_in_init(tmp_path):
    sample = write_x(tmp_path / "a.analysistree.root", [0.5, 1.5])
    task = cpp.EventTagTask(tagger_config(tmp_path, "cuts", tmp_path / "out", X_AXIS))
    task.SetEventCuts(event_cuts("H.x", 1, 3))
    with raises("EventTagTask must see every event: remove its event cuts"):
        run_job([task], write_file_list(tmp_path / "files.txt", [sample]))


def test_run_from_n_throws(tmp_path):
    a = write_x(tmp_path / "a.analysistree.root", [0.5, 1.5])
    b = write_x(tmp_path / "b.analysistree.root", [2.5, 2.5])
    task = cpp.EventTagTask(tagger_config(tmp_path, "run_from", tmp_path / "out", X_AXIS))
    with raises(f"entry 0 of {a} was skipped"):
        run_job([task], write_file_list(tmp_path / "files.txt", [a, b]), 1, 3)


NEAR_090302 = ("090302", 1.5)


def encode_all(config, samples, out_dir):
    out_dir.mkdir(exist_ok=True)
    for sample in samples:
        cpp.EncodeFile(sample, cpp.ReadConfig(config), str(out_dir), cpp.TagFileFormat.kAnalysisTree)
    return [cpp.TagFilePath(str(out_dir), sample) for sample in samples]


def run_selected(tmp_path, samples, tag_files):
    selected = SelectedEvents(cpp.TagSelection(cpp.TagFilter(*NEAR_090302)))
    files = write_file_list(tmp_path / "files.txt", samples)
    tags = write_file_list(tmp_path / "tags.txt", tag_files)
    run_job([selected], [files, tags], trees=("rTree", cpp.kTagTree))
    return selected.passed


def test_a_tag_selection_passes_the_events_whose_friended_tags_pass_the_filter(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    config = tagger_config(tmp_path, "select", "")
    assert run_selected(tmp_path, [sample], encode_all(config, [sample], tmp_path / "out")) == [4, 5]


def test_a_tag_selection_follows_the_chain_into_the_next_file(tmp_path):
    first = write_sample(tmp_path / "first.analysistree.root", 0, 5)
    second = write_sample(tmp_path / "second.analysistree.root", 5, 3)
    config = tagger_config(tmp_path, "select_two", "")
    tag_files = encode_all(config, [first, second], tmp_path / "out")
    assert run_selected(tmp_path, [first, second], tag_files) == [4, 5]


def test_a_tag_selection_reads_the_tag_files_event_tag_task_wrote(tmp_path):
    sample, files = one_sample_file(tmp_path)
    task = cpp.EventTagTask(tagger_config(tmp_path, "write", tmp_path / "out"))
    task.SetFormat(cpp.TagFileFormat.kAnalysisTree)
    run_job([task], files)
    AT.TaskManager.GetInstance().ClearTasks()
    assert run_selected(tmp_path, [sample], [cpp.TagFilePath(str(tmp_path / "out"), sample)]) == [4, 5]


def test_a_tag_selection_on_event_tag_task_passes_the_same_events(tmp_path):
    sample, files = one_sample_file(tmp_path)
    task = cpp.EventTagTask(tagger_config(tmp_path, "select_task", tmp_path / "out"))
    selected = SelectedEvents(cpp.TagSelection(cpp.TagFilter(*NEAR_090302), task))
    run_job([task, selected], files)
    assert selected.passed == [4, 5]


def test_a_tag_selection_throws_when_the_tag_files_are_in_another_order(tmp_path):
    first = write_sample(tmp_path / "first.analysistree.root", 0, 4)
    second = write_sample(tmp_path / "second.analysistree.root", 4, 4)
    config = tagger_config(tmp_path, "order", "")
    first_tags, second_tags = encode_all(config, [first, second], tmp_path / "out")
    with raises(f"{first} is read with the tag file {second_tags}"):
        run_selected(tmp_path, [first, second], [second_tags, first_tags])


def test_a_tag_selection_throws_when_a_tag_file_has_another_number_of_events(tmp_path):
    sample = write_sample(tmp_path / "sample.analysistree.root")
    (tmp_path / "shorter").mkdir()
    shorter = write_sample(tmp_path / "shorter" / "sample.analysistree.root", 0, 5)
    [tag_file] = encode_all(tagger_config(tmp_path, "short", ""), [shorter], tmp_path / "out")
    with raises(f"{sample} has 8 events, its tag file {tag_file} has 5"):
        run_selected(tmp_path, [sample], [tag_file])


def test_a_tag_selection_without_the_friend_tree_says_how_to_add_it(tmp_path):
    sample, files = one_sample_file(tmp_path)
    selected = SelectedEvents(cpp.TagSelection(cpp.TagFilter(*NEAR_090302)))
    with raises("no friend tree 'evTree'"):
        run_job([selected], files)
