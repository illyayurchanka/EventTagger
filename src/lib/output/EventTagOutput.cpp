#include "output/EventTagOutput.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>

#include "codec/EventTagCodec.hpp"
#include "input/EventTagInput.hpp"

namespace fs = std::filesystem;

TagFileFormat ParseTagFileFormat(const std::string& text) {
  if (text == "root") return TagFileFormat::kRoot;
  if (text == "at") return TagFileFormat::kAnalysisTree;
  throw std::runtime_error("tag file format '" + text + "': must be root or at");
}

std::string RunName(const std::string& in_path) {
  const std::string name = fs::path(in_path).filename().string();
  return name.substr(0, name.find('.'));
}

std::string TagFilePath(const std::string& out_dir, const std::string& in_path) {
  return (fs::path(out_dir) / (RunName(in_path) + ".evtag.root")).string();
}

TTree* MakeTagTree(ULong64_t& tag, TagFileFormat format) {
  if (format == TagFileFormat::kAnalysisTree) AnalysisTree::Configuration().Write("Configuration");
  auto* tree = new TTree(kTagTree, "event tags");
  tree->Branch(kTagBranch, &tag, "evtag/l");
  return tree;
}

Long64_t EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir, TagFileFormat format) {
  TFile in(in_path.c_str(), "READ");
  if (in.IsZombie()) throw std::runtime_error("cannot open " + in_path);
  auto* in_conf = in.Get<AnalysisTree::Configuration>("Configuration");
  if (!in_conf) throw std::runtime_error("no Configuration in " + in_path);
  TTree* tree = FindTree(in, cfg.tree);

  Config resolved = cfg;
  ResolveFields(resolved, *in_conf);
  const TreeHeaders headers(*tree, resolved);

  const std::string out_path = TagFilePath(out_dir, in_path);
  TFile out(out_path.c_str(), "RECREATE");
  if (out.IsZombie()) throw std::runtime_error("cannot create " + out_path);
  ULong64_t tag = 0;
  TTree* tags = MakeTagTree(tag, format);

  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    if (tree->GetEntry(i) <= 0) throw std::runtime_error("cannot read entry " + std::to_string(i) + " of " + in_path);
    tag = Encode(resolved, ReadValues(headers.ByAxis(), resolved));
    tags->Fill();
  }
  out.Write();
  return n;
}
