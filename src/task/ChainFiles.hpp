#ifndef EVENTTAGGER_CHAINFILES_HPP
#define EVENTTAGGER_CHAINFILES_HPP

#include <string>

#include <RtypesCore.h>

#include <AnalysisTree/Chain.hpp>

class ChainFiles {
 public:
  ChainFiles() = default;
  explicit ChainFiles(AnalysisTree::Chain* chain) : chain_(chain) {}

  Int_t Count() const;
  std::string Name(Int_t tree) const;
  Long64_t Entries(Int_t tree) const;

  bool Moved() const;
  Int_t Started() const { return started_; }
  void Start();
  bool Complete(Long64_t written) const;

  template <typename Writer, typename Path>
  Int_t WriteEmpty(Path path) const {
    Int_t written = 0;
    for (Int_t tree = 0; tree < Count(); ++tree) {
      if (Entries(tree) != 0) continue;
      Writer empty;
      empty.Open(path(tree));
      empty.Close();
      ++written;
    }
    return written;
  }

 private:
  AnalysisTree::Chain* chain_{nullptr};
  Int_t started_{-1};
};

#endif
