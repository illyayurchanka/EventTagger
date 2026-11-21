// EventTagTask.hpp — EventTagger as an AnalysisTree::Task, run by AnalysisTree::TaskManager
// (same pattern as DileptonTask in dileptonanalysis).
//
// Per event it bins the event-header fields listed under tags: in the YAML config (same config
// and bin convention as EventTagEncoder, see the EventTag library in src/lib) and writes them to a new
// output branch
//   EventTag.  AnalysisTree::EventHeader with int fields evtag_<name>
// The TaskManager writes the output file; with eBranchWriteMode::kCopyTree it also copies every
// input branch, so the output is a complete AnalysisTree file that later tasks can read.
//
// Usage (see macro/run_evtag.C):
//   auto* man = AnalysisTree::TaskManager::GetInstance();
//   man->SetOutputName("evtag.analysistree.root", "rTree");
//   man->SetWriteMode(AnalysisTree::eBranchWriteMode::kCopyTree);
//   auto* task = new EventTagTask();
//   task->SetYamlCfg("config.yaml");        // loads the config now: registers the input branches
//   man->AddTask(task);                     // the TaskManager owns the task
//   man->Init({"files.txt"}, {"rTree"});
//   man->Run(-1);
//   man->Finish();
#ifndef EVENTTAGGER_EVENTTAGTASK_HPP  // include guard, not #pragma once: ROOT macros may reach this file by two paths
#define EVENTTAGGER_EVENTTAGTASK_HPP

#include <map>
#include <string>
#include <vector>

#include <AnalysisTree/EventHeader.hpp>
#include <AnalysisTree/Task.hpp>

#include "EventTagConfig.hpp"  // Config, ReadConfig
#include "EventTagInput.hpp"   // ReadFileList, ResolveFields, ReadField (also used by macro/run_evtag.C)

class EventTagTask : public AnalysisTree::Task {
 public:
  EventTagTask() = default;
  ~EventTagTask() override = default;

  void Init() override;
  void Exec() override;
  void Finish() override;

  // Must be called before TaskManager::Init(): reads the config and adds the header branches
  // the tags need to the task's input branches, so the TaskManager connects them.
  // A bad config (e.g. 10 or more tags) throws std::runtime_error and leaves the task unchanged.
  void SetYamlCfg(const std::string& path);

  const Config& GetConfig() const { return fCfg; }
  const std::vector<int>& GetTag() const { return fTag; }// tag of the current event

 private:  // nothing is streamed (//!): the task only lives during a run
  Config fCfg;  //!
  std::string fYamlCfgFileName;  //!

  std::map<std::string, AnalysisTree::EventHeader*> fHeaders;  //! input, owned by the Chain
  AnalysisTree::EventHeader* fTagHeader{nullptr};  //! output, written by the TaskManager
  std::vector<int> fTag;  //!
  long long fEntry{0};  //!

  ClassDefOverride(EventTagTask, 1);
};

#endif  // EVENTTAGGER_EVENTTAGTASK_HPP
