#include "EventTagTask.hpp"

#include <AnalysisTree/TaskManager.hpp>

#include <iostream>
#include <string>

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
  if (!output_dir.empty()) task->SetOutputDir(output_dir);

  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->AddTask(task);
  int rc = 0;
  try {
    std::cout << "EventTagTask: config " << yaml_cfg << ", files " << file_list << " -> " << task->GetOutputDir() << "\n";
    man->Init({file_list}, {cfg.tree});
    auto* chain = man->GetChain();
    chain->SetBranchStatus("*", false);
    for (const auto& axis : cfg.axes) chain->SetBranchStatus((axis.branch + ".*").c_str(), true);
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
  return rc;
}
