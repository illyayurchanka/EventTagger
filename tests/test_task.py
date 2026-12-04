import gc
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
        init_from_files = manager.Init.__overload__("const std::vector<std::string>&, const std::vector<std::string>&")
        init_from_files([file_list], ["rTree"])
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
    cuts = AT.Cuts("ev", [AT.RangeCut(variable, low, high)])
    ROOT.SetOwnership(cuts, False)
    return cuts


class Thrower(AT.Task):
    def __init__(self):
        super().__init__()

    def Init(self):
        pass

    def Exec(self):
        raise RuntimeError("no room left")

    def Finish(self):
        pass


def run_job_without_finish(tasks, file_list):
    manager = AT.TaskManager.GetInstance()
    manager.SetOwnsTasks(False)
    manager.ClearTasks()
    for task in tasks:
        manager.AddTask(task)
    try:
        init_from_files = manager.Init.__overload__("const std::vector<std::string>&, const std::vector<std::string>&")
        init_from_files([file_list], ["rTree"])
        manager.Run()
    except Exception:
        manager.ClearTasks()
        manager.Finish()
        raise
    manager.ClearTasks()


def destroy(*tasks):
    for task in tasks:
        task.__destruct__()
    gc.collect()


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


def test_an_exception_from_another_task_s_exec_leaves_no_tag_file(tmp_path):
    sample, files = one_sample_file(tmp_path)
    out = str(tmp_path / "out")
    task = cpp.EventTagTask(tagger_config(tmp_path, "thrower", out))
    thrower = Thrower()
    with raises("no room left"):
        run_job_without_finish([task, thrower], files)
    destroy(thrower, task)
    assert not os.path.exists(cpp.TagFilePath(out, sample))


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
        encoded = cpp.EncodeFile(sample, cpp.ReadConfig(config), str(encode_dir))
        assert read_tags(encoded.output) == tags, sample
    assert files_in(out) == 3
    assert consumer.tags == all_tags
    assert consumer.channels == [1] * len(all_tags)


def test_two_inputs_with_the_same_file_name_throw_in_init_and_write_nothing(tmp_path):
    inputs = [str(tmp_path / "r1" / "a.analysistree.root"), str(tmp_path / "r2" / "a.analysistree.root")]
    for sample in inputs:
        os.makedirs(os.path.dirname(sample))
        write_sample(sample)
    out = str(tmp_path / "out")
    task = cpp.EventTagTask(tagger_config(tmp_path, "same_name", out))
    with raises(f"{inputs[0]} and {inputs[1]}"):
        run_job([task], write_file_list(tmp_path / "files.txt", inputs))
    assert not os.path.exists(cpp.TagFilePath(out, inputs[0]))


def test_a_file_with_every_value_of_a_tag_out_of_range_throws_and_leaves_no_tag_file(tmp_path):
    inputs = [write_x(tmp_path / "in0.analysistree.root", [0.5, 1.5]),
              write_x(tmp_path / "in1.analysistree.root", [7., -2.])]
    out = str(tmp_path / "out")
    task = cpp.EventTagTask(tagger_config(tmp_path, "allout", out, X_AXIS))
    with raises(f"{inputs[1]}: tag 'x'.edges: every value of H.x is outside the edges [0, 3]"):
        run_job([task], write_file_list(tmp_path / "files.txt", inputs))
    assert read_tags(cpp.TagFilePath(out, inputs[0])) == [1, 2]
    assert not os.path.exists(cpp.TagFilePath(out, inputs[1]))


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
        encoded = cpp.EncodeFile(sample, cpp.ReadConfig(config), str(encode_dir))
        assert read_tags(cpp.TagFilePath(out, sample)) == read_tags(encoded.output), sample
        assert read_tags(encoded.output) == [1, 2], sample


def test_a_later_file_without_the_field_gives_an_error_that_names_the_file_and_the_tag(tmp_path):
    good = write_x(tmp_path / "good.analysistree.root", [0.5])
    bad = write_tree(tmp_path / "bad.analysistree.root", headers={"H": {"z": [0.5]}})
    task = cpp.EventTagTask(tagger_config(tmp_path, "later_missing", tmp_path / "out", X_AXIS))
    with raises(f"{bad}: tag 'x'.field: no field x in H"):
        run_job([task], write_file_list(tmp_path / "files.txt", [good, bad]))


@pytest.mark.parametrize("values, message", [
    ([0.5, 1.5, 2.5, 0.5], "must see every event: entry 0 of {sample} was skipped"),
    ([1.5, 1.5, 0.5], "entry 2 of {sample}"),
])
def test_event_cuts_on_event_tag_task_throw_and_leave_no_tag_file(tmp_path, values, message):
    sample = write_x(tmp_path / "a.analysistree.root", values)
    out = str(tmp_path / "out")
    task = cpp.EventTagTask(tagger_config(tmp_path, "cuts", out, X_AXIS))
    cuts = event_cuts("H.x", 1, 3)
    task.SetEventCuts(cuts)
    with raises(message.format(sample=sample)):
        run_job([task], write_file_list(tmp_path / "files.txt", [sample]))
    assert not os.path.exists(cpp.TagFilePath(out, sample))


def test_run_n_shorter_than_the_input_keeps_complete_tag_files_and_drops_the_partial_one(tmp_path):
    a = write_x(tmp_path / "a.analysistree.root", [0.5, 1.5])
    b = write_x(tmp_path / "b.analysistree.root", [2.5, 2.5])
    out = str(tmp_path / "out")
    task = cpp.EventTagTask(tagger_config(tmp_path, "run_n", out, X_AXIS))
    with raises(f"entry 1 of {b}"):
        run_job([task], write_file_list(tmp_path / "files.txt", [a, b]), 0, 3)
    assert read_tags(cpp.TagFilePath(out, a)) == [1, 2]
    assert not os.path.exists(cpp.TagFilePath(out, b))


def test_run_from_n_throws_and_leaves_no_tag_file(tmp_path):
    a = write_x(tmp_path / "a.analysistree.root", [0.5, 1.5])
    b = write_x(tmp_path / "b.analysistree.root", [2.5, 2.5])
    files = write_file_list(tmp_path / "files.txt", [a, b])
    out = str(tmp_path / "out")
    inside = cpp.EventTagTask(tagger_config(tmp_path, "run_from", out, X_AXIS))
    with raises(f"entry 0 of {a}"):
        run_job([inside], files, 1, 3)
    assert not os.path.exists(cpp.TagFilePath(out, a))

    later = cpp.EventTagTask(tagger_config(tmp_path, "run_from_later", tmp_path / "out2", X_AXIS))
    with raises(f"entry 0 of {a}"):
        run_job([later], files, 2, 2)
    assert files_in(tmp_path / "out2") == 0


def test_empty_input_files_get_a_tag_file_with_0_entries(tmp_path):
    a = write_x(tmp_path / "a.analysistree.root", [0.5, 0.5, 0.5])
    empty = write_x(tmp_path / "empty.analysistree.root", [])
    c = write_x(tmp_path / "c.analysistree.root", [2.5, 2.5])
    out = str(tmp_path / "out")
    task = cpp.EventTagTask(tagger_config(tmp_path, "empty", out, X_AXIS))
    run_job([task], write_file_list(tmp_path / "files.txt", [a, empty, c]))
    assert read_tags(cpp.TagFilePath(out, a)) == [1, 1, 1]
    assert read_tags(cpp.TagFilePath(out, empty)) == []
    assert read_tags(cpp.TagFilePath(out, c)) == [3, 3]
    assert files_in(out) == 3

    empty2 = write_x(tmp_path / "empty2.analysistree.root", [])
    out_empty = str(tmp_path / "out_empty")
    only_empty = cpp.EventTagTask(tagger_config(tmp_path, "only_empty", out_empty, X_AXIS))
    run_job([only_empty], write_file_list(tmp_path / "files_empty.txt", [empty, empty2]))
    assert read_tags(cpp.TagFilePath(out_empty, empty)) == []
    assert read_tags(cpp.TagFilePath(out_empty, empty2)) == []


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


def test_event_distance_task_writes_one_mask_per_input_including_empty_inputs(tmp_path):
    a = write_x(tmp_path / "a.analysistree.root", [0.5, 1.5, 2.5])
    empty = write_x(tmp_path / "empty.analysistree.root", [])
    c = write_x(tmp_path / "c.analysistree.root", [2.5, -1.])
    out = str(tmp_path / "out")
    tagger = cpp.EventTagTask(tagger_config(tmp_path, "distance_files", out, X_AXIS))
    near = cpp.EventDistanceTask(tagger, "02", 0.)
    run_job([tagger, near], write_file_list(tmp_path / "files.txt", [a, empty, c]))
    assert read_mask(cpp.MaskFilePath(out, a)) == [False, True, False]
    assert read_mask(cpp.MaskFilePath(out, empty)) == []
    assert read_mask(cpp.MaskFilePath(out, c)) == [False, False]
    assert files_in(out) == 6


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


def test_a_file_event_tag_task_rejects_gets_no_mask_and_the_files_before_it_keep_theirs(tmp_path):
    inputs = [write_x(tmp_path / "in0.analysistree.root", [0.5, 1.5]),
              write_x(tmp_path / "in1.analysistree.root", [7., -2.]),
              write_x(tmp_path / "in2.analysistree.root", [0.5])]
    out = str(tmp_path / "out")
    tagger = cpp.EventTagTask(tagger_config(tmp_path, "distance_allout", out, X_AXIS))
    near = cpp.EventDistanceTask(tagger, "01", 0.)
    with pytest.raises(Exception):
        run_job([tagger, near], write_file_list(tmp_path / "files.txt", inputs))
    destroy(near, tagger)
    assert read_mask(cpp.MaskFilePath(out, inputs[0])) == [True, False]
    assert not os.path.exists(cpp.MaskFilePath(out, inputs[1]))
    assert not os.path.exists(cpp.MaskFilePath(out, inputs[2]))


def test_run_n_shorter_than_the_input_drops_the_partial_mask(tmp_path):
    a = write_x(tmp_path / "a.analysistree.root", [0.5, 1.5])
    b = write_x(tmp_path / "b.analysistree.root", [2.5, 2.5])
    out = str(tmp_path / "out")
    tagger = cpp.EventTagTask(tagger_config(tmp_path, "distance_run_n", out, X_AXIS))
    near = cpp.EventDistanceTask(tagger, "03", 0.)
    with pytest.raises(Exception):
        run_job([tagger, near], write_file_list(tmp_path / "files.txt", [a, b]), 0, 3)
    destroy(near, tagger)
    assert read_mask(cpp.MaskFilePath(out, a)) == [False, False]
    assert not os.path.exists(cpp.MaskFilePath(out, b))
