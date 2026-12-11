#include "format/EventTagFormat.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"
#include "tag/EventTagLayout.hpp"

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/Detector.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include <TCanvas.h>
#include <TChain.h>
#include <TColor.h>
#include <TFile.h>
#include <TGraph.h>
#include <TH2D.h>
#include <TLegend.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TTree.h>

#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

R__LOAD_LIBRARY(libAnalysisTreeBase)
R__LOAD_LIBRARY(libEventTag)

namespace {

std::unique_ptr<TFile> Open(const std::string& path) {
  std::unique_ptr<TFile> f(TFile::Open(path.c_str(), "READ"));
  if (!f || f->IsZombie()) throw std::runtime_error("cannot open " + path);
  return f;
}

TTree* GetTree(TFile& f, const std::string& name) {
  auto* tree = f.Get<TTree>(name.c_str());
  if (!tree) throw std::runtime_error("no tree '" + name + "' in " + f.GetName());
  return tree;
}

struct TagFileCheck {
  Long64_t entries;
  int bad_layout;
};

TagFileCheck CheckTagFile(const std::string& path) {
  const auto f = Open(path);
  TTree* tree = GetTree(*f, kTagTree);
  const bool one_key = f->GetListOfKeys()->GetEntries() == 1;
  const bool one_branch = tree->GetListOfBranches()->GetEntries() == 1 && tree->GetBranch(kTagBranch);
  return {tree->GetEntries(), !one_key + !one_branch};
}

void SetBluePalette() {
  const int n = 3;
  double stops[n] = {0., 0.5, 1.};
  double r[n] = {0.87, 0.42, 0.03}, g[n] = {0.92, 0.62, 0.19}, b[n] = {0.97, 0.84, 0.42};
  TColor::CreateGradientColorTable(n, stops, r, g, b, 99);
  gStyle->SetNumberContours(99);
}

void SavePlot(TH2D& h, const TagAxis& axis, const std::string& out_base) {
  TCanvas c("c", "", 800, 600);
  c.SetRightMargin(0.14);
  c.SetLeftMargin(0.12);
  c.SetGridx(false);
  c.SetGridy(false);
  h.SetStats(false);
  h.SetMinimum(0.5);
  h.Draw("COLZ");

  const int nbins = static_cast<int>(axis.edges.size()) - 1;
  TGraph centres;
  for (int i = 1; i <= nbins; ++i) centres.AddPoint(i, 0.5 * (axis.edges[i - 1] + axis.edges[i]));
  centres.SetLineStyle(2);
  centres.SetLineWidth(2);
  centres.SetLineColor(kGray + 2);
  centres.Draw("L SAME");

  TLegend leg(0.14, 0.80, 0.55, 0.88);
  leg.SetBorderSize(0);
  leg.SetFillStyle(0);
  leg.AddEntry(&centres, "expected: bin centre of category", "l");
  leg.Draw();

  c.SaveAs((out_base + ".pdf").c_str());
  c.SaveAs((out_base + ".png").c_str());
}

}

int validate_evtag(const std::string& file_list, const std::string& first_dir, const std::string& second_dir,
                   const std::string& first_cfg_path, const std::string& second_cfg_path, const std::string& out_dir) {
  gStyle->SetOptTitle(true);
  SetBluePalette();
  const Config cfg1 = ReadConfig(first_cfg_path), cfg2 = ReadConfig(second_cfg_path);
  const int k_sts = cfg2.axes.size() == 2 && cfg2.axes[1].name == cfg1.axes[0].name ? 1 : 0;
  const int k_phi = 1 - k_sts;
  if (cfg1.axes.size() != 1 || cfg2.axes.size() != 2 || cfg2.axes[k_sts].name != cfg1.axes[0].name ||
      cfg2.axes[k_sts].edges != cfg1.axes[0].edges)
    throw std::runtime_error("expected first = {nSTS}, second = {phiRP, nSTS (same binning as first)}");
  const TagAxis& axis_sts = cfg2.axes[k_sts];
  const TagAxis& axis_phi = cfg2.axes[k_phi];
  const std::string src_sts = axis_sts.branch + "." + axis_sts.field, src_phi = axis_phi.branch + "." + axis_phi.field;
  std::printf("second tag order: %s (element 0, most significant), %s (element 1)\n", cfg2.axes[0].name.c_str(),
              cfg2.axes[1].name.c_str());

  const auto inputs = ReadFileList(file_list);
  if (inputs.empty()) throw std::runtime_error(file_list + ": no input files");
  std::unique_ptr<AnalysisTree::Configuration> at_conf(
      Open(inputs.front())->Get<AnalysisTree::Configuration>("Configuration"));
  if (!at_conf) throw std::runtime_error(inputs.front() + ": no Configuration");
  const int id_M = at_conf->GetBranchConfig(axis_sts.branch).GetFieldId(axis_sts.field);
  const int id_psi = at_conf->GetBranchConfig(axis_phi.branch).GetFieldId(axis_phi.field);

  TChain at(cfg1.tree.c_str()), et1(kTagTree), et2(kTagTree);
  int bad_entries = 0, bad_layout = 0;
  for (const auto& in : inputs) {
    const Long64_t n_at = GetTree(*Open(in), cfg1.tree)->GetEntries();
    const std::string path1 = TagFilePath(first_dir, in), path2 = TagFilePath(second_dir, in);
    const TagFileCheck c1 = CheckTagFile(path1), c2 = CheckTagFile(path2);
    bad_entries += (c1.entries != n_at) + (c2.entries != n_at);
    bad_layout += c1.bad_layout + c2.bad_layout;
    at.Add(in.c_str());
    et1.Add(path1.c_str());
    et2.Add(path2.c_str());
    std::printf("input %s: entries AT %lld, first %lld, second %lld\n", RunName(in).c_str(), n_at, c1.entries,
                c2.entries);
  }

  at.AddFriend(&et1, "first");
  at.AddFriend(&et2, "second");
  at.SetBranchStatus("*", false);
  for (const std::string& b : {axis_sts.branch, axis_phi.branch, std::string("VtxTracks")})
    at.SetBranchStatus((b + ".*").c_str(), true);
  at.SetBranchStatus(kTagBranch, true);

  AnalysisTree::EventHeader *sts_header = nullptr, *phi_header = nullptr;
  AnalysisTree::TrackDetector* vtx = nullptr;
  ULong64_t T1 = 0, T2 = 0;
  at.SetBranchAddress((axis_sts.branch + ".").c_str(), &sts_header);
  at.SetBranchAddress((axis_phi.branch + ".").c_str(), &phi_header);
  at.SetBranchAddress("VtxTracks.", &vtx);
  et1.SetBranchAddress(kTagBranch, &T1);
  et2.SetBranchAddress(kTagBranch, &T2);

  const int nb_sts = static_cast<int>(axis_sts.edges.size()) - 1, nb_phi = static_cast<int>(axis_phi.edges.size()) - 1;
  TH2D h_sts("h_sts", ("first: " + src_sts + " vs category;" + axis_sts.name + " category (first);" + src_sts).c_str(),
             nb_sts + 2, -0.5, nb_sts + 1.5, 100, axis_sts.edges.front(), axis_sts.edges.back());
  TH2D h_phi("h_phi",
             ("second: " + src_phi + " vs category;" + axis_phi.name + " category = (second % 10000) / 100;" + src_phi +
              " [rad]")
                 .c_str(),
             nb_phi + 2, -0.5, nb_phi + 1.5, 120, axis_phi.edges.front(), axis_phi.edges.back());

  int bad_first_vs_second = 0;
  int formula_first_vs_second = 0;
  int formula_phi = 0;
  int bad_bin_sts = 0, bad_bin_phi = 0;
  int bad_roundtrip = 0;
  int bad_nvtx = 0;
  int under_over = 0;

  const Long64_t n = at.GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    at.GetEntry(i);
    const int M = sts_header->GetField<int>(id_M);
    const double psi = phi_header->GetField<float>(id_psi);
    if (M != static_cast<int>(vtx->GetNumberOfChannels())) ++bad_nvtx;

    if (ParseTag(cfg1, FormatTag(cfg1, T1)) != T1 || ParseTag(cfg2, FormatTag(cfg2, T2)) != T2) ++bad_roundtrip;

    const int first_cat = BinOf(T1, cfg1.axes.size(), 0);
    const int sts_cat = BinOf(T2, cfg2.axes.size(), k_sts), phi_cat = BinOf(T2, cfg2.axes.size(), k_phi);
    if (first_cat != sts_cat) ++bad_first_vs_second;
    if (T1 != T2 % kAxisBase) ++formula_first_vs_second;
    if (static_cast<ULong64_t>(phi_cat) != (T2 % (kAxisBase * kAxisBase)) / kAxisBase) ++formula_phi;

    if (first_cat != axis_sts.Bin(M)) ++bad_bin_sts;
    if (phi_cat != axis_phi.Bin(psi)) ++bad_bin_phi;
    if (first_cat == 0 || first_cat == nb_sts + 1 || phi_cat == 0 || phi_cat == nb_phi + 1) ++under_over;

    h_sts.Fill(static_cast<double>(first_cat), M);
    h_phi.Fill(static_cast<double>(phi_cat), psi);
  }
  at.ResetBranchAddresses();
  et1.ResetBranchAddresses();
  et2.ResetBranchAddresses();

  gSystem->mkdir(out_dir.c_str(), true);
  SavePlot(h_sts, axis_sts, out_dir + "/nsts_vs_category");
  SavePlot(h_phi, axis_phi, out_dir + "/phirp_vs_category");

  const std::vector<std::pair<std::string, int>> checks = {
      {"tag file entries != AT file entries", bad_entries},
      {"first != second % 100", formula_first_vs_second},
      {axis_phi.name + " != second % 1e4 / 1e2", formula_phi},
      {"first != " + axis_sts.name + " element of second (config order)", bad_first_vs_second},
      {axis_sts.name + " category != Bin(" + src_sts + ")", bad_bin_sts},
      {axis_phi.name + " category != Bin(" + src_phi + ")", bad_bin_phi},
      {"tag file is not exactly one tree with one evtag", bad_layout},
      {"ParseTag(FormatTag(evtag)) != evtag", bad_roundtrip},
      {src_sts + " != number of VtxTracks", bad_nvtx},
  };
  int failures = 0;
  for (const auto& check : checks) failures += check.second;

  std::printf("\n================ EventTagger consistency validation (%lld events, %zu files) ================\n", n,
              inputs.size());
  std::printf("tag layout: one ULong64_t evtag per event, 2 decimal digits per tag, first tag most significant\n");
  std::printf("  first = %s,  second = %s*100 + %s\n\n", axis_sts.name.c_str(), cfg2.axes[0].name.c_str(),
              cfg2.axes[1].name.c_str());
  std::printf("checks (must be 0):\n");
  for (const auto& [label, count] : checks) std::printf("  %-52s: %d\n", label.c_str(), count);
  std::printf("info:\n");
  std::printf("  %-52s: %d\n", "events in an underflow/overflow category", under_over);
  std::printf("plots: %s/nsts_vs_category.{pdf,png}, %s/phirp_vs_category.{pdf,png}\n", out_dir.c_str(), out_dir.c_str());
  std::printf("%s\n", failures == 0 ? "VALIDATION PASSED" : "VALIDATION FAILED");
  return failures;
}
