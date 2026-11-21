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
    task->SetYamlCfg(yaml_cfg);
  } catch (const std::exception& e) {
    std::cerr << "run_evtag: " << e.what() << "\n";
    delete task;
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
  std::filesystem::create_directories(output_dir);
  const std::string out_file = (std::filesystem::path(output_dir) / "evtag.analysistree.root").string();

  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->SetOutputName(out_file, cfg.tree);
  man->SetWriteMode(AnalysisTree::eBranchWriteMode::kCopyTree);
  man->AddTask(task);

  const std::string clean_list = (std::filesystem::path(output_dir) / "evtag.filelist.txt").string();
  {
    std::ofstream os(clean_list);
    for (const auto& f : ReadFileList(file_list)) os << f << "\n";
  }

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
  man->Init({clean_list}, {cfg.tree});
  man->Run(n_events);
  man->Finish();
  return 0;
}
