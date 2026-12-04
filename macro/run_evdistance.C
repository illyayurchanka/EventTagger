#include "EventDistanceTask.hpp"
#include "EventTagTask.hpp"

#include <AnalysisTree/TaskManager.hpp>

#include <iostream>
#include <string>

R__LOAD_LIBRARY(libEventTagTask)

int run_evdistance(const std::string& yaml_cfg,
                   const std::string& center_tag,
                   double max_distance,
                   std::string file_list = "",
                   std::string output_dir = "",
                   long long n_events = -1) {
  EventTagTask* tagger = nullptr;
  EventDistanceTask* distance = nullptr;
  try {
    tagger = new EventTagTask(yaml_cfg);
    distance = new EventDistanceTask(*tagger, center_tag, max_distance);
  } catch (const std::exception& e) {
    std::cerr << "run_evdistance: " << e.what() << "\n";
    delete tagger;
    return 1;
  }
  const Config& cfg = tagger->GetConfig();
  if (file_list.empty()) file_list = cfg.filelist;
  if (!output_dir.empty()) tagger->SetOutputDir(output_dir);

  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->AddTask(tagger);
  man->AddTask(distance);
  int rc = 0;
  try {
    std::cout << "EventDistanceTask: config " << yaml_cfg << ", files " << file_list << " -> " << tagger->GetOutputDir() << "\n";
    man->Init({file_list}, {cfg.tree});
    man->Run(n_events);
  } catch (const std::exception& e) {
    std::cerr << "run_evdistance: " << e.what() << "\n";
    rc = 1;
  }
  try {
    man->Finish();
  } catch (const std::exception& e) {
    std::cerr << "run_evdistance: " << e.what() << "\n";
    rc = 1;
  }
  man->ClearTasks();
  delete distance;
  delete tagger;
  return rc;
}
