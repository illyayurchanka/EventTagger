#include "config/EventTagConfig.hpp"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <iterator>
#include <set>
#include <sstream>
#include <stdexcept>

#include <yaml-cpp/yaml.h>

namespace {
using Keys = std::vector<std::string>;

const Keys kTopKeys{"input", "output", "tags"};
const Keys kInputKeys{"tree", "filelist"};
const Keys kOutputKeys{"dir"};
const Keys kAxisKeys{"name", "branch", "field", "edges", "range", "width"};

std::string Join(const Keys& keys) {
  std::string s;
  for (const auto& k : keys) s += (s.empty() ? "" : ", ") + k;
  return s;
}

std::string At(const YAML::Node& n) {
  const YAML::Mark m = n.Mark();
  return " (line " + std::to_string(m.line + 1) + ", column " + std::to_string(m.column + 1) + ")";
}

void CheckDuplicateKeys(const YAML::Node& n) {
  if (n.IsSequence())
    for (const auto& e : n) CheckDuplicateKeys(e);
  if (!n.IsMap()) return;
  std::set<std::string> seen;
  for (const auto& kv : n) {
    if (!seen.insert(kv.first.Scalar()).second)
      throw std::runtime_error("duplicate key '" + kv.first.Scalar() + "'" + At(kv.first));
    CheckDuplicateKeys(kv.second);
  }
}

void CheckKeys(const YAML::Node& map, const std::string& where, const Keys& allowed) {
  for (const auto& kv : map) {
    const std::string key = kv.first.Scalar();
    if (std::find(allowed.begin(), allowed.end(), key) == allowed.end())
      throw std::runtime_error(where + "unknown key '" + key + "' (allowed: " + Join(allowed) + ")");
  }
}

YAML::Node Section(const YAML::Node& top, const std::string& key, const Keys& allowed) {
  const YAML::Node n = top[key];
  if (!n) return YAML::Node(YAML::NodeType::Map);
  if (n.IsNull()) throw std::runtime_error(key + " has no value");
  if (!n.IsMap()) throw std::runtime_error(key + " must be a map {" + Join(allowed) + "}" + At(n));
  CheckKeys(n, key + ": ", allowed);
  return n;
}

std::string String(const YAML::Node& n, const std::string& what, bool allow_empty) {
  if (n.IsNull()) throw std::runtime_error(what + " has no value");
  if (!n.IsScalar()) throw std::runtime_error(what + ": expected a string" + At(n));
  if (!allow_empty && n.Scalar().empty()) throw std::runtime_error(what + " has no value");
  return n.Scalar();
}

double Number(const YAML::Node& n, const std::string& what) {
  if (n.IsNull()) throw std::runtime_error(what + " has no value");
  if (!n.IsScalar()) throw std::runtime_error(what + ": expected a number" + At(n));
  try {
    return n.as<double>();
  } catch (const YAML::Exception&) {
    throw std::runtime_error(what + ": '" + n.Scalar() + "' is not a number" + At(n));
  }
}

std::vector<double> Numbers(const YAML::Node& n, const std::string& what) {
  if (n.IsNull()) throw std::runtime_error(what + " has no value");
  if (!n.IsSequence()) throw std::runtime_error(what + ": expected a list of numbers" + At(n));
  std::vector<double> v;
  for (const auto& e : n) {
    if (!e.IsScalar() && !e.IsNull()) throw std::runtime_error(what + ": expected a list of numbers" + At(e));
    v.push_back(Number(e, what));
  }
  return v;
}

std::string ExpandHome(const std::string& path) {
  if (path.empty() || path[0] != '~' || (path.size() > 1 && path[1] != '/')) return path;
  const char* home = std::getenv("HOME");
  return home ? home + path.substr(1) : path;
}

std::string TagLabel(const YAML::Node& node) {
  for (const char* key : {"name", "field"})
    if (const YAML::Node v = node[key]; v && v.IsScalar() && !v.Scalar().empty()) return v.Scalar();
  return "?";
}

std::runtime_error TooManyBins(const std::string& name, double n_bins) {
  std::ostringstream n;
  n << std::fixed << std::setprecision(0) << n_bins;
  return std::runtime_error("tag '" + name + "' has " + n.str() + " bins; at most " + std::to_string(kMaxBin - 1) +
                            " fit in a 2-digit tag");
}

int Decimals(double v) {
  char buf[64];
  const std::string s(buf, std::to_chars(buf, buf + sizeof buf, v).ptr);
  const auto e = s.find('e');
  const int exponent = e == std::string::npos ? 0 : std::stoi(s.substr(e + 1));
  const std::string mantissa = s.substr(0, e);
  const auto dot = mantissa.find('.');
  const int fraction = dot == std::string::npos ? 0 : static_cast<int>(mantissa.size() - dot - 1);
  return std::max(0, fraction - exponent);
}

double RoundToDecimals(double x, int decimals) {
  if (decimals > 22) return x;
  const double scale = std::pow(10., decimals);
  const double scaled = std::round(x * scale);
  return std::abs(scaled) < 9007199254740992. ? scaled / scale : x;
}

std::vector<double> RangeEdges(const std::vector<double>& r, double w, const std::string& name) {
  if (r.size() != 2 || !std::isfinite(r[0]) || !std::isfinite(r[1]) || !std::isfinite(w) || !(w > 0) || !(r[1] > r[0]))
    throw std::runtime_error("tag '" + name + "' needs range: [lo, hi] with hi > lo and width > 0");
  const double q = (r[1] - r[0]) / w;
  if (!(q <= kMaxBin - 1 + 0.5)) throw TooManyBins(name, std::round(q));
  if (std::abs(q - std::round(q)) > 1e-9 * q)
    throw std::runtime_error("tag '" + name + "': width " + std::to_string(w) + " does not divide the range evenly");
  const int n = static_cast<int>(std::lround(q));
  const int decimals = std::max({Decimals(r[0]), Decimals(r[1]), Decimals(w)});
  std::vector<double> edges;
  for (int i = 0; i < n; ++i) edges.push_back(RoundToDecimals(r[0] + i * w, decimals));
  edges.push_back(r[1]);
  return edges;
}

TagAxis ReadAxis(const YAML::Node& node) {
  if (!node.IsMap()) throw std::runtime_error("every entry in 'tags' must be a map {name, branch, field, ...}");
  const std::string label = TagLabel(node);
  CheckKeys(node, "tag '" + label + "': ", kAxisKeys);
  const auto key = [&](const char* k) { return "tag '" + label + "': key '" + k + "'"; };

  TagAxis axis;
  if (!node["branch"] || !node["field"]) throw std::runtime_error("every entry in 'tags' needs branch and field");
  axis.branch = String(node["branch"], key("branch"), false);
  axis.field = String(node["field"], key("field"), false);
  axis.name = node["name"] ? String(node["name"], key("name"), false) : axis.field;

  if (const YAML::Node e = node["edges"]) {
    axis.edges = Numbers(e, key("edges"));
  } else if (const YAML::Node r = node["range"]) {
    const std::vector<double> range = Numbers(r, key("range"));
    const double w = node["width"] ? Number(node["width"], key("width")) : 0.;
    axis.edges = RangeEdges(range, w, axis.name);
  }
  if (axis.edges.size() < 2 ||
      std::any_of(axis.edges.begin(), axis.edges.end(), [](double e) { return !std::isfinite(e); }) ||
      std::adjacent_find(axis.edges.begin(), axis.edges.end(), std::greater_equal<double>()) != axis.edges.end())
    throw std::runtime_error("tag '" + axis.name + "' needs sorted edges or range + width");
  if (static_cast<int>(axis.edges.size()) - 1 > kMaxBin - 1)
    throw TooManyBins(axis.name, static_cast<double>(axis.edges.size() - 1));
  return axis;
}
}

Config ReadConfig(const std::string& path) {
  try {
    const YAML::Node t = YAML::LoadFile(path);
    CheckDuplicateKeys(t);
    if (!t.IsMap() || !t["tags"] || !t["tags"].IsSequence() || t["tags"].size() == 0)
      throw std::runtime_error("no 'tags' list");
    CheckKeys(t, "", kTopKeys);

    Config c;
    const YAML::Node in = Section(t, "input", kInputKeys);
    const YAML::Node out = Section(t, "output", kOutputKeys);
    if (!in["tree"]) throw std::runtime_error("input.tree is required");
    c.tree = String(in["tree"], "input.tree", false);
    if (in["filelist"]) c.filelist = ExpandHome(String(in["filelist"], "input.filelist", true));
    if (out["dir"]) c.output_dir = ExpandHome(String(out["dir"], "output.dir", true));

    const YAML::Node entries = t["tags"];
    if (entries.size() > static_cast<std::size_t>(kMaxAxes))
      throw std::runtime_error("no more than " + std::to_string(kMaxAxes) + " tags are supported");

    std::set<std::string> names;
    for (const auto& node : entries) {
      TagAxis axis = ReadAxis(node);
      if (!names.insert(axis.name).second) throw std::runtime_error("duplicate tag name '" + axis.name + "'");
      c.axes.push_back(std::move(axis));
    }
    return c;
  } catch (const YAML::Exception& e) {
    throw std::runtime_error("config " + path + ": " + e.what());
  } catch (const std::runtime_error& e) {
    throw std::runtime_error("config " + path + ": " + e.what());
  }
}
