#include "config/EventTagConfig.hpp"

#include <cmath>
#include <functional>
#include <iterator>
#include <set>
#include <stdexcept>

#include <yaml-cpp/yaml.h>

namespace {
template <class T>
T YamlGet(const YAML::Node& n, const char* key, T def) {
  return n && n[key] ? n[key].as<T>() : def;
}

const char* const kAxisKeys[] = {"name", "branch", "field", "edges", "range", "width"};
}

Config ReadConfig(const std::string& path) {
  try {
    const YAML::Node t = YAML::LoadFile(path);
    Config c;
    const YAML::Node in = t["input"], out = t["output"];
    c.tree = YamlGet<std::string>(in, "tree", "");
    c.filelist = YamlGet<std::string>(in, "filelist", "");
    c.output_dir = YamlGet<std::string>(out, "dir", "");

    const YAML::Node entries = t["tags"];
    if (!entries || !entries.IsSequence() || entries.size() == 0) throw std::runtime_error("no 'tags' list");
    if (entries.size() > static_cast<std::size_t>(kMaxAxes))
      throw std::runtime_error("no more than " + std::to_string(kMaxAxes) + " tags are supported");

    std::set<std::string> names;

    for (const auto& node : entries) {
      if (!node.IsMap()) throw std::runtime_error("every entry in 'tags' must be a map {name, branch, field, ...}");
      for (const auto& kv : node) {
        const std::string key = kv.first.as<std::string>();
        if (std::find(std::begin(kAxisKeys), std::end(kAxisKeys), key) == std::end(kAxisKeys))
          throw std::runtime_error("tag '" + YamlGet<std::string>(node, "name", YamlGet<std::string>(node, "field", "?")) +
                                   "': unknown key '" + key + "' (allowed: name, branch, field, edges, range, width)");
      }
      TagAxis axis;
      axis.branch = YamlGet<std::string>(node, "branch", "");
      axis.field = YamlGet<std::string>(node, "field", "");
      axis.name = YamlGet<std::string>(node, "name", axis.field);
      if (axis.branch.empty() || axis.field.empty()) throw std::runtime_error("every entry in 'tags' needs branch and field");

      if (node["edges"]) {
        axis.edges = node["edges"].as<std::vector<double>>();
      } else if (node["range"]) {
        const auto r = node["range"].as<std::vector<double>>();
        const double w = YamlGet<double>(node, "width", 0.);
        if (r.size() != 2 || w <= 0 || r[1] <= r[0])
          throw std::runtime_error("tag '" + axis.name + "' needs range: [lo, hi] with hi > lo and width > 0");
        const double q = (r[1] - r[0]) / w;
        if (std::abs(q - std::round(q)) > 1e-9 * q)
          throw std::runtime_error("tag '" + axis.name + "': width " + std::to_string(w) +
                                   " does not divide the range evenly");
        const int n = static_cast<int>(std::lround(q));
        for (int i = 0; i < n; ++i) axis.edges.push_back(r[0] + i * w);
        axis.edges.push_back(r[1]);
      }
      if (axis.edges.size() < 2 ||
          std::any_of(axis.edges.begin(), axis.edges.end(), [](double e) { return !std::isfinite(e); }) ||
          std::adjacent_find(axis.edges.begin(), axis.edges.end(), std::greater_equal<double>()) != axis.edges.end())
        throw std::runtime_error("tag '" + axis.name + "' needs sorted edges or range + width");
      if (static_cast<int>(axis.edges.size()) - 1 > kMaxBin - 1)
        throw std::runtime_error("tag '" + axis.name + "' has " + std::to_string(axis.edges.size() - 1) +
                                 " bins; at most " + std::to_string(kMaxBin - 1) + " fit in a 2-digit tag");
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
