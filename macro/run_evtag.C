#include "EventTagTask.hpp"

#include <AnalysisTree/TaskManager.hpp>

#include <TFile.h>
#include <TSystem.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

R__LOAD_LIBRARY(libEventTagTask)

int run_evtag(const std::string& yaml_cfg = "config.yaml",
              std::string file_list = "",
              std::string output_dir = "",
              long long n_events = -1) {
  EventTagTask* task = nullptr;
  try {
    task = new EventTagTask(yaml_cfg);
  } catch (const std::exception& e) {
    std::cerr << "run_evtag: " << e.what() << "\n";
    return 1;
  }
  const Config& cfg = task->GetConfig();
  if (file_list.empty()) file_list = cfg.filelist;
  if (output_dir.empty()) output_dir = cfg.output_dir;
  if (file_list.empty() || output_dir.empty()) {
    std::cerr << "run_evtag: no file list or output dir (arguments or input.filelist / output.dir in the config)\n";
    delete task;
    return 1;
  }
  task->SetOutputDir(output_dir);

  std::vector<std::string> files;
  try {
    files = ReadFileList(file_list);
  } catch (const std::exception& e) {
    std::cerr << "run_evtag: " << e.what() << "\n";
    delete task;
    return 1;
  }
  if (files.empty()) {
    std::cerr << "run_evtag: no files in " << file_list << "\n";
    delete task;
    return 1;
  }
  for (const auto& f : files) {
    std::unique_ptr<TFile> in(gSystem->AccessPathName(f.c_str()) ? nullptr : TFile::Open(f.c_str(), "READ"));
    if (!in || in->IsZombie()) {
      std::cerr << "run_evtag: cannot read " << f << " (from " << file_list << ")\n";
      delete task;
      return 1;
    }
  }

  TString clean_list = "evtag_filelist";
  FILE* list_file = gSystem->TempFileName(clean_list);
  if (!list_file) {
    std::cerr << "run_evtag: cannot create a temporary file list\n";
    delete task;
    return 1;
  }
  std::fclose(list_file);
  {
    std::ofstream os(clean_list.Data());
    for (const auto& f : files) os << f << "\n";
  }

  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->AddTask(task);
  int rc = 0;
  try {
    std::cout << "EventTagTask: config " << yaml_cfg << ", files " << file_list << " -> " << output_dir << "\n";
    man->Init({clean_list.Data()}, {cfg.tree});
    man->Run(n_events);
  } catch (const std::exception& e) {
    std::cerr << "run_evtag: " << e.what() << "\n";
    rc = 1;
  }
  try {
    man->Finish();
  } catch (const std::exception& e) {
    std::cerr << "run_evtag: " << e.what() << "\n";
    rc = 1;
  }
  man->ClearTasks();
  delete task;
  std::filesystem::remove(clean_list.Data());
  return rc;
}
