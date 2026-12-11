#ifndef EVENTTAGGER_EVENTTAGDRAW_HPP
#define EVENTTAGGER_EVENTTAGDRAW_HPP

#include <memory>
#include <string>
#include <vector>

#include <TH1D.h>

#include "config/EventTagConfig.hpp"

constexpr int kVizFineBins = 200;
constexpr double kVizMargin = 0.1;

std::vector<std::unique_ptr<TH1D>> MakeVizHists(const Config& cfg);

long long FillVizHists(const std::string& path, const Config& cfg, std::vector<std::unique_ptr<TH1D>>& hists);

void DrawVizAxis(const TagAxis& axis, TH1D& h);

void DrawViz(const Config& cfg, std::vector<std::unique_ptr<TH1D>>& hists, const std::string& out_dir);

#endif
