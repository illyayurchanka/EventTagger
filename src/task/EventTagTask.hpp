#ifndef EVENTTAGGER_EVENTTAGTASK_HPP
#define EVENTTAGGER_EVENTTAGTASK_HPP

#include <string>

#include <RtypesCore.h>

#include <AnalysisTree/Chain.hpp>
#include <AnalysisTree/Task.hpp>

#include "config/EventTagConfig.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"

class EventTagTask : public AnalysisTree::Task {
 public:
  EventTagTask() = default;
  ~EventTagTask() override = default;

  void Init() override;
  void Exec() override;
  void Finish() override;

  void SetYamlCfg(const std::string& path);
  void SetOutputDir(const std::string& path) { fOutputDir = path; }

  const Config& GetConfig() const { return fCfg; }
  const std::string& GetOutputDir() const { return fOutputDir; }
  ULong64_t GetTag() const { return fTag; }

 private:
  void OpenTagFile();

  Config fCfg;  //!
  std::string fYamlCfgFileName;  //!
  std::string fOutputDir;  //!

  AnalysisTree::Chain* fChain{nullptr};  //!
  AxisHeaders fHeaders{};  //!
  TagFileWriter fWriter;  //!
  ULong64_t fTag{0};  //!
  Int_t fTreeNumber{-1};  //!
  Long64_t fEntries{0};  //!
  Int_t fFiles{0};  //!

  ClassDefOverride(EventTagTask, 2);
};

#endif
