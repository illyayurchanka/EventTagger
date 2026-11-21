// EventTagDraw.cpp — see EventTagDraw.hpp
#include "EventTagDraw.hpp"

#include <cmath>
#include <filesystem>
#include <map>
#include <stdexcept>

#include <TCanvas.h>
#include <TFile.h>
#include <TLatex.h>
#include <TLine.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "EventTagInput.hpp"

namespace fs = std::filesystem;
using AnalysisTree::Configuration;
using AnalysisTree::EventHeader;

std::vector<std::unique_ptr<TH1D>> MakeVizHists(const Config& cfg) {
  std::vector<std::unique_ptr<TH1D>> h;
  for (const auto& tag : cfg.tags) {
    const double lo = tag.edges.front(), hi = tag.edges.back(), m = kVizMargin * (hi - lo);
    const std::string title = tag.name + "  (" + tag.branch + "." + tag.field + ");" + tag.field + ";events";
    h.emplace_back(new TH1D(("h_" + tag.name).c_str(), title.c_str(), kVizFineBins, lo - m, hi + m));
    h.back()->SetDirectory(nullptr);
  }
  return h;
}

long long FillVizHists(const std::string& path, Config& cfg, std::vector<std::unique_ptr<TH1D>>& hists) {
  TFile in(path.c_str(), "READ");
  if (in.IsZombie()) throw std::runtime_error("cannot open " + path);
  auto* conf = in.Get<Configuration>("Configuration");
  if (!conf) throw std::runtime_error("no Configuration in " + path);
  TTree* tree = FindTree(in, cfg.tree);

  ResolveFields(cfg, *conf);
  std::map<std::string, EventHeader*> headers;
  AttachHeaders(*tree, cfg, headers);
  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    tree->GetEntry(i);
    for (std::size_t k = 0; k < cfg.tags.size(); ++k)
      hists[k]->Fill(ReadField(*headers[cfg.tags[k].branch], cfg.tags[k]));
  }
  tree->ResetBranchAddresses();
  return n;
}

void DrawVizTag(const Tag& tag, TH1D& h) {
  const double ymax = h.GetMaximum() > 0 ? h.GetMaximum() : 1.;
  h.SetMinimum(0.);
  h.SetMaximum(1.15 * ymax);// headroom for the tag numbers
  h.SetFillColor(kAzure - 9);
  h.SetLineColor(kAzure + 2);
  h.Draw("hist");

  const double ytop = 1.15 * ymax, ytext = 1.07 * ymax;
  for (double e : tag.edges) {
    auto* l = new TLine(e, 0., e, ytop);// owned by the pad
    l->SetLineColor(kRed + 1);
    l->SetLineStyle(2);
    l->Draw();
  }

  auto label = [&](double x, int bin) {
    auto* t = new TLatex(x, ytext, std::to_string(bin).c_str());
    t->SetTextAlign(22);
    t->SetTextSize(0.05);
    t->Draw();
  };
  const std::size_t n = tag.edges.size() - 1;// number of bins
  const double x_lo = h.GetXaxis()->GetXmin(), x_hi = h.GetXaxis()->GetXmax();
  label(0.5 * (x_lo + tag.edges.front()), 0);
  for (std::size_t b = 0; b < n; ++b) label(0.5 * (tag.edges[b] + tag.edges[b + 1]), int(b + 1));
  label(0.5 * (tag.edges.back() + x_hi), int(n + 1));
}

void DrawViz(const Config& cfg, std::vector<std::unique_ptr<TH1D>>& hists, const std::string& out_dir) {
  const int n = int(cfg.tags.size());
  const int cols = int(std::ceil(std::sqrt(double(n))));
  const int rows = (n + cols - 1) / cols;
  TCanvas c("evtag_viz", "EventTag binning", 600 * cols, 450 * rows);
  c.Divide(cols, rows);
  for (int k = 0; k < n; ++k) {
    c.cd(k + 1);
    DrawVizTag(cfg.tags[k], *hists[k]);
  }
  for (const char* ext : {".pdf", ".png"}) c.SaveAs((fs::path(out_dir) / ("evtag_viz" + std::string(ext))).c_str());
}
