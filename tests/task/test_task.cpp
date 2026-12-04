#include "doctest.h"

#include <filesystem>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <AnalysisTree/Cuts.hpp>
#include <AnalysisTree/Detector.hpp>
#include <AnalysisTree/SimpleCut.hpp>
#include <AnalysisTree/TaskManager.hpp>

#include "EventDistanceTask.hpp"
#include "EventTagTask.hpp"
#include "TestFiles.hpp"
#include "TestTree.hpp"
#include "config/EventTagConfig.hpp"
#include "distance/EventTagDistance.hpp"
#include "output/EventTagOutput.hpp"

namespace fs = std::filesystem;

namespace {
const std::vector<ULong64_t> kSampleTags{101, 10102, 10201, 20202, 80301, 90302, 90501, 40502};

const std::string kAxes = R"(
tags:
  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], width: 2}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}
  - {name: trig, branch: RecEventHeader, field: trig, edges: [0, 1, 2]}
)";

std::string Yaml(const std::string& name, const std::string& out_dir, const std::string& axes = kAxes) {
  std::string text = "input: {tree: rTree}\n";
  if (!out_dir.empty()) text += "output: {dir: " + out_dir + "}\n";
  return WriteYaml("task_" + name, text + axes);
}

TreeSpec Slice(std::size_t from, std::size_t n) {
  TreeSpec spec = SampleSpec();
  for (auto& b : spec.branches)
    for (auto& f : b.fields)
      f.values = std::vector<double>(f.values.begin() + static_cast<long>(from), f.values.begin() + static_cast<long>(from + n));
  return spec;
}

std::vector<ULong64_t> SampleTags(std::size_t from, std::size_t n) {
  return {kSampleTags.begin() + static_cast<long>(from), kSampleTags.begin() + static_cast<long>(from + n)};
}

struct Seen {
  std::vector<ULong64_t> tags;
  std::vector<std::size_t> channels;
  int null_particles{0};
};

class TagConsumer : public AnalysisTree::Task {
 public:
  TagConsumer(const EventTagTask& tagger, Seen& seen) : fTagger(tagger), fSeen(seen) { AddInputBranch("SimParticles"); }

  void Init() override {
    fParticles = ANALYSISTREE_UTILS_GET<AnalysisTree::Particles*>(
        AnalysisTree::TaskManager::GetInstance()->GetChain()->GetPointerToBranch("SimParticles"));
  }

  void Exec() override {
    fSeen.tags.push_back(fTagger.GetTag());
    if (!fParticles) {
      ++fSeen.null_particles;
      return;
    }
    fSeen.channels.push_back(fParticles->GetNumberOfChannels());
  }

  void Finish() override {}

 private:
  const EventTagTask& fTagger;
  Seen& fSeen;
  AnalysisTree::Particles* fParticles{nullptr};
};

class Thrower : public AnalysisTree::Task {
 public:
  void Init() override {}
  void Exec() override { throw std::runtime_error("no room left"); }
  void Finish() override {}
};

void RunJob(const std::vector<AnalysisTree::Task*>& tasks, const std::string& filelist, long long from = 0, long long n = -1) {
  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->SetOwnsTasks(false);
  man->ClearTasks();
  for (auto* t : tasks) man->AddTask(t);
  try {
    man->Init({filelist}, {"rTree"});
    if (from == 0) man->Run(n);
    else man->Run(from, n);
    man->Finish();
  } catch (...) {
    man->Finish();
    man->ClearTasks();
    throw;
  }
  man->ClearTasks();
}

void RunJobWithoutFinish(const std::vector<AnalysisTree::Task*>& tasks, const std::string& filelist) {
  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->SetOwnsTasks(false);
  man->ClearTasks();
  for (auto* t : tasks) man->AddTask(t);
  try {
    man->Init({filelist}, {"rTree"});
    man->Run();
  } catch (...) {
    man->ClearTasks();
    man->Finish();
    throw;
  }
  man->ClearTasks();
}

TreeSpec Header(const std::vector<FieldSpec>& fields) {
  TreeSpec spec;
  spec.branches = {{"H", AnalysisTree::DetType::kEventHeader, fields}};
  return spec;
}

TreeSpec X(const std::vector<double>& x) { return Header({{"x", AnalysisTree::Types::kFloat, x}}); }

const std::string kX = "tags:\n  - {name: x, branch: H, field: x, edges: [0, 1, 2, 3]}\n";

struct Sample {
  std::string dir, input, filelist;
};

Sample OneFile(const std::string& name) {
  Sample s;
  s.dir = FreshDir("task_" + name);
  s.input = s.dir + "/sample.analysistree.root";
  WriteTree(s.input, SampleSpec());
  s.filelist = WriteFileList(s.dir + "/files.txt", {s.input});
  return s;
}
}

TEST_CASE("EventTagTask alone writes the hand-computed tags") {
  const Sample s = OneFile("alone");
  EventTagTask task(Yaml("alone", s.dir + "/out"));
  RunJob({&task}, s.filelist);
  CHECK(ReadTags(TagFilePath(s.dir + "/out", s.input)) == kSampleTags);
  CHECK(task.GetTag() == kSampleTags.back());
}

TEST_CASE("a consumer after EventTagTask sees the current tag and SimParticles") {
  const Sample s = OneFile("after");
  EventTagTask task(Yaml("after", s.dir + "/out"));
  Seen seen;
  TagConsumer consumer(task, seen);
  RunJob({&task, &consumer}, s.filelist);
  CHECK(seen.tags == kSampleTags);
  CHECK(seen.null_particles == 0);
  CHECK(seen.channels == std::vector<std::size_t>(8, 1));
}

TEST_CASE("a consumer before EventTagTask sees the previous tag") {
  const Sample s = OneFile("before");
  EventTagTask task(Yaml("before", s.dir + "/out"));
  Seen seen;
  TagConsumer consumer(task, seen);
  RunJob({&consumer, &task}, s.filelist);
  std::vector<ULong64_t> previous{0};
  previous.insert(previous.end(), kSampleTags.begin(), kSampleTags.end() - 1);
  CHECK(seen.tags == previous);
  CHECK(seen.null_particles == 0);
  CHECK(seen.channels == std::vector<std::size_t>(8, 1));
}

TEST_CASE("an exception from another task's Exec leaves no tag file") {
  const Sample s = OneFile("thrower");
  {
    EventTagTask task(Yaml("thrower", s.dir + "/out"));
    Thrower thrower;
    CHECK_THROWS_WITH(RunJobWithoutFinish({&task, &thrower}, s.filelist), doctest::Contains("no room left"));
  }
  CHECK_FALSE(fs::exists(TagFilePath(s.dir + "/out", s.input)));
}

TEST_CASE("three files: one tag file each, right counts, no shift, same as EncodeFile") {
  const std::string dir = FreshDir("task_files");
  const std::vector<std::pair<std::size_t, std::size_t>> slices{{0, 8}, {5, 3}, {1, 5}};
  std::vector<std::string> inputs;
  for (std::size_t i = 0; i < slices.size(); ++i) {
    inputs.push_back(dir + "/in" + std::to_string(i) + ".analysistree.root");
    WriteTree(inputs.back(), Slice(slices[i].first, slices[i].second));
  }
  const std::string out = dir + "/out";
  const std::string cfg_path = Yaml("files", out);
  EventTagTask task(cfg_path);
  Seen seen;
  TagConsumer consumer(task, seen);
  RunJob({&task, &consumer}, WriteFileList(dir + "/files.txt", inputs));

  std::vector<ULong64_t> all;
  for (std::size_t i = 0; i < inputs.size(); ++i) {
    CAPTURE(inputs[i]);
    const std::vector<ULong64_t> expected = SampleTags(slices[i].first, slices[i].second);
    const std::string tag_file = TagFilePath(out, inputs[i]);
    const std::vector<ULong64_t> tags = ReadTags(tag_file);
    CHECK(tags.size() == slices[i].second);
    CHECK(tags == expected);
    all.insert(all.end(), expected.begin(), expected.end());

    const EncodeResult r = EncodeFile(inputs[i], ReadConfig(cfg_path), FreshDir("task_files_encode"));
    CHECK(ReadTags(r.output) == tags);
  }
  CHECK(std::distance(fs::directory_iterator(out), fs::directory_iterator()) == 3);
  CHECK(seen.tags == all);
  CHECK(seen.channels == std::vector<std::size_t>(all.size(), 1));
}

TEST_CASE("two inputs with the same file name throw in Init and write nothing") {
  const std::string dir = FreshDir("task_same_name");
  const std::vector<std::string> inputs{dir + "/r1/a.analysistree.root", dir + "/r2/a.analysistree.root"};
  for (const auto& in : inputs) {
    fs::create_directories(fs::path(in).parent_path());
    WriteTree(in, SampleSpec());
  }
  const std::string out = dir + "/out";
  EventTagTask task(Yaml("same_name", out));
  const std::string both = inputs[0] + " and " + inputs[1];
  CHECK_THROWS_WITH(RunJob({&task}, WriteFileList(dir + "/files.txt", inputs)), doctest::Contains(both.c_str()));
  CHECK_FALSE(fs::exists(TagFilePath(out, inputs[0])));
}

TEST_CASE("a file with every value of a tag out of range throws and leaves no tag file") {
  const std::string dir = FreshDir("task_allout");
  const std::vector<std::string> inputs{dir + "/in0.analysistree.root", dir + "/in1.analysistree.root"};
  WriteTree(inputs[0], X({0.5, 1.5}));
  WriteTree(inputs[1], X({7., -2.}));
  const std::string out = dir + "/out";
  EventTagTask task(Yaml("allout", out, kX));
  CHECK_THROWS_WITH(RunJob({&task}, WriteFileList(dir + "/files.txt", inputs)),
                    doctest::Contains((inputs[1] + ": tag 'x': every value of H.x is outside the edges [0, 3]").c_str()));
  CHECK(ReadTags(TagFilePath(out, inputs[0])) == std::vector<ULong64_t>{1, 2});
  CHECK_FALSE(fs::exists(TagFilePath(out, inputs[1])));
}

TEST_CASE("fractional edges on an integer field throw in Init") {
  const Sample s = OneFile("frac_int");
  EventTagTask task(Yaml("frac_int", s.dir + "/out", "tags:\n  - {name: mult, branch: RecEventHeader, field: M, edges: [0, 49.5]}\n"));
  CHECK_THROWS_WITH(RunJob({&task}, s.filelist), doctest::Contains("tag 'mult'"));
}

TEST_CASE("Init throws without an output dir") {
  const Sample s = OneFile("no_dir");
  EventTagTask task(Yaml("no_dir", ""));
  CHECK(task.GetOutputDir().empty());
  CHECK_THROWS_WITH(RunJob({&task}, s.filelist), doctest::Contains("no output dir"));
}

TEST_CASE("SetOutputDir overrides output.dir") {
  const Sample s = OneFile("override");
  EventTagTask task(Yaml("override", s.dir + "/from_config"));
  CHECK(task.GetOutputDir() == s.dir + "/from_config");
  task.SetOutputDir(s.dir + "/from_setter");
  RunJob({&task}, s.filelist);
  CHECK(ReadTags(TagFilePath(s.dir + "/from_setter", s.input)) == kSampleTags);
  CHECK_FALSE(fs::exists(s.dir + "/from_config"));
}

TEST_CASE("a config with 10 tags throws in the constructor") {
  std::string axes = "tags:\n";
  for (int i = 0; i < 10; ++i) axes += "  - {name: b" + std::to_string(i) + ", branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK_THROWS_WITH(EventTagTask(Yaml("ten", FreshDir("task_ten"), axes)), doctest::Contains("no more than 9 tags"));
}

TEST_CASE("a missing branch or field throws in Init") {
  const Sample s = OneFile("missing");
  EventTagTask no_branch(Yaml("no_branch", s.dir + "/out",
                              "tags:\n  - {name: x, branch: NoSuchHeader, field: b, edges: [0, 1]}\n"));
  CHECK_THROWS_WITH(RunJob({&no_branch}, s.filelist), doctest::Contains("NoSuchHeader"));
  EventTagTask no_field(Yaml("no_field", s.dir + "/out",
                             "tags:\n  - {name: x, branch: SimEventHeader, field: nope, edges: [0, 1]}\n"));
  CHECK_THROWS_WITH(RunJob({&no_field}, s.filelist), doctest::Contains("tag 'x': no field nope in SimEventHeader"));
}

TEST_CASE("fields are looked up per file: {x,y} then {y,x} give the same tags as EncodeFile") {
  const std::string dir = FreshDir("task_order");
  const std::string xy = dir + "/xy.analysistree.root";
  const std::string yx = dir + "/yx.analysistree.root";
  WriteTree(xy, Header({{"x", AnalysisTree::Types::kFloat, {0.5, 1.5}}, {"y", AnalysisTree::Types::kFloat, {2.5, 2.5}}}));
  WriteTree(yx, Header({{"y", AnalysisTree::Types::kFloat, {2.5, 2.5}}, {"x", AnalysisTree::Types::kFloat, {0.5, 1.5}}}));
  const std::string cfg_path = Yaml("order", dir + "/out", kX);
  EventTagTask task(cfg_path);
  RunJob({&task}, WriteFileList(dir + "/files.txt", {xy, yx}));
  for (const auto& in : {xy, yx}) {
    CAPTURE(in);
    const EncodeResult r = EncodeFile(in, ReadConfig(cfg_path), FreshDir("task_order_encode"));
    CHECK(ReadTags(TagFilePath(dir + "/out", in)) == ReadTags(r.output));
    CHECK(ReadTags(r.output) == std::vector<ULong64_t>{1, 2});
  }
}

TEST_CASE("a later file without the field: the error names the file and the tag") {
  const std::string dir = FreshDir("task_later_missing");
  const std::string good = dir + "/good.analysistree.root";
  const std::string bad = dir + "/bad.analysistree.root";
  WriteTree(good, X({0.5}));
  WriteTree(bad, Header({{"z", AnalysisTree::Types::kFloat, {0.5}}}));
  EventTagTask task(Yaml("later_missing", dir + "/out", kX));
  const std::string expected = bad + ": tag 'x': no field x in H";
  CHECK_THROWS_WITH(RunJob({&task}, WriteFileList(dir + "/files.txt", {good, bad})), doctest::Contains(expected.c_str()));
}

TEST_CASE("event cuts on EventTagTask throw and leave no tag file") {
  const std::string dir = FreshDir("task_cuts");
  const std::string in = dir + "/a.analysistree.root";
  WriteTree(in, X({0.5, 1.5, 2.5, 0.5}));
  EventTagTask task(Yaml("cuts", dir + "/out", kX));
  task.SetEventCuts(new AnalysisTree::Cuts("ev", {AnalysisTree::RangeCut("H.x", 1, 3)}));
  const std::string expected = "must see every event: entry 0 of " + in + " was skipped";
  CHECK_THROWS_WITH(RunJob({&task}, WriteFileList(dir + "/files.txt", {in})), doctest::Contains(expected.c_str()));
  CHECK_FALSE(fs::exists(TagFilePath(dir + "/out", in)));
}

TEST_CASE("cuts that drop the last events of a file throw and leave no tag file") {
  const std::string dir = FreshDir("task_cuts_tail");
  const std::string in = dir + "/a.analysistree.root";
  WriteTree(in, X({1.5, 1.5, 0.5}));
  EventTagTask task(Yaml("cuts_tail", dir + "/out", kX));
  task.SetEventCuts(new AnalysisTree::Cuts("ev", {AnalysisTree::RangeCut("H.x", 1, 3)}));
  const std::string expected = "entry 2 of " + in;
  CHECK_THROWS_WITH(RunJob({&task}, WriteFileList(dir + "/files.txt", {in})), doctest::Contains(expected.c_str()));
  CHECK_FALSE(fs::exists(TagFilePath(dir + "/out", in)));
}

TEST_CASE("Run(n) shorter than the input keeps complete tag files and drops the partial one") {
  const std::string dir = FreshDir("task_run_n");
  const std::string a = dir + "/a.analysistree.root";
  const std::string b = dir + "/b.analysistree.root";
  WriteTree(a, X({0.5, 1.5}));
  WriteTree(b, X({2.5, 2.5}));
  EventTagTask task(Yaml("run_n", dir + "/out", kX));
  const std::string expected = "entry 1 of " + b;
  CHECK_THROWS_WITH(RunJob({&task}, WriteFileList(dir + "/files.txt", {a, b}), 0, 3), doctest::Contains(expected.c_str()));
  CHECK(ReadTags(TagFilePath(dir + "/out", a)) == std::vector<ULong64_t>{1, 2});
  CHECK_FALSE(fs::exists(TagFilePath(dir + "/out", b)));
}

TEST_CASE("Run(from, n) throws and leaves no tag file") {
  const std::string dir = FreshDir("task_run_from");
  const std::string a = dir + "/a.analysistree.root";
  const std::string b = dir + "/b.analysistree.root";
  WriteTree(a, X({0.5, 1.5}));
  WriteTree(b, X({2.5, 2.5}));
  EventTagTask inside(Yaml("run_from", dir + "/out", kX));
  const std::string expected = "entry 0 of " + a;
  CHECK_THROWS_WITH(RunJob({&inside}, WriteFileList(dir + "/files.txt", {a, b}), 1, 3), doctest::Contains(expected.c_str()));
  CHECK_FALSE(fs::exists(TagFilePath(dir + "/out", a)));
  EventTagTask later(Yaml("run_from_later", dir + "/out2", kX));
  CHECK_THROWS_WITH(RunJob({&later}, WriteFileList(dir + "/files.txt", {a, b}), 2, 2), doctest::Contains(expected.c_str()));
  CHECK(std::distance(fs::directory_iterator(dir + "/out2"), fs::directory_iterator()) == 0);
}

TEST_CASE("empty input files get a tag file with 0 entries") {
  const std::string dir = FreshDir("task_empty");
  const std::string a = dir + "/a.analysistree.root";
  const std::string empty = dir + "/empty.analysistree.root";
  const std::string c = dir + "/c.analysistree.root";
  WriteTree(a, X({0.5, 0.5, 0.5}));
  WriteTree(empty, X({}));
  WriteTree(c, X({2.5, 2.5}));
  EventTagTask task(Yaml("empty", dir + "/out", kX));
  RunJob({&task}, WriteFileList(dir + "/files.txt", {a, empty, c}));
  CHECK(ReadTags(TagFilePath(dir + "/out", a)) == std::vector<ULong64_t>(3, 1));
  CHECK(ReadTags(TagFilePath(dir + "/out", empty)).empty());
  CHECK(ReadTags(TagFilePath(dir + "/out", c)) == std::vector<ULong64_t>(2, 3));
  CHECK(std::distance(fs::directory_iterator(dir + "/out"), fs::directory_iterator()) == 3);

  const std::string empty2 = dir + "/empty2.analysistree.root";
  WriteTree(empty2, X({}));
  EventTagTask only_empty(Yaml("only_empty", dir + "/out_empty", kX));
  RunJob({&only_empty}, WriteFileList(dir + "/files_empty.txt", {empty, empty2}));
  CHECK(ReadTags(TagFilePath(dir + "/out_empty", empty)).empty());
  CHECK(ReadTags(TagFilePath(dir + "/out_empty", empty2)).empty());
}

TEST_CASE("EventDistanceTask after EventTagTask writes a mask of the events within the distance") {
  const Sample s = OneFile("distance");
  EventTagTask tagger(Yaml("distance", s.dir + "/out"));
  EventDistanceTask near(tagger, "010201", 1.5);
  CHECK(near.GetCenter() == 10201);
  RunJob({&tagger, &near}, s.filelist);
  CHECK(ReadTags(TagFilePath(s.dir + "/out", s.input)) == kSampleTags);
  CHECK(ReadMask(MaskFilePath(s.dir + "/out", s.input)) ==
        std::vector<bool>{true, true, true, true, false, false, false, false});
  CHECK_FALSE(near.IsNear());
}

TEST_CASE("EventDistanceTask writes one mask per input, empty inputs included") {
  const std::string dir = FreshDir("task_distance_files");
  const std::string a = dir + "/a.analysistree.root";
  const std::string empty = dir + "/empty.analysistree.root";
  const std::string c = dir + "/c.analysistree.root";
  WriteTree(a, X({0.5, 1.5, 2.5}));
  WriteTree(empty, X({}));
  WriteTree(c, X({2.5, -1.}));
  EventTagTask tagger(Yaml("distance_files", dir + "/out", kX));
  EventDistanceTask near(tagger, "02", 0.);
  RunJob({&tagger, &near}, WriteFileList(dir + "/files.txt", {a, empty, c}));
  CHECK(ReadMask(MaskFilePath(dir + "/out", a)) == std::vector<bool>{false, true, false});
  CHECK(ReadMask(MaskFilePath(dir + "/out", empty)).empty());
  CHECK(ReadMask(MaskFilePath(dir + "/out", c)) == std::vector<bool>{false, false});
  CHECK(std::distance(fs::directory_iterator(dir + "/out"), fs::directory_iterator()) == 6);
}

TEST_CASE("EventDistanceTask rejects a bad tag or distance in the constructor") {
  EventTagTask tagger(Yaml("distance_bad", FreshDir("task_distance_bad"), kX));
  CHECK_THROWS_WITH(EventDistanceTask(tagger, "0102", 1.), doctest::Contains("EventDistanceTask: "));
  CHECK_THROWS_WITH(EventDistanceTask(tagger, "02", -1.), doctest::Contains("must be a number >= 0"));
}

TEST_CASE("EventDistanceTask without its EventTagTask before it throws in Init") {
  const Sample s = OneFile("distance_order");
  EventTagTask tagger(Yaml("distance_order", s.dir + "/out"));
  EventDistanceTask near(tagger, "010201", 1.);
  CHECK_THROWS_WITH(RunJob({&near}, s.filelist), doctest::Contains("before it"));
  CHECK_THROWS_WITH(RunJob({&near, &tagger}, s.filelist), doctest::Contains("before it"));
  CHECK_FALSE(fs::exists(MaskFilePath(s.dir + "/out", s.input)));
}

TEST_CASE("EventDistanceTask with event cuts throws in Init") {
  const Sample s = OneFile("distance_cuts");
  EventTagTask tagger(Yaml("distance_cuts", s.dir + "/out"));
  EventDistanceTask near(tagger, "010201", 1.);
  near.SetEventCuts(new AnalysisTree::Cuts("ev", {AnalysisTree::RangeCut("SimEventHeader.b", 0, 4)}));
  CHECK_THROWS_WITH(RunJob({&tagger, &near}, s.filelist), doctest::Contains("must see every event"));
}

TEST_CASE("a file EventTagTask rejects gets no mask, the files before it keep theirs") {
  const std::string dir = FreshDir("task_distance_allout");
  const std::vector<std::string> inputs{dir + "/in0.analysistree.root", dir + "/in1.analysistree.root",
                                        dir + "/in2.analysistree.root"};
  WriteTree(inputs[0], X({0.5, 1.5}));
  WriteTree(inputs[1], X({7., -2.}));
  WriteTree(inputs[2], X({0.5}));
  const std::string out = dir + "/out";
  {
    EventTagTask tagger(Yaml("distance_allout", out, kX));
    EventDistanceTask near(tagger, "01", 0.);
    CHECK_THROWS(RunJob({&tagger, &near}, WriteFileList(dir + "/files.txt", inputs)));
  }
  CHECK(ReadMask(MaskFilePath(out, inputs[0])) == std::vector<bool>{true, false});
  CHECK_FALSE(fs::exists(MaskFilePath(out, inputs[1])));
  CHECK_FALSE(fs::exists(MaskFilePath(out, inputs[2])));
}

TEST_CASE("Run(n) shorter than the input drops the partial mask") {
  const std::string dir = FreshDir("task_distance_run_n");
  const std::string a = dir + "/a.analysistree.root";
  const std::string b = dir + "/b.analysistree.root";
  WriteTree(a, X({0.5, 1.5}));
  WriteTree(b, X({2.5, 2.5}));
  {
    EventTagTask tagger(Yaml("distance_run_n", dir + "/out", kX));
    EventDistanceTask near(tagger, "03", 0.);
    CHECK_THROWS(RunJob({&tagger, &near}, WriteFileList(dir + "/files.txt", {a, b}), 0, 3));
  }
  CHECK(ReadMask(MaskFilePath(dir + "/out", a)) == std::vector<bool>{false, false});
  CHECK_FALSE(fs::exists(MaskFilePath(dir + "/out", b)));
}

TEST_CASE("macro:setup" * doctest::skip()) {
  const std::string dir = FreshDir("macro");
  const std::string a = dir + "/a.analysistree.root";
  const std::string b = dir + "/b.analysistree.root";
  WriteTree(a, X({0.5, 1.5, 2.5}));
  WriteTree(b, X({2.5, 0.5}));
  WriteFileList(dir + "/a.txt", {a});
  WriteFileList(dir + "/b.txt", {b});
  WriteText(dir + "/x.yaml", "input: {tree: rTree}\n" + kX);
  std::string ten = "input: {tree: rTree}\ntags:\n";
  for (int i = 0; i < 10; ++i) ten += "  - {name: x" + std::to_string(i) + ", branch: H, field: x, edges: [0, 1]}\n";
  WriteText(dir + "/ten.yaml", ten);
}

TEST_CASE("macro:check_distance" * doctest::skip()) {
  const std::string dir = std::string(ET_WORK_DIR) + "/macro";
  CHECK(ReadTags(TagFilePath(dir + "/out_distance", dir + "/a.analysistree.root")) == std::vector<ULong64_t>{1, 2, 3});
  CHECK(ReadMask(MaskFilePath(dir + "/out_distance", dir + "/a.analysistree.root")) == std::vector<bool>{true, true, false});
}

TEST_CASE("macro:check_ok" * doctest::skip()) {
  const std::string dir = std::string(ET_WORK_DIR) + "/macro";
  CHECK(ReadTags(TagFilePath(dir + "/out_ok", dir + "/a.analysistree.root")) == std::vector<ULong64_t>{1, 2, 3});
}

TEST_CASE("macro:check_twice" * doctest::skip()) {
  const std::string dir = std::string(ET_WORK_DIR) + "/macro";
  CHECK(std::distance(fs::directory_iterator(dir + "/out_twice_a"), fs::directory_iterator()) == 1);
  CHECK(std::distance(fs::directory_iterator(dir + "/out_twice_b"), fs::directory_iterator()) == 1);
  CHECK(ReadTags(TagFilePath(dir + "/out_twice_a", dir + "/a.analysistree.root")) == std::vector<ULong64_t>{1, 2, 3});
  CHECK(ReadTags(TagFilePath(dir + "/out_twice_b", dir + "/b.analysistree.root")) == std::vector<ULong64_t>{3, 1});
}
