#ifndef EVENTTAGGER_EVENTTAGOUTPUT_HPP
#define EVENTTAGGER_EVENTTAGOUTPUT_HPP

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <RtypesCore.h>
#include <TDirectory.h>
#include <TFile.h>
#include <TTree.h>

#include "codec/EventTagCodec.hpp"
#include "config/EventTagConfig.hpp"
#include "input/EventTagInput.hpp"

constexpr const char* kTagBranch = "evtag";
constexpr const char* kTagTree = "evTree";

std::string TagFilePath(const std::string& out_dir, const std::string& in_path);
void CheckTagFilePaths(const std::string& out_dir, const std::vector<std::string>& in_paths);

template <typename Spec>
class FileWriter {
 public:
  FileWriter() = default;
  ~FileWriter() { Discard(); }
  FileWriter(const FileWriter&) = delete;
  FileWriter& operator=(const FileWriter&) = delete;

  void Open(const std::string& path) {
    Close();
    TDirectory::TContext keep_dir;
    path_ = path;
    temp_ = path + ".tmp";
    file_.reset(TFile::Open(temp_.c_str(), "RECREATE"));
    if (!file_ || file_->IsZombie()) {
      file_.reset();
      throw std::runtime_error("cannot create " + path);
    }
    file_->cd();
    tree_ = new TTree(Spec::kTree, Spec::kTitle);
    tree_->Branch(Spec::kBranch, &value_, Spec::kLeaf);
  }

  void Fill(typename Spec::Value value) {
    if (!tree_)
      throw std::runtime_error("cannot write " + std::string(Spec::kWhat) + ": no " + Spec::kWhat + " file is open");
    value_ = value;
    if (tree_->Fill() < 0) throw std::runtime_error("cannot write to " + path_);
  }

  void Close() {
    if (!file_) return;
    const bool written = WriteFile();
    file_.reset();
    tree_ = nullptr;
    std::error_code ec;
    if (written) std::filesystem::rename(temp_, path_, ec);
    if (!written || ec) {
      std::filesystem::remove(temp_, ec);
      throw std::runtime_error("cannot write " + path_);
    }
  }

  void Discard() {
    if (!file_) return;
    file_->Close();
    file_.reset();
    tree_ = nullptr;
    std::error_code ec;
    std::filesystem::remove(temp_, ec);
  }

  bool IsOpen() const { return file_ != nullptr; }
  Long64_t Entries() const { return tree_ ? tree_->GetEntries() : 0; }
  const std::string& Path() const { return path_; }

 private:
  bool WriteFile() {
    const Long64_t entries = tree_->GetEntries();
    {
      TDirectory::TContext keep_dir;
      file_->cd();
      if (tree_->Write("", TObject::kOverwrite) <= 0) {
        file_->Close();
        return false;
      }
      file_->Close();
    }
    std::unique_ptr<TFile> check(TFile::Open(temp_.c_str(), "READ"));
    auto* tree = check && !check->IsZombie() ? check->Get<TTree>(Spec::kTree) : nullptr;
    return tree && tree->GetEntries() == entries;
  }

  std::unique_ptr<TFile> file_;
  TTree* tree_{nullptr};
  typename Spec::Value value_{};
  std::string path_;
  std::string temp_;
};

struct TagFileSpec {
  using Value = ULong64_t;
  static constexpr const char* kTree = kTagTree;
  static constexpr const char* kBranch = kTagBranch;
  static constexpr const char* kLeaf = "evtag/l";
  static constexpr const char* kTitle = "event tags";
  static constexpr const char* kWhat = "tag";
};

using TagFileWriter = FileWriter<TagFileSpec>;

class TagFileEncoder {
 public:
  void Open(const Config& cfg, const std::string& path);
  ULong64_t Add(const AxisHeaders& headers);
  void Finish();
  void Discard();

  bool IsOpen() const { return writer_.IsOpen(); }
  Long64_t Entries() const { return writer_.Entries(); }
  const std::string& Path() const { return writer_.Path(); }

 private:
  const Config* cfg_{nullptr};
  TagFileWriter writer_;
  AxisCoverage coverage_;
};

struct EncodeResult {
  long long events{0};
  std::string output;
};

EncodeResult EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir);

#endif
