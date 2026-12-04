#ifndef EVENTTAGGER_EVENTTAGTASK_HPP
#define EVENTTAGGER_EVENTTAGTASK_HPP

#include <string>

#include <RtypesCore.h>

#include <AnalysisTree/Chain.hpp>
#include <AnalysisTree/Task.hpp>

#include "ChainFiles.hpp"
#include "codec/EventTagCodec.hpp"
#include "config/EventTagConfig.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"

class EventTagTask : public AnalysisTree::Task {
 public:
  explicit EventTagTask(const std::string& yaml_cfg);
  ~EventTagTask() override = default;

  void Init() override;
  void Exec() override;
  void Finish() override;

  void SetOutputDir(const std::string& path) { fOutputDir = path; }

  const Config& GetConfig() const { return fCfg; }
  const std::string& GetOutputDir() const { return fOutputDir; }
  ULong64_t GetTag() const { return fTag; }

 private:
  void StartFile();
  void CloseFile();
  void WriteEmptyFiles();

  Config fCfg;  //!
  std::string fOutputDir;  //!

  AnalysisTree::Chain* fChain{nullptr};  //!
  ChainFiles fFiles;  //!
  AxisHeaders fHeaders{};  //!
  TagFileWriter fWriter;  //!
  AxisCoverage fCoverage;  //!
  ULong64_t fTag{0};  //!
  Long64_t fEntries{0};  //!
  Int_t fWritten{0};  //!

  ClassDefOverride(EventTagTask, 0);
};

#endif
