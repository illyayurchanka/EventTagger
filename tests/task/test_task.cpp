#include "doctest.h"

#include <filesystem>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <AnalysisTree/Detector.hpp>
#include <AnalysisTree/TaskManager.hpp>

#include "EventTagTask.hpp"
#include "TestFiles.hpp"
#include "TestTree.hpp"
#include "config/EventTagConfig.hpp"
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

void RunJob(const std::vector<AnalysisTree::Task*>& tasks, const std::string& filelist) {
  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->SetOwnsTasks(false);
  man->ClearTasks();
  for (auto* t : tasks) man->AddTask(t);
  try {
    man->Init({filelist}, {"rTree"});
    man->Run(-1);
    man->Finish();
  } catch (...) {
    man->Finish();
    man->ClearTasks();
    throw;
  }
  man->ClearTasks();
}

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
  CHECK(ReadTags(TagFilePath(s.dir + "/out", s.input), "rTree") == kSampleTags);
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
    const std::vector<ULong64_t> tags = ReadTags(tag_file, "rTree");
    CHECK(tags.size() == slices[i].second);
    CHECK(tags == expected);
    all.insert(all.end(), expected.begin(), expected.end());

    const EncodeResult r = EncodeFile(inputs[i], ReadConfig(cfg_path), FreshDir("task_files_encode"));
    CHECK(ReadTags(r.output, "rTree") == tags);
  }
  CHECK(std::distance(fs::directory_iterator(out), fs::directory_iterator()) == 3);
  CHECK(seen.tags == all);
  CHECK(seen.channels == std::vector<std::size_t>(all.size(), 1));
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
  CHECK(ReadTags(TagFilePath(s.dir + "/from_setter", s.input), "rTree") == kSampleTags);
  CHECK_FALSE(fs::exists(s.dir + "/from_config"));
}

TEST_CASE("a config with 10 tags throws in the constructor") {
  std::string axes = "tags:\n";
  for (int i = 0; i < 10; ++i) axes += "  - {name: b" + std::to_string(i) + ", branch: SimEventHeader, field: b, edges: [0, 1]}\n";
  CHECK_THROWS(EventTagTask(Yaml("ten", FreshDir("task_ten"), axes)));
}

TEST_CASE("a missing branch or field throws in Init") {
  const Sample s = OneFile("missing");
  EventTagTask no_branch(Yaml("no_branch", s.dir + "/out",
                              "tags:\n  - {name: x, branch: NoSuchHeader, field: b, edges: [0, 1]}\n"));
  CHECK_THROWS(RunJob({&no_branch}, s.filelist));
  EventTagTask no_field(Yaml("no_field", s.dir + "/out",
                             "tags:\n  - {name: x, branch: SimEventHeader, field: nope, edges: [0, 1]}\n"));
  CHECK_THROWS(RunJob({&no_field}, s.filelist));
}
