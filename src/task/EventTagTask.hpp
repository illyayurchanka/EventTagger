#ifndef EVENTTAGGER_EVENTTAGTASK_HPP
#define EVENTTAGGER_EVENTTAGTASK_HPP

#include <map>
#include <string>
#include <vector>

#include <AnalysisTree/EventHeader.hpp>
#include <AnalysisTree/Task.hpp>

#include "config/EventTagConfig.hpp"
#include "input/EventTagInput.hpp"

class EventTagTask : public AnalysisTree::Task {
 public:
  EventTagTask() = default;
  ~EventTagTask() override = default;

  void Init() override;
  void Exec() override;
  void Finish() override;

  void SetYamlCfg(const std::string& path);

  const Config& GetConfig() const { return fCfg; }
  const std::vector<int>& GetTag() const { return fTag; }

 private:
  Config fCfg;  //!
  std::string fYamlCfgFileName;  //!

  std::map<std::string, AnalysisTree::EventHeader*> fHeaders;  //!
  AnalysisTree::EventHeader* fTagHeader{nullptr};  //!
  std::vector<int> fTag;  //!
  long long fEntry{0};  //!

  ClassDefOverride(EventTagTask, 1);
};

#endif
