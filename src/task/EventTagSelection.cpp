#include "EventTagSelection.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>

#include <TChain.h>
#include <TFile.h>

#include <AnalysisTree/TaskManager.hpp>

#include "output/EventTagOutput.hpp"

void AddTagFriend(AnalysisTree::Chain& chain, const std::string& tag_dir) {
  auto* tags = new TChain(kTagTree);
  for (const TObject* element : *chain.GetListOfFiles()) {
    const std::string in = element->GetTitle();
    const std::string tag_file = TagFilePath(tag_dir, in);
    if (!std::filesystem::exists(tag_file))
      throw std::runtime_error("AddTagFriend: no tag file " + tag_file + " for " + in);
    tags->Add(tag_file.c_str());
  }
  chain.AddFriend(tags, kTagTree);
}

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
                             "', call AddTagFriend(*TaskManager::GetInstance()->GetChain(), tag_dir) after TaskManager::Init");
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
