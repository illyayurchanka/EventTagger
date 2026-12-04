#ifndef EVENTTAGGER_EVENTTAGDISTANCE_HPP
#define EVENTTAGGER_EVENTTAGDISTANCE_HPP

#include <memory>
#include <string>
#include <vector>

#include <RtypesCore.h>
#include <TFile.h>
#include <TTree.h>

constexpr const char* kMaskBranch = "evmask";

int TagDistance2(ULong64_t a, ULong64_t b);
bool WithinDistance(ULong64_t tag, ULong64_t center, double max_distance);
void CheckDistance(double max_distance);

struct NearEvent {
  Long64_t entry{0};
  ULong64_t tag{0};
  int distance2{0};
};

std::vector<NearEvent> NearEvents(const std::string& tag_file, const std::string& tree_name, ULong64_t center,
                                  double max_distance);

std::string MaskFilePath(const std::string& out_dir, const std::string& in_path);

class MaskFileWriter {
 public:
  MaskFileWriter() = default;
  ~MaskFileWriter();
  MaskFileWriter(const MaskFileWriter&) = delete;
  MaskFileWriter& operator=(const MaskFileWriter&) = delete;

  void Open(const std::string& path, const std::string& tree_name);
  void Fill(bool near);
  void Close();
  void Discard();

  bool IsOpen() const { return file_ != nullptr; }
  Long64_t Entries() const { return tree_ ? tree_->GetEntries() : 0; }

 private:
  std::unique_ptr<TFile> file_;
  TTree* tree_{nullptr};
  Bool_t near_{false};
  std::string path_;
};

#endif
