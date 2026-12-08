#include "EventDistanceTask.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>

#include <TDirectory.h>

#include <AnalysisTree/TaskManager.hpp>

#include "distance/EventTagDistance.hpp"
#include "format/EventTagFormat.hpp"

using namespace AnalysisTree;

EventDistanceTask::EventDistanceTask(const EventTagTask& tagger, const std::string& center_tag, double max_distance)
    : fTagger(&tagger), fCenterText(center_tag), fMaxDistance(max_distance) {
  try {
    fCenter = ParseTag(tagger.GetConfig(), center_tag);
    CheckDistance(max_distance);
  } catch (const std::exception& e) {
    throw std::runtime_error(std::string("EventDistanceTask: ") + e.what());
  }
}

void EventDistanceTask::CheckOrder() const {
  const auto& tasks = TaskManager::GetInstance()->Tasks();
  const auto tagger = std::find(tasks.begin(), tasks.end(), fTagger);
  const auto self = std::find(tasks.begin(), tasks.end(), this);
  if (tagger == tasks.end() || tagger > self)
    throw std::runtime_error("EventDistanceTask: add its EventTagTask to the TaskManager before it");
  if (event_cuts_) throw std::runtime_error("EventDistanceTask must see every event: remove its event cuts");
}

void EventDistanceTask::Init() {
  std::cout << "EventDistanceTask::Init()" << std::endl;
  CheckOrder();
  fOutputDir = fTagger->GetOutputDir();
  fChain = TaskManager::GetInstance()->GetChain();
  fTreeNumber = -1;
  fNear = false;
  fEntries = 0;
  fNearEntries = 0;
  fWritten = 0;
}

void EventDistanceTask::OpenFile() {
  CloseFile();
  fTreeNumber = fChain->GetTreeNumber();
  const std::string out = MaskFilePath(fOutputDir, fChain->GetFile()->GetName());
  TDirectory::TContext keep_dir;
  fFile.reset(TFile::Open(out.c_str(), "RECREATE"));
  if (!fFile || fFile->IsZombie()) throw std::runtime_error("EventDistanceTask: cannot create " + out);
  fTree = new TTree(kMaskTree, "event masks");
  fTree->Branch(kMaskBranch, &fNear, "evmask/O");
  ++fWritten;
}

void EventDistanceTask::CloseFile() {
  if (!fFile) return;
  TDirectory::TContext keep_dir;
  fFile->cd();
  fTree->Write();
  fFile.reset();
  fTree = nullptr;
}

void EventDistanceTask::Exec() {
  if (fChain->GetTreeNumber() != fTreeNumber) OpenFile();
  fNear = WithinDistance(fTagger->GetTag(), fCenter, fMaxDistance);
  fTree->Fill();
  ++fEntries;
  if (fNear) ++fNearEntries;
}

void EventDistanceTask::Finish() {
  CloseFile();
  std::cout << "EventDistanceTask: " << fNearEntries << " of " << fEntries << " events within distance " << Show(fMaxDistance)
            << " of " << fCenterText << ", masks in " << fWritten << " files in " << fOutputDir << "\n";
}
