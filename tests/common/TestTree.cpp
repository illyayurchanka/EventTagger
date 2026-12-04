#include "TestTree.hpp"

#include <cmath>
#include <memory>
#include <stdexcept>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/BranchConfig.hpp>
#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/Detector.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "distance/EventTagDistance.hpp"
#include "output/EventTagOutput.hpp"

using AnalysisTree::DetType;
using AnalysisTree::Types;

namespace {
void AddField(AnalysisTree::BranchConfig& bc, const FieldSpec& f) {
  switch (f.type) {
    case Types::kFloat: bc.AddField<float>(f.name); break;
    case Types::kInteger: bc.AddField<int>(f.name); break;
    case Types::kBool: bc.AddField<bool>(f.name); break;
    case Types::kDouble: bc.AddField<double>(f.name); break;
    default: throw std::runtime_error("WriteTree: unsupported type of field " + f.name);
  }
}

void SetField(AnalysisTree::Container& row, const AnalysisTree::BranchConfig& bc, const FieldSpec& f, double v) {
  const int id = bc.GetFieldId(f.name);
  switch (f.type) {
    case Types::kFloat: row.SetField(static_cast<float>(v), id); break;
    case Types::kInteger: row.SetField(static_cast<int>(v), id); break;
    case Types::kBool: row.SetField(v != 0., id); break;
    case Types::kDouble: row.SetField(v, id); break;
    default: break;
  }
}

class BranchWriter {
 public:
  BranchWriter(TTree& tree, const BranchSpec& spec) : spec_(spec), config_(spec.name, spec.type) {
    for (const auto& f : spec.fields) AddField(config_, f);
    switch (spec.type) {
      case DetType::kEventHeader:
        header_ = new AnalysisTree::EventHeader(config_.GetId());
        header_->Init(config_);
        tree.Branch((spec.name + ".").c_str(), &header_);
        break;
      case DetType::kParticle:
        particles_ = new AnalysisTree::Particles(config_.GetId());
        tree.Branch((spec.name + ".").c_str(), &particles_);
        break;
      case DetType::kTrack:
        tracks_ = new AnalysisTree::TrackDetector(config_.GetId());
        tree.Branch((spec.name + ".").c_str(), &tracks_);
        break;
      default: throw std::runtime_error("WriteTree: unsupported type of branch " + spec.name);
    }
  }

  ~BranchWriter() {
    delete header_;
    delete particles_;
    delete tracks_;
  }

  BranchWriter(const BranchWriter&) = delete;
  BranchWriter& operator=(const BranchWriter&) = delete;

  void Set(std::size_t event) {
    AnalysisTree::Container* row = header_;
    if (particles_) {
      particles_->ClearChannels();
      row = &particles_->AddChannel(config_);
    }
    if (tracks_) {
      tracks_->ClearChannels();
      row = &tracks_->AddChannel(config_);
    }
    for (const auto& f : spec_.fields) SetField(*row, config_, f, f.values.at(event));
  }

  const AnalysisTree::BranchConfig& Config() const { return config_; }

 private:
  const BranchSpec& spec_;
  AnalysisTree::BranchConfig config_;
  AnalysisTree::EventHeader* header_{nullptr};
  AnalysisTree::Particles* particles_{nullptr};
  AnalysisTree::TrackDetector* tracks_{nullptr};
};

std::size_t EventCount(const TreeSpec& spec) {
  std::size_t n = 0;
  bool first = true;
  for (const auto& b : spec.branches)
    for (const auto& f : b.fields) {
      if (!first && f.values.size() != n)
        throw std::runtime_error("WriteTree: field " + b.name + "." + f.name + " has " + std::to_string(f.values.size()) +
                                 " values, expected " + std::to_string(n));
      n = f.values.size();
      first = false;
    }
  return n;
}
}

TreeSpec SampleSpec() {
  const double nan = std::nan("");
  TreeSpec s;
  s.branches = {
      {"SimEventHeader", DetType::kEventHeader,
       {{"b", Types::kFloat, {-1., 0., 1.99, 2., 15.99, 16., nan, 7.5}},
        {"psi", Types::kDouble, {0., 0.5, 1., 1.5, 2., 2.5, 3., 6.}}}},
      {"RecEventHeader", DetType::kEventHeader,
       {{"M", Types::kInteger, {0, 49, 50, 99, 100, 399, 1000, 2000}},
        {"trig", Types::kBool, {0, 1, 0, 1, 0, 1, 0, 1}},
        {"E", Types::kFloat, {-5., 0., 10., 20., 30., 40., 50., 60.}}}},
      {"SimParticles", DetType::kParticle, {{"w", Types::kFloat, {1., 2., 3., 4., 5., 6., 7., 8.}}}},
  };
  return s;
}

const FieldSpec& FieldOf(const TreeSpec& spec, const std::string& branch, const std::string& field) {
  for (const auto& b : spec.branches)
    if (b.name == branch)
      for (const auto& f : b.fields)
        if (f.name == field) return f;
  throw std::runtime_error("FieldOf: no field " + branch + "." + field);
}

Long64_t WriteTree(const std::string& path, const TreeSpec& spec) {
  const std::size_t n = EventCount(spec);
  std::unique_ptr<TFile> file(TFile::Open(path.c_str(), "RECREATE"));
  if (!file || file->IsZombie()) throw std::runtime_error("WriteTree: cannot create " + path);
  file->cd();
  auto* tree = new TTree(spec.tree.c_str(), "test tree");
  std::vector<std::unique_ptr<BranchWriter>> writers;
  AnalysisTree::Configuration conf("test");
  for (const auto& b : spec.branches) {
    writers.push_back(std::make_unique<BranchWriter>(*tree, b));
    conf.AddBranchConfig(writers.back()->Config());
  }
  for (std::size_t i = 0; i < n; ++i) {
    for (auto& w : writers) w->Set(i);
    tree->Fill();
  }
  tree->Write();
  if (spec.with_configuration) conf.Write("Configuration");
  file->Close();
  return static_cast<Long64_t>(n);
}

std::vector<ULong64_t> ReadTags(const std::string& path, const std::string& tree_name) {
  std::unique_ptr<TFile> file(TFile::Open(path.c_str(), "READ"));
  if (!file || file->IsZombie()) throw std::runtime_error("ReadTags: cannot open " + path);
  auto* tree = file->Get<TTree>(tree_name.c_str());
  if (!tree) throw std::runtime_error("ReadTags: no tree " + tree_name + " in " + path);
  ULong64_t tag = 0;
  if (tree->SetBranchAddress(kTagBranch, &tag) < 0) throw std::runtime_error("ReadTags: no branch evtag in " + path);
  std::vector<ULong64_t> tags(static_cast<std::size_t>(tree->GetEntries()));
  for (Long64_t i = 0; i < tree->GetEntries(); ++i) {
    tree->GetEntry(i);
    tags[static_cast<std::size_t>(i)] = tag;
  }
  tree->ResetBranchAddresses();
  return tags;
}

std::vector<bool> ReadMask(const std::string& path, const std::string& tree_name) {
  std::unique_ptr<TFile> file(TFile::Open(path.c_str(), "READ"));
  if (!file || file->IsZombie()) throw std::runtime_error("ReadMask: cannot open " + path);
  auto* tree = file->Get<TTree>(tree_name.c_str());
  if (!tree) throw std::runtime_error("ReadMask: no tree " + tree_name + " in " + path);
  Bool_t near = false;
  if (tree->SetBranchAddress(kMaskBranch, &near) < 0) throw std::runtime_error("ReadMask: no branch evmask in " + path);
  std::vector<bool> mask;
  for (Long64_t i = 0; i < tree->GetEntries(); ++i) {
    tree->GetEntry(i);
    mask.push_back(near);
  }
  tree->ResetBranchAddresses();
  return mask;
}
