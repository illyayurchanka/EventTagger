#ifndef EVENTTAGGER_EVENTTAGTASK_HPP
#define EVENTTAGGER_EVENTTAGTASK_HPP

#include <memory>
#include <string>

#include <RtypesCore.h>
#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Chain.hpp>
#include <AnalysisTree/Task.hpp>

#include "config/EventTagConfig.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"

class EventTagTask : public AnalysisTree::Task {
 public:
  explicit EventTagTask(const std::string& yaml_cfg);

  void Init() override;
  void Exec() override;
  void Finish() override;

  void SetOutputDir(const std::string& path) { fOutputDir = path; }
  void SetFormat(TagFileFormat format) { fFormat = format; }

  const Config& GetConfig() const { return fCfg; }
  const std::string& GetOutputDir() const { return fOutputDir; }
  TagFileFormat GetFormat() const { return fFormat; }
  ULong64_t GetTag() const { return fTag; }

 private:
  void OpenFile();
  void CloseFile();

  Config fCfg;  //!
  std::string fOutputDir;  //!
  TagFileFormat fFormat{TagFileFormat::kRoot};  //!

  AnalysisTree::Chain* fChain{nullptr};  //!
  AxisHeaders fHeaders{};  //!
  std::unique_ptr<TFile> fFile;  //!
  TTree* fTree{nullptr};  //!
  Int_t fTreeNumber{-1};  //!
  ULong64_t fTag{0};  //!
  Long64_t fEntries{0};  //!
  Int_t fWritten{0};  //!

  ClassDefOverride(EventTagTask, 0);
};

#endif
