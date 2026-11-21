/**
 * validate_evtag.C — consistency check of two EventTagEncoder outputs against the AnalysisTree input.
 *
 *   root -l -b -q 'validation/validate_evtag.C("at.root", "first.eventtag.root", "second.eventtag.root",
 *                                             "validation/first.yaml", "validation/second.yaml", "out")'
 *
 * first  = config with one tag   {nSTS}           (20 bins [0, 500])
 * second = config with two tags  {phiRP, nSTS}    (phiRP 30 bins [0, 2pi], nSTS as in first)
 *
 * The ET (EventTag) trees are added as friends of the AT (AnalysisTree) tree, so entry i of
 * the AT tree and entry i of each ET tree are read together.
 *
 * Integer form of a tag: the tag text from FormatTag read as a decimal number. FormatTag writes
 * two digits per element in config order, FIRST ELEMENT MOST SIGNIFICANT; element k of n is
 *   (T / 100^(n-1-k)) % 100.
 * second.yaml lists phiRP first and nSTS last:  {phiRP=4, nSTS=7} -> "0407" -> 407, so the
 * spec's formulas hold:  nSTS = T2 % 100,  phiRP = T2 % 1e4 / 1e2.
 * Both the spec formulas and the generic, config-driven extraction are checked.
 *
 * Writes <out>/nsts_vs_category.{pdf,png} and <out>/phirp_vs_category.{pdf,png}.
 * Prints "VALIDATION PASSED" when every check is 0, "VALIDATION FAILED" otherwise.
 */

#include "EventTagCommon.hpp"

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
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

R__LOAD_LIBRARY(libAnalysisTreeBase)

namespace {

// element k (0 = first in config) of an n-element tag in integer form
long long TagElement(long long t, int k, int n) {
  long long div = 1;
  for (int i = 0; i < n - 1 - k; ++i) div *= 100;
  return (t / div) % 100;
}

struct EtFile {
  std::unique_ptr<TFile> file;
  TTree* tree{nullptr};
  std::vector<int>* evtag{nullptr};
  AnalysisTree::EventHeader* header{nullptr};
  std::vector<int> header_ids;// field id of evtag_<name> in EventTag, config order
};

EtFile OpenEt(const std::string& path, const Config& cfg) {
  EtFile et;
  et.file.reset(TFile::Open(path.c_str(), "READ"));
  if (!et.file || et.file->IsZombie()) throw std::runtime_error("cannot open " + path);
  et.tree = et.file->Get<TTree>(cfg.tree.c_str());
  auto* conf = et.file->Get<AnalysisTree::Configuration>("Configuration");
  if (!et.tree || !conf) throw std::runtime_error(path + ": no tree '" + cfg.tree + "' or no Configuration");
  const auto& bc = conf->GetBranchConfig("EventTag");
  for (const auto& tag : cfg.tags) et.header_ids.push_back(bc.GetFieldId("evtag_" + tag.name));
  return et;
}

// single-hue sequential palette, light -> dark blue (magnitude = event count)
void SetBluePalette() {
  const int n = 3;
  double stops[n] = {0., 0.5, 1.};
  double r[n] = {0.87, 0.42, 0.03}, g[n] = {0.92, 0.62, 0.19}, b[n] = {0.97, 0.84, 0.42};
  TColor::CreateGradientColorTable(n, stops, r, g, b, 99);
  gStyle->SetNumberContours(99);
}

// histogram of raw value (y) vs category (x), with a dashed line through the bin centres
void SavePlot(TH2D& h, const Tag& tag, const std::string& out_base) {
  TCanvas c("c", "", 800, 600);
  c.SetRightMargin(0.14);
  c.SetLeftMargin(0.12);
  c.SetGridx(false);
  c.SetGridy(false);
  h.SetStats(false);
  h.SetMinimum(0.5);// empty cells stay white
  h.Draw("COLZ");

  const int nbins = int(tag.edges.size()) - 1;
  TGraph centres;
  for (int i = 1; i <= nbins; ++i) centres.AddPoint(i, 0.5 * (tag.edges[i - 1] + tag.edges[i]));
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

}  // namespace

int validate_evtag(const std::string& at_path, const std::string& first_path, const std::string& second_path,
                   const std::string& first_cfg_path, const std::string& second_cfg_path, const std::string& out_dir) {
  gStyle->SetOptTitle(true);
  SetBluePalette();
  const Config cfg1 = ReadConfig(first_cfg_path), cfg2 = ReadConfig(second_cfg_path);
  // position of each tag inside second, from the config (not assumed)
  const int k_sts = cfg2.tags.size() == 2 && cfg2.tags[1].name == cfg1.tags[0].name ? 1 : 0;
  const int k_phi = 1 - k_sts;
  if (cfg1.tags.size() != 1 || cfg2.tags.size() != 2 || cfg2.tags[k_sts].name != cfg1.tags[0].name ||
      cfg2.tags[k_sts].edges != cfg1.tags[0].edges)
    throw std::runtime_error("expected first = {nSTS}, second = {phiRP, nSTS (same binning as first)}");
  const Tag& tag_sts = cfg2.tags[k_sts];
  const Tag& tag_phi = cfg2.tags[k_phi];
  std::printf("second.eventtag.root tag order: %s (element 0, most significant), %s (element 1)\n",
              cfg2.tags[0].name.c_str(), cfg2.tags[1].name.c_str());

  // ---- AT input
  std::unique_ptr<TFile> at_file(TFile::Open(at_path.c_str(), "READ"));
  if (!at_file || at_file->IsZombie()) throw std::runtime_error("cannot open " + at_path);
  auto* at = at_file->Get<TTree>(cfg1.tree.c_str());
  auto* at_conf = at_file->Get<AnalysisTree::Configuration>("Configuration");
  if (!at || !at_conf) throw std::runtime_error(at_path + ": no tree or Configuration");
  const int id_M = at_conf->GetBranchConfig(tag_sts.branch).GetFieldId(tag_sts.field);
  const int id_psi = at_conf->GetBranchConfig(tag_phi.branch).GetFieldId(tag_phi.field);

  // ---- ET outputs, as friends of AT
  EtFile et1 = OpenEt(first_path, cfg1), et2 = OpenEt(second_path, cfg2);
  const Long64_t n = at->GetEntries();
  std::printf("entries: AT %lld, first %lld, second %lld\n", n, et1.tree->GetEntries(), et2.tree->GetEntries());
  int bad_entries = (et1.tree->GetEntries() != n) + (et2.tree->GetEntries() != n);

  at->AddFriend(et1.tree, "ET1");
  at->AddFriend(et2.tree, "ET2");
  at->SetBranchStatus("*", false);// only the branches we need (the AT file is ~250 MB unpacked)
  for (const char* b : {"RecEventHeader.*", "SimEventHeader.*", "VtxTracks.*"}) at->SetBranchStatus(b, true);
  et1.tree->SetBranchStatus("*", true);
  et2.tree->SetBranchStatus("*", true);

  AnalysisTree::EventHeader *rec = nullptr, *sim = nullptr;
  AnalysisTree::TrackDetector* vtx = nullptr;
  at->SetBranchAddress((tag_sts.branch + ".").c_str(), &rec);
  at->SetBranchAddress((tag_phi.branch + ".").c_str(), &sim);
  at->SetBranchAddress("VtxTracks.", &vtx);
  for (EtFile* et : {&et1, &et2}) {// read through the friend: at->GetEntry(i) loads entry i of both ET trees
    et->tree->SetBranchAddress("evtag", &et->evtag);
    et->tree->SetBranchAddress("EventTag.", &et->header);
  }

  const int nb_sts = int(tag_sts.edges.size()) - 1, nb_phi = int(tag_phi.edges.size()) - 1;
  TH2D h_sts("h_sts", "first.eventtag.root: N_{STS tracks} vs category;nSTS category (first);N_{STS tracks} (RecEventHeader.M)",
             nb_sts + 2, -0.5, nb_sts + 1.5, 100, tag_sts.edges.front(), tag_sts.edges.back());
  TH2D h_phi("h_phi", "second.eventtag.root: #Psi_{RP} vs category;phiRP category = (second % 10000) / 100;#Psi_{RP} (SimEventHeader.psi_RP) [rad]",
             nb_phi + 2, -0.5, nb_phi + 1.5, 120, tag_phi.edges.front(), tag_phi.edges.back());

  int bad_first_vs_second = 0;    // first nSTS  != second nSTS element   (generic extraction from the config order)
  int spec_first_vs_second = 0;   // first       != T2 % 100              (spec formula)
  int spec_phi = 0;               // phiRP element != T2 % 1e4 / 1e2      (spec formula)
  int bad_bin_sts = 0, bad_bin_phi = 0;// category != Tag::Bin(raw value from AT)
  int bad_header = 0;             // EventTag. field != evtag vector element
  int bad_roundtrip = 0;          // ParseTag(FormatTag(v)) != v, or integer form != element by element
  int bad_nvtx = 0;               // RecEventHeader.M != number of VtxTracks
  int under_over = 0;             // events in underflow/overflow (allowed, just reported)

  for (Long64_t i = 0; i < n; ++i) {
    at->GetEntry(i);
    const int M = rec->GetField<int>(id_M);
    const double psi = sim->GetField<float>(id_psi);
    if (M != int(vtx->GetNumberOfChannels())) ++bad_nvtx;

    const std::vector<int>& v1 = *et1.evtag;
    const std::vector<int>& v2 = *et2.evtag;
    if (v1.size() != 1 || v2.size() != 2) throw std::runtime_error("entry " + std::to_string(i) + ": wrong evtag size");
    for (std::size_t k = 0; k < v1.size(); ++k) bad_header += et1.header->GetField<int>(et1.header_ids[k]) != v1[k];
    for (std::size_t k = 0; k < v2.size(); ++k) bad_header += et2.header->GetField<int>(et2.header_ids[k]) != v2[k];

    // integer form of the tags, from the text format written by FormatTag ("0704" -> 704)
    const std::string s1 = FormatTag(v1), s2 = FormatTag(v2);
    const long long T1 = std::stoll(s1), T2 = std::stoll(s2);
    if (ParseTag(s1) != v1 || ParseTag(s2) != v2) ++bad_roundtrip;
    if (TagElement(T2, 0, 2) != v2[0] || TagElement(T2, 1, 2) != v2[1]) ++bad_roundtrip;

    // step 5 of the spec: first == second % 100; step 7: phiRP = second % 1e4 / 1e2
    const long long sts_cat = TagElement(T2, k_sts, 2), phi_cat = TagElement(T2, k_phi, 2);
    if (T1 != sts_cat) ++bad_first_vs_second;
    if (T1 != T2 % 100) ++spec_first_vs_second;
    if (phi_cat != (T2 % 10000) / 100) ++spec_phi;

    // independent recomputation of the bin from the AT value
    if (T1 != tag_sts.Bin(M)) ++bad_bin_sts;
    if (phi_cat != tag_phi.Bin(psi)) ++bad_bin_phi;
    if (T1 == 0 || T1 == nb_sts + 1 || phi_cat == 0 || phi_cat == nb_phi + 1) ++under_over;

    h_sts.Fill(double(T1), M);
    h_phi.Fill(double(phi_cat), psi);
  }
  at->ResetBranchAddresses();
  et1.tree->ResetBranchAddresses();
  et2.tree->ResetBranchAddresses();

  gSystem->mkdir(out_dir.c_str(), true);
  SavePlot(h_sts, tag_sts, out_dir + "/nsts_vs_category");
  SavePlot(h_phi, tag_phi, out_dir + "/phirp_vs_category");

  const int failures = bad_entries + bad_first_vs_second + spec_first_vs_second + spec_phi + bad_bin_sts + bad_bin_phi +
                       bad_header + bad_roundtrip + bad_nvtx;
  std::printf("\n================ EventTagger consistency validation (%lld events) ================\n", n);
  std::printf("tag layout: 2 digits per element, first config element most significant (FormatTag)\n");
  std::printf("  first = nSTS,  second = %s*100 + %s\n\n", cfg2.tags[0].name.c_str(), cfg2.tags[1].name.c_str());
  std::printf("checks (must be 0):\n");
  std::printf("  entry count AT/first/second differ                 : %d\n", bad_entries);
  std::printf("  first != second %% 100           (spec, step 5)     : %d\n", spec_first_vs_second);
  std::printf("  phiRP != second %% 1e4 / 1e2     (spec, step 7)     : %d\n", spec_phi);
  std::printf("  first != nSTS element of second (config order)     : %d\n", bad_first_vs_second);
  std::printf("  nSTS category != Bin(RecEventHeader.M)             : %d\n", bad_bin_sts);
  std::printf("  phiRP category != Bin(SimEventHeader.psi_RP)       : %d\n", bad_bin_phi);
  std::printf("  EventTag.evtag_<name> != evtag vector element      : %d\n", bad_header);
  std::printf("  FormatTag/ParseTag/integer round trip              : %d\n", bad_roundtrip);
  std::printf("  RecEventHeader.M != number of VtxTracks            : %d\n", bad_nvtx);
  std::printf("info:\n");
  std::printf("  events in an underflow/overflow category           : %d\n", under_over);
  std::printf("plots: %s/nsts_vs_category.{pdf,png}, %s/phirp_vs_category.{pdf,png}\n", out_dir.c_str(), out_dir.c_str());
  std::printf("%s\n", failures == 0 ? "VALIDATION PASSED" : "VALIDATION FAILED");
  return failures;
}
