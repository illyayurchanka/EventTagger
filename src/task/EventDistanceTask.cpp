#include "EventDistanceTask.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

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
  fFiles = ChainFiles(fChain);
  fNear = false;
  fEntries = 0;
  fNearEntries = 0;
  fWritten = 0;
}

void EventDistanceTask::CloseFile() {
  if (!fWriter.IsOpen()) return;
  const bool tagged = std::filesystem::exists(TagFilePath(fOutputDir, fFiles.Name(fFiles.Started())));
  if (!tagged || !fFiles.Complete(fWriter.Entries())) {
    fWriter.Discard();
    return;
  }
  fWriter.Close();
  ++fWritten;
}

void EventDistanceTask::StartFile() {
  CloseFile();
  fFiles.Start();
  fWriter.Open(MaskFilePath(fOutputDir, fFiles.Name(fFiles.Started())));
}

void EventDistanceTask::Exec() {
  if (fFiles.Moved()) StartFile();
  fNear = WithinDistance(fTagger->GetTag(), fCenter, fMaxDistance);
  fWriter.Fill(fNear);
  ++fEntries;
  if (fNear) ++fNearEntries;
}

void EventDistanceTask::WriteEmptyFiles() {
  fWritten += fFiles.WriteEmpty<MaskFileWriter>([this](Int_t tree) { return MaskFilePath(fOutputDir, fFiles.Name(tree)); });
}

void EventDistanceTask::Finish() {
  if (!fChain) return;
  CloseFile();
  WriteEmptyFiles();
  fChain = nullptr;
  std::cout << "EventDistanceTask: " << fNearEntries << " of " << fEntries << " events within distance " << Show(fMaxDistance)
            << " of " << fCenterText << ", masks in " << fWritten << " files in " << fOutputDir << "\n";
}
