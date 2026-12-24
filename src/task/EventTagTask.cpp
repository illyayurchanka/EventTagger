#include "EventTagTask.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include <TDirectory.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/TaskManager.hpp>

#include "codec/EventTagCodec.hpp"
#include "output/EventTagOutput.hpp"

using namespace AnalysisTree;

EventTagTask::EventTagTask(const std::string& yaml_cfg) : fCfg(ReadConfig(yaml_cfg)), fOutputDir(fCfg.output_dir) {
  for (const auto& axis : fCfg.axes) AddInputBranch(axis.branch);
}

void EventTagTask::Init() {
  std::cout << "EventTagTask::Init()" << std::endl;
  if (event_cuts_) throw std::runtime_error("EventTagTask must see every event: remove its event cuts");
  if (fOutputDir.empty()) throw std::runtime_error("EventTagTask: no output dir, call SetOutputDir() or set output.dir in the config");
  std::filesystem::create_directories(fOutputDir);

  fChain = TaskManager::GetInstance()->GetChain();
  ResolveFields(fCfg, *fChain->GetConfiguration());
  for (std::size_t k = 0; k < fCfg.axes.size(); ++k)
    fHeaders[k] = ANALYSISTREE_UTILS_GET<EventHeader*>(fChain->GetPointerToBranch(fCfg.axes[k].branch));

  fTreeNumber = -1;
  fTag = 0;
  fEntries = 0;
  fWritten = 0;
}

void EventTagTask::OpenFile() {
  CloseFile();
  fTreeNumber = fChain->GetTreeNumber();
  fInput = fChain->GetFile()->GetName();
  auto* conf = fChain->GetFile()->Get<Configuration>("Configuration");
  if (!conf) throw std::runtime_error("EventTagTask: no Configuration in " + fInput);
  try {
    ResolveFields(fCfg, *conf);
  } catch (const std::exception& e) {
    throw std::runtime_error("EventTagTask: " + fInput + ": " + e.what());
  }

  const std::string out = TagFilePath(fOutputDir, fInput);
  TDirectory::TContext keep_dir;
  fFile.reset(TFile::Open(out.c_str(), "RECREATE"));
  if (!fFile || fFile->IsZombie()) throw std::runtime_error("EventTagTask: cannot create " + out);
  fTree = new TTree(kTagTree, "event tags");
  fTree->Branch(kTagBranch, &fTag, "evtag/l");
  ++fWritten;
}

void EventTagTask::CloseFile() {
  if (!fFile) return;
  TDirectory::TContext keep_dir;
  fFile->cd();
  fTree->Write();
  WriteNorms(*fFile, fCfg);
  WriteReadMe(*fFile, fCfg, fInput);
  fFile.reset();
  fTree = nullptr;
}

void EventTagTask::Exec() {
  if (fChain->GetTreeNumber() != fTreeNumber) OpenFile();
  if (fChain->GetTree()->GetReadEntry() != fTree->GetEntries())
    throw std::runtime_error("EventTagTask must see every event: entry " + std::to_string(fTree->GetEntries()) + " of " +
                             fChain->GetFile()->GetName() + " was skipped (a partial run must start at entry 0)");
  fTag = Encode(fCfg, ReadValues(fHeaders, fCfg));
  fTree->Fill();
  ++fEntries;
}

void EventTagTask::Finish() {
  CloseFile();
  std::cout << "EventTagTask: tagged " << fEntries << " events into " << fWritten << " files in " << fOutputDir << "\n";
}
