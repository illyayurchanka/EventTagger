#include "EventTagTask.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <TFile.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/TaskManager.hpp>

#include "codec/EventTagCodec.hpp"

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
  fFiles = ChainFiles(fChain);
  std::vector<std::string> files;
  for (Int_t tree = 0; tree < fFiles.Count(); ++tree) files.push_back(fFiles.Name(tree));
  try {
    CheckTagFilePaths(fOutputDir, files);
  } catch (const std::exception& e) {
    throw std::runtime_error(std::string("EventTagTask: ") + e.what());
  }
  ResolveFields(fCfg, *fChain->GetConfiguration());
  for (std::size_t k = 0; k < fCfg.axes.size(); ++k)
    fHeaders[k] = ANALYSISTREE_UTILS_GET<EventHeader*>(fChain->GetPointerToBranch(fCfg.axes[k].branch));

  fTag = 0;
  fEntries = 0;
  fWritten = 0;
}

void EventTagTask::CloseFile() {
  if (!fWriter.IsOpen()) return;
  const std::string file = fFiles.Name(fFiles.Started());
  if (!fFiles.Complete(fWriter.Entries())) {
    const Long64_t entry = fWriter.Entries();
    fWriter.Discard();
    throw Skipped(entry, file);
  }
  try {
    fCoverage.Check(fCfg);
  } catch (const std::exception& e) {
    fWriter.Discard();
    throw std::runtime_error("EventTagTask: " + file + ": " + e.what());
  }
  fWriter.Close();
}

void EventTagTask::StartFile() {
  CloseFile();
  const Int_t tree = fChain->GetTreeNumber();
  for (Int_t skipped = fFiles.Started() + 1; skipped < tree; ++skipped)
    if (fFiles.Entries(skipped) > 0) throw Skipped(0, fFiles.Name(skipped));
  fFiles.Start();

  const std::string file = fChain->GetFile()->GetName();
  auto* conf = fChain->GetFile()->Get<Configuration>("Configuration");
  if (!conf) throw std::runtime_error("EventTagTask: no Configuration in " + file);
  try {
    ResolveFields(fCfg, *conf);
  } catch (const std::exception& e) {
    throw std::runtime_error("EventTagTask: " + file + ": " + e.what());
  }
  fCoverage.Reset();
  fWriter.Open(TagFilePath(fOutputDir, file));
  ++fWritten;
}

void EventTagTask::Exec() {
  if (fFiles.Moved()) StartFile();
  if (fChain->GetTree()->GetReadEntry() != fWriter.Entries()) {
    const Long64_t missing = fWriter.Entries();
    const std::string file = fFiles.Name(fFiles.Started());
    fWriter.Discard();
    throw Skipped(missing, file);
  }
  const auto values = ReadValues(fHeaders, fCfg);
  fCoverage.Add(fCfg, values);
  fTag = Encode(fCfg, values);
  fWriter.Fill(fTag);
  ++fEntries;
}

void EventTagTask::WriteEmptyFiles() {
  fWritten += fFiles.WriteEmpty<TagFileWriter>([this](Int_t tree) { return TagFilePath(fOutputDir, fFiles.Name(tree)); });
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
  std::cout << "EventTagTask: tagged " << fEntries << " events into " << fWritten << " files in " << fOutputDir << "\n";
}
