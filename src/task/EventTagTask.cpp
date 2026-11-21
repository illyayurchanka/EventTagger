#include "EventTagTask.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <utility>

#include <TFile.h>

#include <AnalysisTree/TaskManager.hpp>

#include "encode/EventTagEncode.hpp"

using namespace AnalysisTree;

void EventTagTask::SetYamlCfg(const std::string& path) {
  Config cfg = ReadConfig(path);
  fYamlCfgFileName = path;
  fCfg = std::move(cfg);
  for (const auto& axis : fCfg.axes) AddInputBranch(axis.branch);
}

void EventTagTask::Init() {
  std::cout << "EventTagTask::Init()" << std::endl;
  if (fYamlCfgFileName.empty()) throw std::runtime_error("EventTagTask: no config, call SetYamlCfg() before TaskManager::Init()");
  if (fOutputDir.empty()) fOutputDir = fCfg.output_dir;
  if (fOutputDir.empty()) throw std::runtime_error("EventTagTask: no output dir, call SetOutputDir() or set output.dir in the config");
  std::cout << "YAML Config file is " << fYamlCfgFileName << std::endl;
  std::filesystem::create_directories(fOutputDir);

  fChain = TaskManager::GetInstance()->GetChain();
  ResolveFields(fCfg, *fChain->GetConfiguration());
  for (std::size_t k = 0; k < fCfg.axes.size(); ++k)
    fHeaders[k] = ANALYSISTREE_UTILS_GET<EventHeader*>(fChain->GetPointerToBranch(fCfg.axes[k].branch));

  fTag = 0;
  fTreeNumber = -1;
  fEntries = 0;
  fFiles = 0;
}

void EventTagTask::OpenTagFile() {
  fTreeNumber = fChain->GetTreeNumber();
  fWriter.Open(TagFilePath(fOutputDir, fChain->GetFile()->GetName()), fCfg.tree);
  ++fFiles;
}

void EventTagTask::Exec() {
  if (fChain->GetTreeNumber() != fTreeNumber) OpenTagFile();
  fTag = Encode(fCfg, [this](const TagAxis& a, std::size_t k) { return ReadField(*fHeaders[k], a); });
  fWriter.Fill(fTag);
  ++fEntries;
}

void EventTagTask::Finish() {
  fWriter.Close();
  std::cout << "EventTagTask: tagged " << fEntries << " events into " << fFiles << " files in " << fOutputDir << "\n";
}
