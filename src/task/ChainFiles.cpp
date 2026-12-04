#include "ChainFiles.hpp"

#include <TChainElement.h>

Int_t ChainFiles::Count() const { return chain_->GetNtrees(); }

std::string ChainFiles::Name(Int_t tree) const {
  return static_cast<TChainElement*>(chain_->GetListOfFiles()->At(tree))->GetTitle();
}

Long64_t ChainFiles::Entries(Int_t tree) const { return chain_->GetTreeOffset()[tree + 1] - chain_->GetTreeOffset()[tree]; }

bool ChainFiles::Moved() const { return chain_->GetTreeNumber() != started_; }

void ChainFiles::Start() { started_ = chain_->GetTreeNumber(); }

bool ChainFiles::Complete(Long64_t written) const { return written == Entries(started_); }
