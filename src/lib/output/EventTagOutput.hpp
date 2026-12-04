#ifndef EVENTTAGGER_EVENTTAGOUTPUT_HPP
#define EVENTTAGGER_EVENTTAGOUTPUT_HPP

#include <memory>
#include <string>
#include <vector>

#include <RtypesCore.h>
#include <TFile.h>
#include <TTree.h>

#include "config/EventTagConfig.hpp"

constexpr const char* kTagBranch = "evtag";
constexpr const char* kTagTree = "evTree";

std::string TagFilePath(const std::string& out_dir, const std::string& in_path);
void CheckTagFilePaths(const std::string& out_dir, const std::vector<std::string>& in_paths);

class TagFileWriter {
 public:
  TagFileWriter() = default;
  ~TagFileWriter();
  TagFileWriter(const TagFileWriter&) = delete;
  TagFileWriter& operator=(const TagFileWriter&) = delete;

  void Open(const std::string& path);
  void Fill(ULong64_t tag);
  void Close();

  bool IsOpen() const { return file_ != nullptr; }
  Long64_t Entries() const { return tree_ ? tree_->GetEntries() : 0; }
  const std::string& Path() const { return path_; }

 private:
  std::unique_ptr<TFile> file_;
  TTree* tree_{nullptr};
  ULong64_t tag_{0};
  std::string path_;
};

struct EncodeResult {
  long long events{0};
  std::string output;
};

EncodeResult EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir);

#endif
