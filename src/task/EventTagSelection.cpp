#include "EventTagSelection.hpp"

#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <TChain.h>
#include <TFile.h>

#include <AnalysisTree/TaskManager.hpp>

#include "output/EventTagOutput.hpp"

void AddTagFriend(AnalysisTree::Chain& chain, const std::string& tag_dir) {
  std::vector<std::string> tag_files;
  for (const TObject* element : *chain.GetListOfFiles()) tag_files.push_back(TagFilePath(tag_dir, element->GetTitle()));
  AddTagFriend(chain, tag_files);
}

void AddTagFriend(AnalysisTree::Chain& chain, const std::vector<std::string>& tag_files) {
  const TObjArray& inputs = *chain.GetListOfFiles();
  if (static_cast<std::size_t>(inputs.GetEntries()) != tag_files.size())
    throw std::runtime_error("AddTagFriend: " + std::to_string(tag_files.size()) + " tag files for " +
                             std::to_string(inputs.GetEntries()) + " inputs");
  for (std::size_t i = 0; i < tag_files.size(); ++i) {
    const std::string in = inputs.At(static_cast<Int_t>(i))->GetTitle();
    const std::string& tag_file = tag_files[i];
    if (!std::filesystem::exists(tag_file))
      throw std::runtime_error("AddTagFriend: no tag file " + tag_file + " for " + in);
    if (RunName(tag_file) != RunName(in))
      throw std::runtime_error("AddTagFriend: tag file " + tag_file + " is not for " + in +
                               ", list the tag files in the same order as the inputs");
  }
  auto* tags = new TChain(kTagTree);
  for (const std::string& tag_file : tag_files) tags->Add(tag_file.c_str());
  chain.AddFriend(tags, kTagTree);
  chain.GetUserInfo()->Add(tags);
}

TagSelection::TagSelection(TagFilter filter) : filter_(std::move(filter)) {}

TagSelection::TagSelection(TagFilter filter, const EventTagTask& tagger) : filter_(std::move(filter)), tagger_(&tagger) {
  filter_.SetDefaultNorm(Norms(tagger.GetConfig()));
}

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
  filter_.SetDefaultNorm(ReadNorms(*tags_->GetCurrentFile()));
  leaf_ = tags_->GetTree()->GetLeaf(kTagBranch);
  if (!leaf_) throw std::runtime_error("TagSelection: no branch '" + std::string(kTagBranch) + "' in " + tag_file);
  tree_number_ = chain->GetTreeNumber();
}
