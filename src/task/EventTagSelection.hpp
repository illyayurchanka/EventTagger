#ifndef EVENTTAGGER_EVENTTAGSELECTION_HPP
#define EVENTTAGGER_EVENTTAGSELECTION_HPP

#include <optional>
#include <string>

#include <RtypesCore.h>

#include "EventTagTask.hpp"
#include "filter/EventTagFilter.hpp"
#include "reader/EventTagReader.hpp"

class TagSelection {
 public:
  TagSelection(TagFilter filter, std::string tag_dir);
  TagSelection(TagFilter filter, const EventTagTask& tagger);

  bool Pass();

 private:
  ULong64_t CurrentTag();

  TagFilter filter_;
  const EventTagTask* tagger_{nullptr};
  std::optional<TagReader> reader_;
};

#endif
