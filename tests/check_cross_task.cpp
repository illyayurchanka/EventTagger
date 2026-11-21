#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Detector.hpp>
#include <AnalysisTree/TaskManager.hpp>

#include "EventTagTask.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"

static const std::string kExtraBranch = "SimParticles";

struct Recorded {
  std::vector<ULong64_t> tags;
  Long64_t null_extra{0};
  Long64_t extra_channels{0};
};

class TagConsumer : public AnalysisTree::Task {
 public:
  TagConsumer(const EventTagTask& tag_task, Recorded& out) : fTagTask(tag_task), fOut(out) { AddInputBranch(kExtraBranch); }

  void Init() override {
    fExtra = ANALYSISTREE_UTILS_GET<AnalysisTree::Particles*>(
        AnalysisTree::TaskManager::GetInstance()->GetChain()->GetPointerToBranch(kExtraBranch));
  }

  void Exec() override {
    fOut.tags.push_back(fTagTask.GetTag());
    if (!fExtra) {
      ++fOut.null_extra;
      return;
    }
    fOut.extra_channels += static_cast<Long64_t>(fExtra->GetNumberOfChannels());
  }

  void Finish() override {}

 private:
  const EventTagTask& fTagTask;
  Recorded& fOut;
  AnalysisTree::Particles* fExtra{nullptr};
};

static std::vector<ULong64_t> ReadTagFile(const std::string& path, const std::string& tree_name) {
  std::unique_ptr<TFile> file(TFile::Open(path.c_str(), "READ"));
  if (!file || file->IsZombie()) throw std::runtime_error("cannot open " + path);
  TTree* tree = FindTree(*file, tree_name);
  ULong64_t tag = 0;
  if (tree->SetBranchAddress(kTagBranch, &tag) < 0) throw std::runtime_error(path + ": cannot read evtag");
  std::vector<ULong64_t> tags(static_cast<std::size_t>(tree->GetEntries()));
  for (Long64_t i = 0; i < tree->GetEntries(); ++i) {
    tree->GetEntry(i);
    tags[static_cast<std::size_t>(i)] = tag;
  }
  return tags;
}

static Long64_t InputEntries(const std::string& path, const std::string& tree_name) {
  TFile in(path.c_str(), "READ");
  if (in.IsZombie()) throw std::runtime_error("cannot open " + path);
  return FindTree(in, tree_name)->GetEntries();
}

int main(int argc, char** argv) {
  const std::string usage = "usage: check_cross_task config.yaml files.txt output_dir after|before\n";
  if (argc != 5) {
    std::cerr << usage;
    return 2;
  }
  const std::string order = argv[4];
  if (order != "after" && order != "before") {
    std::cerr << usage;
    return 2;
  }
  const bool consumer_first = order == "before";
  int fail = 0;
  try {
    Recorded rec;
    auto* tag_task = new EventTagTask(argv[1]);
    tag_task->SetOutputDir(argv[3]);
    const std::string tree_name = tag_task->GetConfig().tree;
    const auto files = ReadFileList(argv[2]);
    Long64_t total = 0;
    for (const auto& path : files) total += InputEntries(path, tree_name);
    rec.tags.reserve(static_cast<std::size_t>(total));

    auto* consumer = new TagConsumer(*tag_task, rec);
    auto* man = AnalysisTree::TaskManager::GetInstance();
    if (consumer_first) man->AddTask(consumer);
    man->AddTask(tag_task);
    if (!consumer_first) man->AddTask(consumer);
    man->Init({argv[2]}, {tree_name});
    man->Run(-1);
    man->Finish();

    if (static_cast<Long64_t>(rec.tags.size()) != total) {
      std::cerr << "FAIL consumer saw " << rec.tags.size() << " events, input has " << total << "\n";
      return 1;
    }
    if (rec.null_extra != 0 || rec.extra_channels == 0) {
      std::cerr << "FAIL " << kExtraBranch << ": " << rec.null_extra << " events without data, "
                << rec.extra_channels << " channels in total\n";
      ++fail;
    }

    std::size_t offset = 0;
    ULong64_t previous = 0;
    for (const auto& path : files) {
      const auto written = ReadTagFile(TagFilePath(argv[3], path), tree_name);
      const Long64_t n = InputEntries(path, tree_name);
      if (static_cast<Long64_t>(written.size()) != n) {
        std::cerr << "FAIL " << path << ": tag file has " << written.size() << " entries, input has " << n << "\n";
        return 1;
      }
      for (std::size_t i = 0; i < written.size(); ++i) {
        const ULong64_t expected = consumer_first ? previous : written[i];
        const ULong64_t seen = rec.tags[offset + i];
        if (seen != expected && ++fail <= 20)
          std::cerr << "FAIL " << path << " entry " << i << ": consumer saw " << seen << ", expected " << expected << "\n";
        previous = written[i];
      }
      offset += written.size();
    }
    std::cout << "check_cross_task (" << order << "): " << rec.tags.size() << " events in " << files.size()
              << " files, " << rec.extra_channels << " " << kExtraBranch << " channels, " << fail << " failures\n";
  } catch (const std::exception& e) {
    std::cerr << "FAIL check_cross_task: " << e.what() << "\n";
    return 1;
  }
  return fail == 0 ? 0 : 1;
}
