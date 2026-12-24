#include "config/EventTagConfig.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>

#include <yaml-cpp/yaml.h>

std::string Show(double v) {
  std::ostringstream s;
  s << std::setprecision(15) << v;
  return s.str();
}

namespace {
[[noreturn]] void Fail(const std::string& where, const std::string& why) { throw std::runtime_error(where + ": " + why); }

void OnlyKeys(const YAML::Node& map, const std::string& where, std::initializer_list<std::string> allowed) {
  if (!map.IsMap()) Fail(where, "expected a map");
  for (const auto& kv : map)
    if (std::find(allowed.begin(), allowed.end(), kv.first.Scalar()) == allowed.end())
      Fail(where, "unknown key '" + kv.first.Scalar() + "'");
}

YAML::Node Need(const YAML::Node& map, const std::string& key, const std::string& where) {
  if (!map[key]) Fail(where, "needs '" + key + "'");
  return map[key];
}

template <class T>
T As(const YAML::Node& node, const std::string& where) {
  if (node.IsNull()) Fail(where, "no value");
  try {
    return node.as<T>();
  } catch (const YAML::Exception& e) {
    Fail(where, e.what());
  }
}

std::string Home(const std::string& path) {
  const char* home = std::getenv("HOME");
  return home && path.rfind("~/", 0) == 0 ? home + path.substr(1) : path;
}

void CheckBinCount(double n_bins, const std::string& where) {
  if (!(n_bins <= kMaxBin - 1))
    Fail(where, Show(n_bins) + " bins, at most " + std::to_string(kMaxBin - 1) + " fit in a 2-digit tag");
}

double DropRoundingNoise(double x, double scale) {
  const int digits = 14 - static_cast<int>(std::floor(std::log10(scale)));
  if (digits < 0 || digits > 22) return x;
  const double k = std::pow(10., digits);
  return std::round(x * k) / k;
}

std::vector<double> EvenEdges(double lo, double hi, long n, double step, double divisor) {
  const double scale = std::max(std::abs(lo), std::abs(hi));
  std::vector<double> edges;
  for (long i = 0; i < n; ++i) edges.push_back(DropRoundingNoise(lo + static_cast<double>(i) * step / divisor, scale));
  edges.push_back(hi);
  return edges;
}

std::vector<double> RangeEdges(const YAML::Node& tag, const std::string& where) {
  if (static_cast<bool>(tag["width"]) == static_cast<bool>(tag["n_bins"]))
    Fail(where, "'range' needs exactly one of 'width' and 'n_bins'");
  const auto r = As<std::vector<double>>(tag["range"], where + ".range");
  if (r.size() != 2 || !(r[0] < r[1])) Fail(where + ".range", "expected [lo, hi] with lo < hi");
  const double span = r[1] - r[0];

  if (tag["n_bins"]) {
    const double n = As<double>(tag["n_bins"], where + ".n_bins");
    if (!(n >= 1) || n != std::floor(n)) Fail(where + ".n_bins", "expected a whole number >= 1");
    CheckBinCount(n, where + ".n_bins");
    if (!std::isfinite(span)) Fail(where + ".range", "expected finite numbers");
    return EvenEdges(r[0], r[1], std::lround(n), span, n);
  }

  const double w = As<double>(tag["width"], where + ".width");
  if (!(w > 0)) Fail(where + ".width", "expected a number > 0");
  const double q = span / w;
  CheckBinCount(std::round(q), where + ".range");
  const long n = std::lround(q);
  if (std::abs(q - static_cast<double>(n)) > 1e-9 * q)
    Fail(where + ".width", Show(w) + " does not divide [" + Show(r[0]) + ", " + Show(r[1]) + "] evenly");
  return EvenEdges(r[0], r[1], n, w, 1.);
}

void CheckEdges(const std::vector<double>& e, const std::string& where) {
  if (e.size() < 2) Fail(where, "needs at least 2 edges");
  CheckBinCount(static_cast<double>(e.size() - 1), where);
  for (std::size_t i = 1; i < e.size(); ++i)
    if (!(e[i] > e[i - 1]))
      Fail(where, "edge " + std::to_string(i) + " (" + Show(e[i]) + ") is not above edge " + std::to_string(i - 1) +
                      " (" + Show(e[i - 1]) + ")");
}

TagAxis ReadAxis(const YAML::Node& tag, const std::string& where) {
  OnlyKeys(tag, where, {"name", "branch", "field", "edges", "range", "width", "n_bins", "norm"});
  TagAxis axis;
  axis.branch = As<std::string>(Need(tag, "branch", where), where + ".branch");
  axis.field = As<std::string>(Need(tag, "field", where), where + ".field");
  axis.name = tag["name"] ? As<std::string>(tag["name"], where + ".name") : axis.field;
  if (tag["norm"]) {
    axis.norm = As<double>(tag["norm"], where + ".norm");
    if (!std::isfinite(axis.norm) || !(axis.norm > 0)) Fail(where + ".norm", "expected a finite number > 0");
  }
  if (tag["edges"] && (tag["range"] || tag["width"] || tag["n_bins"]))
    Fail(where, "'edges' excludes 'range', 'width' and 'n_bins'");
  if (tag["edges"]) {
    axis.edges = As<std::vector<double>>(tag["edges"], where + ".edges");
    CheckEdges(axis.edges, where + ".edges");
  } else if (tag["range"]) {
    axis.edges = RangeEdges(tag, where);
    CheckEdges(axis.edges, where + ".range");
  } else {
    Fail(where, "needs 'edges', or 'range' with 'width' or 'n_bins'");
  }
  return axis;
}
}

Config ReadConfig(const std::string& path) {
  try {
    const YAML::Node root = YAML::LoadFile(path);
    OnlyKeys(root, "config", {"input", "output", "tags"});
    const YAML::Node in = Need(root, "input", "config");
    OnlyKeys(in, "input", {"tree", "filelist"});

    Config c;
    c.tree = As<std::string>(Need(in, "tree", "input"), "input.tree");
    if (c.tree.empty()) Fail("input.tree", "no value");
    if (in["filelist"]) c.filelist = Home(As<std::string>(in["filelist"], "input.filelist"));
    if (const YAML::Node out = root["output"]) {
      OnlyKeys(out, "output", {"dir"});
      if (out["dir"]) c.output_dir = Home(As<std::string>(out["dir"], "output.dir"));
    }

    const YAML::Node tags = Need(root, "tags", "config");
    if (!tags.IsSequence() || tags.size() == 0) Fail("tags", "expected a non-empty list");
    if (tags.size() > static_cast<std::size_t>(kMaxAxes))
      Fail("tags", "no more than " + std::to_string(kMaxAxes) + " tags are supported, got " + std::to_string(tags.size()));

    std::set<std::string> names;
    for (std::size_t i = 0; i < tags.size(); ++i) {
      const std::string where = "tags[" + std::to_string(i) + "]";
      c.axes.push_back(ReadAxis(tags[i], where));
      if (!names.insert(c.axes.back().name).second) Fail(where, "duplicate tag name '" + c.axes.back().name + "'");
    }
    return c;
  } catch (const std::exception& e) {
    throw std::runtime_error("config " + path + ": " + e.what());
  }
}
