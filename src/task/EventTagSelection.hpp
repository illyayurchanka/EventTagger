#ifndef EVENTTAGGER_EVENTTAGSELECTION_HPP
#define EVENTTAGGER_EVENTTAGSELECTION_HPP

#include <string>
#include <vector>

#include <RtypesCore.h>
#include <TLeaf.h>
#include <TTree.h>

#include <AnalysisTree/Chain.hpp>

#include "EventTagTask.hpp"
#include "filter/EventTagFilter.hpp"

void AddTagFriend(AnalysisTree::Chain& chain, const std::string& tag_dir);
void AddTagFriend(AnalysisTree::Chain& chain, const std::vector<std::string>& tag_files);

class TagSelection {
 public:
  explicit TagSelection(TagFilter filter);
  TagSelection(TagFilter filter, const EventTagTask& tagger);

  bool Pass();

 private:
  ULong64_t CurrentTag();
  void FollowFile();

  TagFilter filter_;
  const EventTagTask* tagger_{nullptr};
  TTree* tags_{nullptr};
  TLeaf* leaf_{nullptr};
  Int_t tree_number_{-1};
};

#endif
