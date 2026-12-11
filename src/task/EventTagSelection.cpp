#include "EventTagSelection.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include <TFile.h>

#include <AnalysisTree/TaskManager.hpp>

#include "output/EventTagOutput.hpp"

TagSelection::TagSelection(TagFilter filter) : filter_(std::move(filter)) {}

TagSelection::TagSelection(TagFilter filter, const EventTagTask& tagger) : filter_(std::move(filter)), tagger_(&tagger) {}

bool TagSelection::Pass() { return filter_.Pass(CurrentTag()); }

ULong64_t TagSelection::CurrentTag() {
  if (tagger_) return tagger_->GetTag();
  auto* chain = AnalysisTree::TaskManager::GetInstance()->GetChain();
  if (chain->GetTreeNumber() != tree_number_) FollowFile();
  return *static_cast<ULong64_t*>(leaf_->GetValuePointer());
}

void TagSelection::FollowFile() {
  auto* chain = AnalysisTree::TaskManager::GetInstance()->GetChain();
  tags_ = chain->GetFriend(kTagTree);
  if (!tags_)
    throw std::runtime_error(std::string("TagSelection: no friend tree '") + kTagTree +
                             "', give the tag files to the TaskManager: Init({files, tags}, {tree, \"" + kTagTree + "\"})");
  const std::string in = chain->GetFile()->GetName();
  const std::string tag_file = tags_->GetCurrentFile()->GetName();
  if (RunName(tag_file) != RunName(in))
    throw std::runtime_error("TagSelection: " + in + " is read with the tag file " + tag_file +
                             ", list the tag files in the same order as the inputs");
  const Long64_t events = chain->GetTree()->GetEntries();
  const Long64_t tags = tags_->GetTree()->GetEntries();
  if (tags != events)
    throw std::runtime_error("TagSelection: " + in + " has " + std::to_string(events) + " events, its tag file " +
                             tag_file + " has " + std::to_string(tags));
  leaf_ = tags_->GetTree()->GetLeaf(kTagBranch);
  if (!leaf_) throw std::runtime_error("TagSelection: no branch '" + std::string(kTagBranch) + "' in " + tag_file);
  tree_number_ = chain->GetTreeNumber();
}
