// EventTagDraw.hpp — the plots behind EventTagViz (part of that app, not of libEventTag): the tag
// binning of a config drawn over the data.
//
// For every entry of tags: a fine histogram of the raw field values, a dashed line at every bin
// edge, and the tag number (bin index) written in each section: 1..N between the edges, 0
// (underflow) left and N+1 (overflow) right of them.
//   auto hists = MakeVizHists(cfg);
//   for (const auto& f : files) FillVizHists(f, cfg, hists);
//   DrawViz(cfg, hists, out_dir);        // one canvas -> out_dir/evtag_viz.pdf and .png
#ifndef EVENTTAGGER_EVENTTAGDRAW_HPP  // include guard, not #pragma once: ROOT macros may reach this file by two paths
#define EVENTTAGGER_EVENTTAGDRAW_HPP

#include <memory>
#include <string>
#include <vector>

#include <TH1D.h>

#include "EventTagConfig.hpp"

constexpr int kVizFineBins = 200;   // histogram bins across the whole axis
constexpr double kVizMargin = 0.1;  // under/overflow area on each side, fraction of the edge span

// one histogram per tag, x axis = [e_0 - margin, e_N + margin], not attached to any directory
std::vector<std::unique_ptr<TH1D>> MakeVizHists(const Config& cfg);

// fills the field values of one AnalysisTree file; returns the number of events read
long long FillVizHists(const std::string& path, Config& cfg, std::vector<std::unique_ptr<TH1D>>& hists);

// histogram + edge lines + tag numbers in the current pad
void DrawVizTag(const Tag& tag, TH1D& h);

// all tags on one canvas, saved as <out_dir>/evtag_viz.pdf and .png
void DrawViz(const Config& cfg, std::vector<std::unique_ptr<TH1D>>& hists, const std::string& out_dir);

#endif  // EVENTTAGGER_EVENTTAGDRAW_HPP
