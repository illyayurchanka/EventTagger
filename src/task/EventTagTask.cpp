#include "EventTagTask.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <TChainElement.h>
#include <TFile.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/TaskManager.hpp>

#include "encode/EventTagEncode.hpp"

using namespace AnalysisTree;

namespace {
std::runtime_error Skipped(Long64_t entry, const std::string& file) {
  return std::runtime_error("EventTagTask must see every event: entry " + std::to_string(entry) + " of " + file +
                            " was skipped (event cuts on EventTagTask or a partial run are not supported)");
}
}

EventTagTask::EventTagTask(const std::string& yaml_cfg) : fCfg(ReadConfig(yaml_cfg)), fOutputDir(fCfg.output_dir) {
  for (const auto& axis : fCfg.axes) AddInputBranch(axis.branch);
}

void EventTagTask::Init() {
  std::cout << "EventTagTask::Init()" << std::endl;
  if (fOutputDir.empty()) throw std::runtime_error("EventTagTask: no output dir, call SetOutputDir() or set output.dir in the config");
  std::filesystem::create_directories(fOutputDir);

  fChain = TaskManager::GetInstance()->GetChain();
  fChain->GetEntries();
  std::vector<std::string> files;
  for (Int_t tree = 0; tree < fChain->GetNtrees(); ++tree) files.push_back(FileName(tree));
  try {
    CheckTagFilePaths(fOutputDir, files);
  } catch (const std::exception& e) {
    throw std::runtime_error(std::string("EventTagTask: ") + e.what());
  }
  ResolveFields(fCfg, *fChain->GetConfiguration());
  for (std::size_t k = 0; k < fCfg.axes.size(); ++k)
    fHeaders[k] = ANALYSISTREE_UTILS_GET<EventHeader*>(fChain->GetPointerToBranch(fCfg.axes[k].branch));

  fTag = 0;
  fTreeNumber = -1;
  fEntries = 0;
  fFiles = 0;
  fFileEntries = 0;
}

std::string EventTagTask::FileName(Int_t tree) const {
  return static_cast<TChainElement*>(fChain->GetListOfFiles()->At(tree))->GetTitle();
}

Long64_t EventTagTask::FileEntries(Int_t tree) const {
  return fChain->GetTreeOffset()[tree + 1] - fChain->GetTreeOffset()[tree];
}

void EventTagTask::CloseFile() {
  if (!fWriter.IsOpen()) return;
  if (fWriter.Entries() != fFileEntries) {
    const Long64_t entry = fWriter.Entries();
    DiscardFile();
    throw Skipped(entry, FileName(fTreeNumber));
  }
  try {
    fCoverage.Check(fCfg);
  } catch (const std::exception& e) {
    DiscardFile();
    throw std::runtime_error("EventTagTask: " + FileName(fTreeNumber) + ": " + e.what());
  }
  fWriter.Close();
}

void EventTagTask::DiscardFile() {
  const std::string path = fWriter.Path();
  fWriter.Close();
  std::filesystem::remove(path);
}

void EventTagTask::StartFile() {
  CloseFile();
  const Int_t tree = fChain->GetTreeNumber();
  for (Int_t skipped = fTreeNumber + 1; skipped < tree; ++skipped)
    if (FileEntries(skipped) > 0) throw Skipped(0, FileName(skipped));
  fTreeNumber = tree;

  const std::string file = fChain->GetFile()->GetName();
  auto* conf = fChain->GetFile()->Get<Configuration>("Configuration");
  if (!conf) throw std::runtime_error("EventTagTask: no Configuration in " + file);
  try {
    ResolveFields(fCfg, *conf);
  } catch (const std::exception& e) {
    throw std::runtime_error("EventTagTask: " + file + ": " + e.what());
  }
  fFileEntries = fChain->GetTree()->GetEntries();
  fCoverage.Reset();
  fWriter.Open(TagFilePath(fOutputDir, file), fCfg.tree);
  ++fFiles;
}

void EventTagTask::Exec() {
  if (fChain->GetTreeNumber() != fTreeNumber) StartFile();
  const Long64_t entry = fChain->GetTree()->GetReadEntry();
  if (entry != fWriter.Entries()) {
    const Long64_t missing = fWriter.Entries();
    DiscardFile();
    throw Skipped(missing, FileName(fTreeNumber));
  }
  const auto values = ReadValues(fHeaders, fCfg);
  fCoverage.Add(fCfg, values);
  fTag = Encode(fCfg, values);
  fWriter.Fill(fTag);
  ++fEntries;
}

void EventTagTask::WriteEmptyFiles() {
  for (Int_t tree = 0; tree < fChain->GetNtrees(); ++tree) {
    if (FileEntries(tree) != 0) continue;
    TagFileWriter empty;
    empty.Open(TagFilePath(fOutputDir, FileName(tree)), fCfg.tree);
    empty.Close();
    ++fFiles;
  }
}

void EventTagTask::Finish() {
  if (!fChain) return;
  try {
    CloseFile();
  } catch (...) {
    fChain = nullptr;
    throw;
  }
  WriteEmptyFiles();
  fChain = nullptr;
  std::cout << "EventTagTask: tagged " << fEntries << " events into " << fFiles << " files in " << fOutputDir << "\n";
}
