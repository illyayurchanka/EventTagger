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


def run_job(tasks, file_list, first=0, count=-1):
    manager = AT.TaskManager.GetInstance()
    manager.SetOwnsTasks(False)
    manager.ClearTasks()
    for task in tasks:
        manager.AddTask(task)
    try:
        manager.Init([file_list], ["rTree"])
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


@pytest.fixture(autouse=True)
def clean_task_manager():
    yield
    AT.TaskManager.GetInstance().ClearTasks()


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


def test_event_distance_task_after_event_tag_task_writes_a_mask_of_the_events_within_the_distance(tmp_path):
    sample, files = one_sample_file(tmp_path)
    out = str(tmp_path / "out")
    tagger = cpp.EventTagTask(tagger_config(tmp_path, "distance", out))
    near = cpp.EventDistanceTask(tagger, "010201", 1.5)
    assert near.GetCenter() == 10201
    run_job([tagger, near], files)
    assert read_tags(cpp.TagFilePath(out, sample)) == SAMPLE_TAGS
    assert read_mask(cpp.MaskFilePath(out, sample)) == [True, True, True, True, False, False, False, False]
    assert not near.IsNear()


def test_event_distance_task_writes_one_mask_per_input(tmp_path):
    a = write_x(tmp_path / "a.analysistree.root", [0.5, 1.5, 2.5])
    c = write_x(tmp_path / "c.analysistree.root", [2.5, -1.])
    out = str(tmp_path / "out")
    tagger = cpp.EventTagTask(tagger_config(tmp_path, "distance_files", out, X_AXIS))
    near = cpp.EventDistanceTask(tagger, "02", 0.)
    run_job([tagger, near], write_file_list(tmp_path / "files.txt", [a, c]))
    assert read_mask(cpp.MaskFilePath(out, a)) == [False, True, False]
    assert read_mask(cpp.MaskFilePath(out, c)) == [False, False]
    assert files_in(out) == 4


@pytest.mark.parametrize("center, distance, message", [
    ("0102", 1., "EventDistanceTask: "),
    ("02", -1., "must be a number >= 0"),
])
def test_event_distance_task_rejects_a_bad_tag_or_distance_in_the_constructor(tmp_path, center, distance, message):
    tagger = cpp.EventTagTask(tagger_config(tmp_path, "distance_bad", tmp_path / "out", X_AXIS))
    with raises(message):
        cpp.EventDistanceTask(tagger, center, distance)


def test_event_distance_task_without_its_event_tag_task_before_it_throws_in_init(tmp_path):
    sample, files = one_sample_file(tmp_path)
    out = str(tmp_path / "out")
    tagger = cpp.EventTagTask(tagger_config(tmp_path, "distance_order", out))
    near = cpp.EventDistanceTask(tagger, "010201", 1.)
    with raises("before it"):
        run_job([near], files)
    with raises("before it"):
        run_job([near, tagger], files)
    assert not os.path.exists(cpp.MaskFilePath(out, sample))


def test_event_distance_task_with_event_cuts_throws_in_init(tmp_path):
    sample, files = one_sample_file(tmp_path)
    tagger = cpp.EventTagTask(tagger_config(tmp_path, "distance_cuts", tmp_path / "out"))
    near = cpp.EventDistanceTask(tagger, "010201", 1.)
    cuts = event_cuts("SimEventHeader.b", 0, 4)
    near.SetEventCuts(cuts)
    with raises("must see every event"):
        run_job([tagger, near], files)