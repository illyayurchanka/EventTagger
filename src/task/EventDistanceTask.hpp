#ifndef EVENTTAGGER_EVENTDISTANCETASK_HPP
#define EVENTTAGGER_EVENTDISTANCETASK_HPP

#include <memory>
#include <string>

#include <RtypesCore.h>
#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Chain.hpp>
#include <AnalysisTree/Task.hpp>

#include "EventTagTask.hpp"
#include "distance/EventTagDistance.hpp"

class EventDistanceTask : public AnalysisTree::Task {
 public:
  EventDistanceTask(const EventTagTask& tagger, const std::string& center_tag, double max_distance);
  ~EventDistanceTask() override = default;

  void Init() override;
  void Exec() override;
  void Finish() override;

  ULong64_t GetCenter() const { return fCenter; }
  double GetMaxDistance() const { return fMaxDistance; }
  bool IsNear() const { return fNear; }

 private:
  void CheckOrder() const;
  void OpenFile();
  void CloseFile();

  const EventTagTask* fTagger{nullptr};  //!
  std::string fCenterText;  //!
  ULong64_t fCenter{0};  //!
  double fMaxDistance{0};  //!
  std::string fOutputDir;  //!

  AnalysisTree::Chain* fChain{nullptr};  //!
  std::unique_ptr<TFile> fFile;  //!
  TTree* fTree{nullptr};  //!
  Int_t fTreeNumber{-1};  //!
  Bool_t fNear{false};  //!
  Long64_t fEntries{0};  //!
  Long64_t fNearEntries{0};  //!
  Int_t fWritten{0};  //!

  ClassDefOverride(EventDistanceTask, 0);
};

#endif
