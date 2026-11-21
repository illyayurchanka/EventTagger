/**
 * run_evtag.C — run EventTagTask with the AnalysisTree TaskManager.
 *
 *   root -l -b -q 'run_evtag.C("config.yaml")'
 *   root -l -b -q 'run_evtag.C("config.yaml", "files.txt", "evtag_out", 1000)'
 *
 * file_list / output_dir default to input.filelist / output.dir in the config (like -f / -o of
 * EventTagEncoder). Writes into output_dir:
 *   evtag.analysistree.root  all input files in one tree (named like input.tree), with every
 *                            input branch plus EventTag. (int fields evtag_<name>)
 *   evtag.filelist.txt       the input files as passed to the TaskManager (comments removed)
 *
 * Returns 0 on success, 1 if the config is invalid or names no file list / output dir; root -q
 * passes that on as its exit code. Nothing is written for a bad config.
 *
 * Needs libEventTagTask and the headers on ROOT's paths; from EventTagger/:
 *   source build/evtag_env.sh
 */

#include "EventTagTask.hpp"

#include <AnalysisTree/TaskManager.hpp>

#include <TFile.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

R__LOAD_LIBRARY(libEventTagTask)

int run_evtag(const std::string& yaml_cfg = "config.yaml",
              std::string file_list = "",
              std::string output_dir = "",
              long long n_events = -1) {
  auto* task = new EventTagTask();
  try {
    task->SetYamlCfg(yaml_cfg);// reads the config now; the task needs it to name its input branches
  } catch (const std::exception& e) {// bad config: stop before anything is written
    std::cerr << "run_evtag: " << e.what() << "\n";
    delete task;
    return 1;
  }
  const Config& cfg = task->GetConfig();
  if (file_list.empty()) file_list = cfg.filelist;// argument wins over config
  if (output_dir.empty()) output_dir = cfg.output_dir;
  if (file_list.empty() || output_dir.empty()) {
    std::cerr << "run_evtag: no file list or output dir (arguments or input.filelist / output.dir in the config)\n";
    delete task;
    return 1;
  }
  std::filesystem::create_directories(output_dir);
  const std::string out_file = (std::filesystem::path(output_dir) / "evtag.analysistree.root").string();

  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->SetOutputName(out_file, cfg.tree);// keep the input tree name, as EventTagEncoder does
  man->SetWriteMode(AnalysisTree::eBranchWriteMode::kCopyTree);// copy every input branch
  man->AddTask(task);// the TaskManager owns the task from here

  // AnalysisTree's Chain takes every line as a file path, so pass it a copy of the list without
  // the '#' comments and blank lines that EventTagEncoder accepts
  const std::string clean_list = (std::filesystem::path(output_dir) / "evtag.filelist.txt").string();
  {
    std::ofstream os(clean_list);
    for (const auto& f : ReadFileList(file_list)) os << f << "\n";
  }

  // input tagged before (e.g. our own output): drop its EventTag branch, the task writes a new one
  {
    const auto files = ReadFileList(clean_list);
    std::unique_ptr<TFile> first(files.empty() ? nullptr : TFile::Open(files.front().c_str()));
    auto* conf = first ? first->Get<AnalysisTree::Configuration>("Configuration") : nullptr;
    if (conf)
      for (const auto& [id, bc] : conf->GetBranchConfigs())
        if (bc.GetName() == "EventTag") {
          std::cout << "EventTagTask: input already has EventTag, replacing it\n";
          man->SetBranchesExclude({"EventTag"});
        }
  }

  std::cout << "EventTagTask: config " << yaml_cfg << ", files " << file_list << " -> " << out_file << "\n";
  man->Init({clean_list}, {cfg.tree});// opens input + output, calls EventTagTask::Init()
  man->Run(n_events);                 // per event: GetEntry, EventTagTask::Exec(), fill output tree
  man->Finish();                      // EventTagTask::Finish(), writes tree, Configuration, DataHeader
  return 0;
}
