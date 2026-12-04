#include "EventDistanceTask.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include <TChainElement.h>

#include <AnalysisTree/TaskManager.hpp>

#include "format/EventTagFormat.hpp"
#include "output/EventTagOutput.hpp"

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
  fFiles = 0;
}

std::string EventDistanceTask::FileName(Int_t tree) const {
  return static_cast<TChainElement*>(fChain->GetListOfFiles()->At(tree))->GetTitle();
}

Long64_t EventDistanceTask::FileEntries(Int_t tree) const {
  return fChain->GetTreeOffset()[tree + 1] - fChain->GetTreeOffset()[tree];
}

void EventDistanceTask::CloseFile() {
  if (!fWriter.IsOpen()) return;
  const bool tagged = std::filesystem::exists(TagFilePath(fOutputDir, FileName(fTreeNumber)));
  if (!tagged || fWriter.Entries() != FileEntries(fTreeNumber)) {
    fWriter.Discard();
    return;
  }
  fWriter.Close();
  ++fFiles;
}

void EventDistanceTask::StartFile() {
  CloseFile();
  fTreeNumber = fChain->GetTreeNumber();
  fWriter.Open(MaskFilePath(fOutputDir, FileName(fTreeNumber)), fTagger->GetConfig().tree);
}

void EventDistanceTask::Exec() {
  if (fChain->GetTreeNumber() != fTreeNumber) StartFile();
  fNear = WithinDistance(fTagger->GetTag(), fCenter, fMaxDistance);
  fWriter.Fill(fNear);
  ++fEntries;
  if (fNear) ++fNearEntries;
}

void EventDistanceTask::WriteEmptyFiles() {
  for (Int_t tree = 0; tree < fChain->GetNtrees(); ++tree) {
    if (FileEntries(tree) != 0) continue;
    MaskFileWriter empty;
    empty.Open(MaskFilePath(fOutputDir, FileName(tree)), fTagger->GetConfig().tree);
    empty.Close();
    ++fFiles;
  }
}

void EventDistanceTask::Finish() {
  if (!fChain) return;
  CloseFile();
  WriteEmptyFiles();
  fChain = nullptr;
  std::cout << "EventDistanceTask: " << fNearEntries << " of " << fEntries << " events within distance " << fMaxDistance
            << " of " << fCenterText << ", masks in " << fFiles << " files in " << fOutputDir << "\n";
}
