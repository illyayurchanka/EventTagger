#ifndef EVENTTAGGER_EVENTTAGREADER_HPP
#define EVENTTAGGER_EVENTTAGREADER_HPP

#include <memory>
#include <string>

#include <RtypesCore.h>
#include <TFile.h>
#include <TTree.h>

class TagReader {
 public:
  explicit TagReader(std::string tag_dir);

  ULong64_t Tag(const std::string& in_path, Long64_t entry);

 private:
  void Open(const std::string& in_path);

  std::string dir_;
  std::string open_in_;
  std::unique_ptr<TFile> file_;
  TTree* tree_{nullptr};
  ULong64_t tag_{0};
};

#endif
