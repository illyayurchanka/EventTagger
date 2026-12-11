#include "EventTagSelection.hpp"

#include <utility>

#include <AnalysisTree/TaskManager.hpp>

TagSelection::TagSelection(TagFilter filter, std::string tag_dir)
    : filter_(std::move(filter)), reader_(std::in_place, std::move(tag_dir)) {}

TagSelection::TagSelection(TagFilter filter, const EventTagTask& tagger) : filter_(std::move(filter)), tagger_(&tagger) {}

bool TagSelection::Pass() { return filter_.Pass(CurrentTag()); }

ULong64_t TagSelection::CurrentTag() {
  if (tagger_) return tagger_->GetTag();
  auto* chain = AnalysisTree::TaskManager::GetInstance()->GetChain();
  return reader_->Tag(chain->GetFile()->GetName(), chain->GetTree()->GetReadEntry());
}
