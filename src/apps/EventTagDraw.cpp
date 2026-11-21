#include "EventTagDraw.hpp"

#include <cmath>
#include <filesystem>
#include <stdexcept>

#include <TCanvas.h>
#include <TFile.h>
#include <TLatex.h>
#include <TLine.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>

#include "input/EventTagInput.hpp"

namespace fs = std::filesystem;
using AnalysisTree::Configuration;

std::vector<std::unique_ptr<TH1D>> MakeVizHists(const Config& cfg) {
  std::vector<std::unique_ptr<TH1D>> h;
  for (const auto& axis : cfg.axes) {
    const double lo = axis.edges.front(), hi = axis.edges.back(), m = kVizMargin * (hi - lo);
    const std::string title = axis.name + "  (" + axis.branch + "." + axis.field + ");" + axis.field + ";events";
    h.emplace_back(new TH1D(("h_" + axis.name).c_str(), title.c_str(), kVizFineBins, lo - m, hi + m));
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
  const TreeHeaders headers(*tree, cfg);
  const AxisHeaders& h = headers.ByAxis();
  const Long64_t n = tree->GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    tree->GetEntry(i);
    for (std::size_t k = 0; k < cfg.axes.size(); ++k) hists[k]->Fill(ReadField(*h[k], cfg.axes[k]));
  }
  return n;
}

void DrawVizAxis(const TagAxis& axis, TH1D& h) {
  const double ymax = h.GetMaximum() > 0 ? h.GetMaximum() : 1.;
  h.SetMinimum(0.);
  h.SetMaximum(1.15 * ymax);
  h.SetFillColor(kAzure - 9);
  h.SetLineColor(kAzure + 2);
  h.Draw("hist");

  const double ytop = 1.15 * ymax, ytext = 1.07 * ymax;
  for (double e : axis.edges) {
    auto* l = new TLine(e, 0., e, ytop);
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
  const std::size_t n = axis.edges.size() - 1;
  const double x_lo = h.GetXaxis()->GetXmin(), x_hi = h.GetXaxis()->GetXmax();
  label(0.5 * (x_lo + axis.edges.front()), 0);
  for (std::size_t b = 0; b < n; ++b) label(0.5 * (axis.edges[b] + axis.edges[b + 1]), static_cast<int>(b + 1));
  label(0.5 * (axis.edges.back() + x_hi), static_cast<int>(n + 1));
}

void DrawViz(const Config& cfg, std::vector<std::unique_ptr<TH1D>>& hists, const std::string& out_dir) {
  const int n = static_cast<int>(cfg.axes.size());
  const int cols = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n))));
  const int rows = (n + cols - 1) / cols;
  TCanvas c("evtag_viz", "EventTag binning", 600 * cols, 450 * rows);
  c.Divide(cols, rows);
  for (int k = 0; k < n; ++k) {
    c.cd(k + 1);
    DrawVizAxis(cfg.axes[k], *hists[k]);
  }
  for (const char* ext : {".pdf", ".png"}) c.SaveAs((fs::path(out_dir) / ("evtag_viz" + std::string(ext))).c_str());
}
