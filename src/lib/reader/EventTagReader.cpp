#include "reader/EventTagReader.hpp"

#include <stdexcept>
#include <utility>

#include <TDirectory.h>

#include "output/EventTagOutput.hpp"

TagReader::TagReader(std::string tag_dir) : dir_(std::move(tag_dir)) {}

void TagReader::Open(const std::string& in_path) {
  const std::string path = TagFilePath(dir_, in_path);
  TDirectory::TContext keep_dir;
  std::unique_ptr<TFile> file(TFile::Open(path.c_str(), "READ"));
  if (!file || file->IsZombie()) throw std::runtime_error("cannot open tag file " + path);
  auto* tree = file->Get<TTree>(kTagTree);
  if (!tree) throw std::runtime_error("no tree '" + std::string(kTagTree) + "' in " + path);
  if (tree->SetBranchAddress(kTagBranch, &tag_) < 0)
    throw std::runtime_error("no branch '" + std::string(kTagBranch) + "' in " + path);
  file_ = std::move(file);
  tree_ = tree;
  open_in_ = in_path;
}

ULong64_t TagReader::Tag(const std::string& in_path, Long64_t entry) {
  if (!file_ || in_path != open_in_) Open(in_path);
  if (entry < 0 || entry >= tree_->GetEntries())
    throw std::runtime_error("entry " + std::to_string(entry) + " of " + in_path + ": its tag file " + file_->GetName() +
                             " has " + std::to_string(tree_->GetEntries()) + " entries");
  if (tree_->GetEntry(entry) <= 0)
    throw std::runtime_error("cannot read entry " + std::to_string(entry) + " of " + file_->GetName());
  return tag_;
}
