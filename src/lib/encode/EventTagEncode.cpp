#include "encode/EventTagEncode.hpp"

#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <vector>

#include <TFile.h>
#include <TKey.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "input/EventTagInput.hpp"

namespace fs = std::filesystem;
using AnalysisTree::BranchConfig;
using AnalysisTree::Configuration;
using AnalysisTree::DetType;
using AnalysisTree::EventHeader;

std::vector<int> EncodeValues(const Config& cfg, const std::vector<double>& values) {
  if (values.size() != cfg.tags.size())
    throw std::invalid_argument("EncodeValues: " + std::to_string(values.size()) + " values, config defines " +
                                std::to_string(cfg.tags.size()) + " tags");
  std::vector<int> bins(values.size());
  for (std::size_t k = 0; k < values.size(); ++k) bins[k] = cfg.tags[k].Bin(values[k]);
  return bins;
}

EncodeResult EncodeFile(const std::string& in_path, Config& cfg, const std::string& out_dir) {
  TFile in(in_path.c_str(), "READ");
  if (in.IsZombie()) throw std::runtime_error("cannot open " + in_path);
  auto* in_conf = in.Get<Configuration>("Configuration");
  if (!in_conf) throw std::runtime_error("no Configuration in " + in_path);
  TTree* tree = FindTree(in, cfg.tree);

  BranchConfig tag_conf("EventTag", DetType::kEventHeader, "event tags (bin indices)");
  ResolveFields(cfg, *in_conf);
  for (const auto& tag : cfg.tags)
    tag_conf.AddField<int>("evtag_" + tag.name, "bin index of " + tag.branch + "." + tag.field);
  for (auto& tag : cfg.tags) tag.out_field_id = tag_conf.GetFieldId("evtag_" + tag.name);

  const fs::path out_path = fs::path(out_dir) / ("evtag." + fs::path(in_path).filename().string());
  TFile out(out_path.c_str(), "RECREATE");
  if (out.IsZombie()) throw std::runtime_error("cannot create " + out_path.string());

  tree->SetBranchStatus("*", true);
  out.cd();
  auto* out_tree = new TTree(tree->GetName(), "AnalysisTree event tags");

  auto* tag_header = new EventHeader(tag_conf.GetId(), tag_conf);
  std::vector<int> evtag(cfg.tags.size());
  out_tree->Branch("EventTag.", "AnalysisTree::EventHeader", &tag_header);
  out_tree->Branch("evtag", &evtag);

  std::map<std::string, EventHeader*> headers;
  AttachHeaders(*tree, cfg, headers);

  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    tree->GetEntry(i);
    for (size_t k = 0; k < cfg.tags.size(); ++k) {
      const auto& tag = cfg.tags[k];
      evtag[k] = tag.Bin(ReadField(*headers[tag.branch], tag));
      tag_header->SetField(evtag[k], tag.out_field_id);
    }
    out_tree->Fill();
  }
  tree->ResetBranchAddresses();

  Configuration out_conf("Configuration");
  out_conf.AddBranchConfig(tag_conf);

  out.cd();
  out_tree->Write("", TObject::kOverwrite);
  out_conf.Write("Configuration");
  std::set<std::string> written{"Configuration", tree->GetName()};
  for (auto* obj : *in.GetListOfKeys()) {
    auto* key = static_cast<TKey*>(obj);
    const std::string kname = key->GetName();
    if (!written.insert(kname).second) continue;
    std::unique_ptr<TObject> o(key->ReadObj());
    out.cd();
    o->Write(kname.c_str());
  }
  out.Close();
  delete tag_header;
  return {n, out_path.string()};
}
