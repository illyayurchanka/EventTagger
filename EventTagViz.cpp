// EventTagViz — draws the tag binning of a config over the data.
//
// For every [[tag]] in the TOML config: one pad with a fine histogram of the raw field values
// from the input files, a dashed line at every bin edge, and the tag number (bin index) written
// in each section: 1..N between the edges, 0 (underflow) left and N+1 (overflow) right of them.
// All pads sit on one TCanvas, saved as <output_dir>/evtag_viz.pdf and .png.
//
// Usage: EventTagViz -i config.toml [-f files.txt] [-o output_dir]
// -f / -o override [input] filelist / [output] dir from the config (same as EventTagEncoder).

#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <TCanvas.h>
#include <TFile.h>
#include <TH1D.h>
#include <TLatex.h>
#include <TLine.h>
#include <TROOT.h>
#include <TStyle.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "EventTagCommon.hpp"

namespace fs = std::filesystem;
using AnalysisTree::Configuration;
using AnalysisTree::EventHeader;

static constexpr int kFineBins = 200;     // histogram bins across the whole axis
static constexpr double kMargin = 0.1;    // under/overflow area on each side, fraction of the edge span

// one histogram per tag, x axis = [e_0 - margin, e_N + margin]
static std::vector<std::unique_ptr<TH1D>> MakeHists(const Config& cfg) {
  std::vector<std::unique_ptr<TH1D>> h;
  for (const auto& tag : cfg.tags) {
    const double lo = tag.edges.front(), hi = tag.edges.back(), m = kMargin * (hi - lo);
    const std::string title = tag.name + "  (" + tag.branch + "." + tag.field + ");" + tag.field + ";events";
    h.emplace_back(new TH1D(("h_" + tag.name).c_str(), title.c_str(), kFineBins, lo - m, hi + m));
    h.back()->SetDirectory(nullptr);
  }
  return h;
}

static void FillFile(const std::string& path, Config& cfg, std::vector<std::unique_ptr<TH1D>>& hists) {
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
  std::cout << "  " << n << " events\n";
}

// histogram + edge lines + tag numbers in the current pad
static void DrawTag(const Tag& tag, TH1D& h) {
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

static void Draw(const Config& cfg, std::vector<std::unique_ptr<TH1D>>& hists, const fs::path& out_dir) {
  const int n = int(cfg.tags.size());
  const int cols = int(std::ceil(std::sqrt(double(n))));
  const int rows = (n + cols - 1) / cols;
  TCanvas c("evtag_viz", "EventTag binning", 600 * cols, 450 * rows);
  c.Divide(cols, rows);
  for (int k = 0; k < n; ++k) {
    c.cd(k + 1);
    DrawTag(cfg.tags[k], *hists[k]);
  }
  for (const char* ext : {".pdf", ".png"}) c.SaveAs((out_dir / ("evtag_viz" + std::string(ext))).c_str());
}

// ---------------------------------------------------------------- main

#ifndef EVENTTAGGER_NO_MAIN
int main(int argc, char** argv) {
  std::string cfg_path, list_path, out_dir;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto next = [&]() -> std::string {
      if (i + 1 >= argc) throw std::runtime_error("missing value for " + a);
      return argv[++i];
    };
    try {
      if (a == "-i") cfg_path = next();
      else if (a == "-f") list_path = next();
      else if (a == "-o") out_dir = next();
      else throw std::runtime_error("unknown option " + a);
    } catch (const std::exception& e) {
      std::cerr << e.what() << "\n";
      return 1;
    }
  }
  const std::string usage = std::string("Usage: ") + argv[0] + " -i config.toml [-f files.txt] [-o output_dir]\n"
                            "  -f / -o override [input] filelist / [output] dir in the config\n";
  if (cfg_path.empty()) {
    std::cerr << usage;
    return 1;
  }

  try {
    Config cfg = ReadConfig(cfg_path);
    if (list_path.empty()) list_path = cfg.filelist;// flag wins over config
    if (out_dir.empty()) out_dir = cfg.output_dir;
    if (list_path.empty()) {
      std::cerr << "EventTagViz: no file list (-f or [input] filelist in config)\n" << usage;
      return 1;
    }
    if (out_dir.empty()) {
      std::cerr << "EventTagViz: no output dir (-o or [output] dir in config)\n" << usage;
      return 1;
    }

    gROOT->SetBatch(true);
    gStyle->SetOptStat(0);
    const auto files = ReadFileList(list_path);
    fs::create_directories(out_dir);

    auto hists = MakeHists(cfg);
    for (const auto& f : files) {
      std::cout << "Reading " << f << "\n";
      FillFile(f, cfg, hists);
    }
    Draw(cfg, hists, out_dir);
  } catch (const std::exception& e) {
    std::cerr << "EventTagViz: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
#endif// EVENTTAGGER_NO_MAIN
