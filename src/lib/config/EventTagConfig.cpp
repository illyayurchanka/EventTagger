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

const char* const kTagKeys[] = {"name", "branch", "field", "edges", "range", "width"};
}

Config ReadConfig(const std::string& path) {
  try {
    const YAML::Node t = YAML::LoadFile(path);
    Config c;
    const YAML::Node in = t["input"], out = t["output"];
    c.tree = YamlGet<std::string>(in, "tree", "");
    c.filelist = YamlGet<std::string>(in, "filelist", "");
    c.output_dir = YamlGet<std::string>(out, "dir", "");

    const YAML::Node tags = t["tags"];
    if (!tags || !tags.IsSequence() || tags.size() == 0) throw std::runtime_error("no 'tags' list");
    if (tags.size() > std::size_t(kMaxTags))
      throw std::runtime_error("no more than " + std::to_string(kMaxTags) + " tags are supported");

    std::set<std::string> names;

    for (const auto& tb : tags) {
      if (!tb.IsMap()) throw std::runtime_error("every entry in 'tags' must be a map {name, branch, field, ...}");
      for (const auto& kv : tb) {
        const std::string key = kv.first.as<std::string>();
        if (std::find(std::begin(kTagKeys), std::end(kTagKeys), key) == std::end(kTagKeys))
          throw std::runtime_error("tag '" + YamlGet<std::string>(tb, "name", YamlGet<std::string>(tb, "field", "?")) +
                                   "': unknown key '" + key + "' (allowed: name, branch, field, edges, range, width)");
      }
      Tag tag;
      tag.branch = YamlGet<std::string>(tb, "branch", "");
      tag.field = YamlGet<std::string>(tb, "field", "");
      tag.name = YamlGet<std::string>(tb, "name", tag.field);
      if (tag.branch.empty() || tag.field.empty()) throw std::runtime_error("every entry in 'tags' needs branch and field");

      if (tb["edges"]) {
        tag.edges = tb["edges"].as<std::vector<double>>();
      } else if (tb["range"]) {
        const auto r = tb["range"].as<std::vector<double>>();
        const double w = YamlGet<double>(tb, "width", 0.);
        if (r.size() != 2 || w <= 0 || r[1] <= r[0])
          throw std::runtime_error("tag '" + tag.name + "' needs range: [lo, hi] with hi > lo and width > 0");
        const double q = (r[1] - r[0]) / w;
        if (std::abs(q - std::round(q)) > 1e-9 * q)
          throw std::runtime_error("tag '" + tag.name + "': width " + std::to_string(w) +
                                   " does not divide the range evenly");
        const int n = int(std::lround(q));
        for (int i = 0; i <= n; ++i) tag.edges.push_back(r[0] + i * w);
      }
      if (tag.edges.size() < 2 ||
          std::any_of(tag.edges.begin(), tag.edges.end(), [](double e) { return !std::isfinite(e); }) ||
          std::adjacent_find(tag.edges.begin(), tag.edges.end(), std::greater_equal<double>()) != tag.edges.end())
        throw std::runtime_error("tag '" + tag.name + "' needs sorted edges or range + width");
      if (int(tag.edges.size()) - 1 > kMaxTagBin - 1)
        throw std::runtime_error("tag '" + tag.name + "' has " + std::to_string(tag.edges.size() - 1) +
                                 " bins; at most " + std::to_string(kMaxTagBin - 1) + " fit in a 2-digit tag");
      if (!names.insert(tag.name).second) throw std::runtime_error("duplicate tag name '" + tag.name + "'");
      c.tags.push_back(std::move(tag));
    }
    return c;
  } catch (const YAML::Exception& e) {
    throw std::runtime_error("config " + path + ": " + e.what());
  } catch (const std::runtime_error& e) {
    throw std::runtime_error("config " + path + ": " + e.what());
  }
}
