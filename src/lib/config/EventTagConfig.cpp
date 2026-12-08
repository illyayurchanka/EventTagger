#include "config/EventTagConfig.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>

#include <yaml-cpp/yaml.h>

std::string Show(double v, bool fixed) {
  std::ostringstream s;
  s << (fixed ? std::fixed : std::defaultfloat) << std::setprecision(fixed ? 0 : 15) << v;
  return s.str();
}

namespace {
using Keys = std::vector<std::string>;

struct Field {
  YAML::Node node;
  std::string path;

  [[noreturn]] void Fail(const std::string& why) const {
    const YAML::Mark m = node.IsDefined() ? node.Mark() : YAML::Mark::null_mark();
    const std::string at = m.is_null() ? "" : " (line " + std::to_string(m.line + 1) + ", column " + std::to_string(m.column + 1) + ")";
    throw std::runtime_error((path.empty() ? "" : path + ": ") + why + at);
  }

  Field Get(const std::string& key) const { return {node[key], path.empty() ? key : path + "." + key}; }

  Field Need(const std::string& key) const {
    Field f = Get(key);
    if (!f.node) Fail("needs '" + key + "'");
    return f;
  }

  const YAML::Node& Value(bool (YAML::Node::*is)() const, const std::string& expected) const {
    if (node.IsNull() || (node.IsScalar() && node.Scalar().empty())) Fail("no value");
    if (!(node.*is)()) Fail("expected " + expected);
    return node;
  }

  const Field& Map(const Keys& allowed) const {
    std::string list;
    for (const auto& k : allowed) list += (list.empty() ? "" : ", ") + k;
    std::set<std::string> seen;
    for (const auto& kv : Value(&YAML::Node::IsMap, "a map {" + list + "}")) {
      const std::string key = kv.first.Scalar();
      if (std::find(allowed.begin(), allowed.end(), key) == allowed.end())
        Field{kv.first, path}.Fail("unknown key '" + key + "' (allowed: " + list + ")");
      if (!seen.insert(key).second) Field{kv.first, path}.Fail("duplicate key '" + key + "'");
    }
    return *this;
  }

  std::vector<Field> List(const std::string& expected = "a list") const {
    std::vector<Field> items;
    for (const auto& item : Value(&YAML::Node::IsSequence, expected))
      items.push_back({item, path + "[" + std::to_string(items.size()) + "]"});
    return items;
  }

  std::string Text() const { return Value(&YAML::Node::IsScalar, "text").Scalar(); }

  double Number() const {
    try {
      return Value(&YAML::Node::IsScalar, "a number").as<double>();
    } catch (const YAML::Exception&) {
      Fail("'" + node.Scalar() + "' is not a number");
    }
  }

  std::vector<double> Numbers() const {
    std::vector<double> v;
    for (const Field& item : List("a list of numbers")) v.push_back(item.Number());
    return v;
  }
};

Field Section(const Field& root, const std::string& key, const Keys& allowed) {
  const Field f = root.Get(key);
  return f.node ? f.Map(allowed) : Field{YAML::Node(YAML::NodeType::Map), key};
}

std::string Home(const std::string& path) {
  const char* home = std::getenv("HOME");
  if (!home || path.empty() || path[0] != '~' || (path.size() > 1 && path[1] != '/')) return path;
  return home + path.substr(1);
}

[[noreturn]] void TooManyBins(const Field& at, double n_bins) {
  at.Fail(Show(n_bins, true) + " bins, at most " + std::to_string(kMaxBin - 1) + " fit in a 2-digit tag");
}

double DropRoundingNoise(double x, double scale) {
  const int digits = 14 - static_cast<int>(std::floor(std::log10(scale)));
  if (digits < 0 || digits > 22) return x;
  const double k = std::pow(10., digits);
  return std::round(x * k) / k;
}

std::vector<double> RangeEdges(const Field& tag) {
  const Field range = tag.Need("range"), width = tag.Need("width");
  const std::vector<double> r = range.Numbers();
  const double w = width.Number();
  if (r.size() != 2 || !std::isfinite(r[0]) || !std::isfinite(r[1]) || !(r[0] < r[1]))
    range.Fail("expected [lo, hi] with finite lo < hi");
  if (!std::isfinite(w) || !(w > 0)) width.Fail("expected a finite number > 0");
  const double q = (r[1] - r[0]) / w;
  if (!(q <= kMaxBin - 0.5)) TooManyBins(range, std::round(q));
  const long n = std::lround(q);
  if (std::abs(q - static_cast<double>(n)) > 1e-9 * q)
    width.Fail(Show(w) + " does not divide [" + Show(r[0]) + ", " + Show(r[1]) + "] evenly");
  std::vector<double> edges;
  for (long i = 0; i < n; ++i)
    edges.push_back(DropRoundingNoise(r[0] + static_cast<double>(i) * w, std::max(std::abs(r[0]), std::abs(r[1]))));
  edges.push_back(r[1]);
  return edges;
}

void CheckEdges(const Field& at, const std::vector<double>& e) {
  if (e.size() < 2) at.Fail("needs at least 2 edges");
  for (std::size_t i = 0; i < e.size(); ++i) {
    const std::string edge = "edge " + std::to_string(i) + " (" + Show(e[i]) + ")";
    if (!std::isfinite(e[i])) at.Fail(edge + " is not finite");
    if (i > 0 && !(e[i] > e[i - 1]))
      at.Fail(edge + " is not above edge " + std::to_string(i - 1) + " (" + Show(e[i - 1]) + ")");
  }
  if (static_cast<int>(e.size()) - 1 > kMaxBin - 1) TooManyBins(at, static_cast<double>(e.size() - 1));
}

TagAxis ReadAxis(const Field& entry) {
  std::string label;
  for (const char* key : {"field", "name"})
    if (entry.node.IsMap() && entry.node[key] && entry.node[key].IsScalar() && !entry.node[key].Scalar().empty())
      label = "tag '" + entry.node[key].Scalar() + "'";
  const Field tag{entry.node, label.empty() ? entry.path : label};
  tag.Map({"name", "branch", "field", "edges", "range", "width"});

  TagAxis axis;
  axis.branch = tag.Need("branch").Text();
  axis.field = tag.Need("field").Text();
  const Field name = tag.Get("name"), edges = tag.Get("edges"), range = tag.Get("range"), width = tag.Get("width");
  axis.name = name.node ? name.Text() : axis.field;
  if (edges.node) {
    if (range.node || width.node) tag.Fail("needs 'edges' or 'range' and 'width', not both");
    axis.edges = edges.Numbers();
    CheckEdges(edges, axis.edges);
  } else if (range.node) {
    axis.edges = RangeEdges(tag);
    CheckEdges(range, axis.edges);
  } else {
    tag.Fail("needs 'edges', or 'range' and 'width'");
  }
  return axis;
}
}

Config ReadConfig(const std::string& path) {
  try {
    const Field root{YAML::LoadFile(path), ""};
    root.Map({"input", "output", "tags"});
    const Field in = Section(root, "input", {"tree", "filelist"});
    const Field out = Section(root, "output", {"dir"});

    Config c;
    c.tree = in.Need("tree").Text();
    if (in.Get("filelist").node) c.filelist = Home(in.Get("filelist").Text());
    if (out.Get("dir").node) c.output_dir = Home(out.Get("dir").Text());

    const Field tags = root.Need("tags");
    const std::vector<Field> entries = tags.List();
    if (entries.empty()) tags.Fail("needs at least one tag");
    if (entries.size() > static_cast<std::size_t>(kMaxAxes))
      tags.Fail("no more than " + std::to_string(kMaxAxes) + " tags are supported, got " + std::to_string(entries.size()));

    std::set<std::string> names;
    for (const Field& entry : entries) {
      c.axes.push_back(ReadAxis(entry));
      if (!names.insert(c.axes.back().name).second) entry.Fail("duplicate tag name '" + c.axes.back().name + "'");
    }
    return c;
  } catch (const std::exception& e) {
    throw std::runtime_error("config " + path + ": " + e.what());
  }
}
