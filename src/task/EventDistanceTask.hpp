#ifndef EVENTTAGGER_EVENTDISTANCETASK_HPP
#define EVENTTAGGER_EVENTDISTANCETASK_HPP

#include <string>

#include <RtypesCore.h>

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
  void StartFile();
  void CloseFile();
  void WriteEmptyFiles();
  std::string FileName(Int_t tree) const;
  Long64_t FileEntries(Int_t tree) const;

  const EventTagTask* fTagger{nullptr};  //!
  std::string fCenterText;  //!
  ULong64_t fCenter{0};  //!
  double fMaxDistance{0};  //!
  std::string fOutputDir;  //!

  AnalysisTree::Chain* fChain{nullptr};  //!
  MaskFileWriter fWriter;  //!
  Int_t fTreeNumber{-1};  //!
  bool fNear{false};  //!
  Long64_t fEntries{0};  //!
  Long64_t fNearEntries{0};  //!
  Int_t fFiles{0};  //!

  ClassDefOverride(EventDistanceTask, 0);
};

#endif
