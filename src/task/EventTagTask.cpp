#include "EventTagTask.hpp"

#include <iostream>
#include <stdexcept>
#include <utility>

#include <AnalysisTree/TaskManager.hpp>

using namespace AnalysisTree;

void EventTagTask::SetYamlCfg(const std::string& path) {
  Config cfg = ReadConfig(path);
  fYamlCfgFileName = path;
  fCfg = std::move(cfg);
  for (const auto& tag : fCfg.tags) AddInputBranch(tag.branch);
}

void EventTagTask::Init() {
  std::cout << "EventTagTask::Init()" << std::endl;
  if (fYamlCfgFileName.empty()) throw std::runtime_error("EventTagTask: no config, call SetYamlCfg() before TaskManager::Init()");
  std::cout << "YAML Config file is " << fYamlCfgFileName << std::endl;
  auto* man = TaskManager::GetInstance();
  auto* chain = man->GetChain();

  ResolveFields(fCfg, *chain->GetConfiguration());
  for (const auto& tag : fCfg.tags)
    if (!fHeaders.count(tag.branch))
      fHeaders[tag.branch] = ANALYSISTREE_UTILS_GET<EventHeader*>(chain->GetPointerToBranch(tag.branch));

  for (const auto& [id, bc] : man->GetOutConfig()->GetBranchConfigs())
    if (bc.GetName() == "EventTag")
      throw std::runtime_error("EventTagTask: the output already has an EventTag branch (input was tagged before); "
                               "call TaskManager::SetBranchesExclude({\"EventTag\"}) before Init()");
  BranchConfig tag_conf("EventTag", DetType::kEventHeader, "event tags (bin indices)");
  for (const auto& tag : fCfg.tags)
    tag_conf.AddField<int>("evtag_" + tag.name, "bin index of " + tag.branch + "." + tag.field);
  man->AddBranch(fTagHeader, tag_conf);
  const auto& out_conf = man->GetOutConfig()->GetBranchConfig("EventTag");
  fTagHeader->Init(out_conf);
  for (auto& tag : fCfg.tags) tag.out_field_id = out_conf.GetFieldId("evtag_" + tag.name);

  fTag.assign(fCfg.tags.size(), 0);
  fEntry = 0;
}

void EventTagTask::Exec() {
  for (size_t k = 0; k < fCfg.tags.size(); ++k) {
    const auto& tag = fCfg.tags[k];
    fTag[k] = tag.Bin(ReadField(*fHeaders.at(tag.branch), tag));
    fTagHeader->SetField(fTag[k], tag.out_field_id);
  }
  ++fEntry;
}

void EventTagTask::Finish() {
  std::cout << "EventTagTask: tagged " << fEntry << " events\n";
}
