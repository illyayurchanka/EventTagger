#include "format/EventTagFormat.hpp"
#include "output/EventTagOutput.hpp"
#include "tag/EventTagLayout.hpp"

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/Detector.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include <TCanvas.h>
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
#include <string>

R__LOAD_LIBRARY(libAnalysisTreeBase)
R__LOAD_LIBRARY(libEventTag)

namespace {

struct EtFile {
  std::unique_ptr<TFile> file;
  TTree* tree{nullptr};
  ULong64_t evtag{0};
  int bad_layout{0};
};

std::unique_ptr<EtFile> OpenEt(const std::string& path, const Config& cfg) {
  auto et = std::make_unique<EtFile>();
  et->file.reset(TFile::Open(path.c_str(), "READ"));
  if (!et->file || et->file->IsZombie()) throw std::runtime_error("cannot open " + path);
  et->tree = et->file->Get<TTree>(kTagTree);
  if (!et->tree) throw std::runtime_error(path + ": no tree '" + std::string(kTagTree) + "'");
  const bool one_key = et->file->GetListOfKeys()->GetEntries() == 1;
  const bool one_branch = et->tree->GetListOfBranches()->GetEntries() == 1 && et->tree->GetBranch(kTagBranch);
  et->bad_layout = !one_key + !one_branch;
  return et;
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

int validate_evtag(const std::string& at_path, const std::string& first_path, const std::string& second_path,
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
  std::printf("second.eventtag.root tag order: %s (element 0, most significant), %s (element 1)\n",
              cfg2.axes[0].name.c_str(), cfg2.axes[1].name.c_str());

  std::unique_ptr<TFile> at_file(TFile::Open(at_path.c_str(), "READ"));
  if (!at_file || at_file->IsZombie()) throw std::runtime_error("cannot open " + at_path);
  auto* at = at_file->Get<TTree>(cfg1.tree.c_str());
  auto* at_conf = at_file->Get<AnalysisTree::Configuration>("Configuration");
  if (!at || !at_conf) throw std::runtime_error(at_path + ": no tree or Configuration");
  const int id_M = at_conf->GetBranchConfig(axis_sts.branch).GetFieldId(axis_sts.field);
  const int id_psi = at_conf->GetBranchConfig(axis_phi.branch).GetFieldId(axis_phi.field);

  const auto et1 = OpenEt(first_path, cfg1), et2 = OpenEt(second_path, cfg2);
  const Long64_t n = at->GetEntries();
  std::printf("entries: AT %lld, first %lld, second %lld\n", n, et1->tree->GetEntries(), et2->tree->GetEntries());
  int bad_entries = (et1->tree->GetEntries() != n) + (et2->tree->GetEntries() != n);
  const int bad_layout = et1->bad_layout + et2->bad_layout;

  at->AddFriend(et1->tree, "ET1");
  at->AddFriend(et2->tree, "ET2");
  at->SetBranchStatus("*", false);
  for (const char* b : {"RecEventHeader.*", "SimEventHeader.*", "VtxTracks.*"}) at->SetBranchStatus(b, true);

  AnalysisTree::EventHeader *rec = nullptr, *sim = nullptr;
  AnalysisTree::TrackDetector* vtx = nullptr;
  at->SetBranchAddress((axis_sts.branch + ".").c_str(), &rec);
  at->SetBranchAddress((axis_phi.branch + ".").c_str(), &sim);
  at->SetBranchAddress("VtxTracks.", &vtx);
  for (EtFile* et : {et1.get(), et2.get()}) {
    et->tree->SetBranchStatus("*", true);
    et->tree->SetBranchAddress(kTagBranch, &et->evtag);
  }

  const int nb_sts = static_cast<int>(axis_sts.edges.size()) - 1, nb_phi = static_cast<int>(axis_phi.edges.size()) - 1;
  TH2D h_sts("h_sts", "first.eventtag.root: N_{STS tracks} vs category;nSTS category (first);N_{STS tracks} (RecEventHeader.M)",
             nb_sts + 2, -0.5, nb_sts + 1.5, 100, axis_sts.edges.front(), axis_sts.edges.back());
  TH2D h_phi("h_phi", "second.eventtag.root: #Psi_{RP} vs category;phiRP category = (second % 10000) / 100;#Psi_{RP} (SimEventHeader.psi_RP) [rad]",
             nb_phi + 2, -0.5, nb_phi + 1.5, 120, axis_phi.edges.front(), axis_phi.edges.back());

  int bad_first_vs_second = 0;
  int spec_first_vs_second = 0;
  int spec_phi = 0;
  int bad_bin_sts = 0, bad_bin_phi = 0;
  int bad_roundtrip = 0;
  int bad_nvtx = 0;
  int under_over = 0;

  for (Long64_t i = 0; i < n; ++i) {
    at->GetEntry(i);
    const int M = rec->GetField<int>(id_M);
    const double psi = sim->GetField<float>(id_psi);
    if (M != static_cast<int>(vtx->GetNumberOfChannels())) ++bad_nvtx;

    const ULong64_t T1 = et1->evtag, T2 = et2->evtag;
    if (ParseTag(cfg1, FormatTag(cfg1, T1)) != T1 || ParseTag(cfg2, FormatTag(cfg2, T2)) != T2) ++bad_roundtrip;

    const int first_cat = BinOf(T1, cfg1.axes.size(), 0);
    const int sts_cat = BinOf(T2, cfg2.axes.size(), k_sts), phi_cat = BinOf(T2, cfg2.axes.size(), k_phi);
    if (first_cat != sts_cat) ++bad_first_vs_second;
    if (T1 != T2 % kAxisBase) ++spec_first_vs_second;
    if (static_cast<ULong64_t>(phi_cat) != (T2 % (kAxisBase * kAxisBase)) / kAxisBase) ++spec_phi;

    if (first_cat != axis_sts.Bin(M)) ++bad_bin_sts;
    if (phi_cat != axis_phi.Bin(psi)) ++bad_bin_phi;
    if (first_cat == 0 || first_cat == nb_sts + 1 || phi_cat == 0 || phi_cat == nb_phi + 1) ++under_over;

    h_sts.Fill(static_cast<double>(first_cat), M);
    h_phi.Fill(static_cast<double>(phi_cat), psi);
  }
  at->ResetBranchAddresses();
  et1->tree->ResetBranchAddresses();
  et2->tree->ResetBranchAddresses();

  gSystem->mkdir(out_dir.c_str(), true);
  SavePlot(h_sts, axis_sts, out_dir + "/nsts_vs_category");
  SavePlot(h_phi, axis_phi, out_dir + "/phirp_vs_category");

  const int failures = bad_entries + bad_first_vs_second + spec_first_vs_second + spec_phi + bad_bin_sts + bad_bin_phi +
                       bad_layout + bad_roundtrip + bad_nvtx;
  std::printf("\n================ EventTagger consistency validation (%lld events) ================\n", n);
  std::printf("tag layout: one ULong64_t evtag per event, 2 decimal digits per tag, first tag most significant\n");
  std::printf("  first = nSTS,  second = %s*100 + %s\n\n", cfg2.axes[0].name.c_str(), cfg2.axes[1].name.c_str());
  std::printf("checks (must be 0):\n");
  std::printf("  entry count AT/first/second differ                 : %d\n", bad_entries);
  std::printf("  first != second %% 100           (spec, step 5)     : %d\n", spec_first_vs_second);
  std::printf("  phiRP != second %% 1e4 / 1e2     (spec, step 7)     : %d\n", spec_phi);
  std::printf("  first != nSTS element of second (config order)     : %d\n", bad_first_vs_second);
  std::printf("  nSTS category != Bin(RecEventHeader.M)             : %d\n", bad_bin_sts);
  std::printf("  phiRP category != Bin(SimEventHeader.psi_RP)       : %d\n", bad_bin_phi);
  std::printf("  tag file is not exactly one tree with one evtag    : %d\n", bad_layout);
  std::printf("  ParseTag(FormatTag(evtag)) != evtag                : %d\n", bad_roundtrip);
  std::printf("  RecEventHeader.M != number of VtxTracks            : %d\n", bad_nvtx);
  std::printf("info:\n");
  std::printf("  events in an underflow/overflow category           : %d\n", under_over);
  std::printf("plots: %s/nsts_vs_category.{pdf,png}, %s/phirp_vs_category.{pdf,png}\n", out_dir.c_str(), out_dir.c_str());
  std::printf("%s\n", failures == 0 ? "VALIDATION PASSED" : "VALIDATION FAILED");
  return failures;
}
