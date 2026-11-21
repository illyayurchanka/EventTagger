#include "doctest.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "TestFiles.hpp"
#include "TestTree.hpp"
#include "config/EventTagConfig.hpp"
#include "decode/EventTagDecode.hpp"
#include "encode/EventTagEncode.hpp"
#include "format/EventTagFormat.hpp"
#include "output/EventTagOutput.hpp"
#include "tag/EventTagLayout.hpp"

namespace {
constexpr double kInf = std::numeric_limits<double>::infinity();
const double kNan = std::nan("");

TagAxis MakeAxis(const std::string& name, std::vector<double> edges) {
  TagAxis a;
  a.name = name;
  a.edges = std::move(edges);
  return a;
}

Config MakeConfig(std::vector<TagAxis> axes) {
  Config cfg;
  cfg.axes = std::move(axes);
  return cfg;
}

std::vector<double> Steps(int n) {
  std::vector<double> edges;
  for (int i = 0; i <= n; ++i) edges.push_back(i);
  return edges;
}

int ExpectedBin(const std::vector<double>& edges, double x) {
  if (std::isnan(x)) return static_cast<int>(edges.size());
  int bin = 0;
  for (const double e : edges)
    if (e <= x) ++bin;
  return bin;
}

bool Contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
}

TEST_CASE("Encode with one axis puts edges into the upper bin, NaN and +inf into overflow") {
  const Config cfg = MakeConfig({MakeAxis("x", {0, 1, 2})});
  const std::vector<std::pair<double, ULong64_t>> cases = {{-kInf, 0}, {-1, 0}, {0, 1}, {0.5, 1}, {1, 2},
                                                           {1.999, 2}, {2, 3},  {5, 3}, {kNan, 3}, {kInf, 3}};
  for (const auto& [x, tag] : cases) {
    CAPTURE(x);
    CHECK(Encode(cfg, {x}) == tag);
  }
}

TEST_CASE("Encode with two axes puts the first axis in the most significant digits") {
  const Config cfg = MakeConfig({MakeAxis("a", {0, 10, 20, 30}), MakeAxis("c", {-1, 1})});
  CHECK(Encode(cfg, {10, 0}) == 201);
  CHECK(Encode(cfg, {-5, 1}) == 2);
  CHECK(Encode(cfg, {30, -1}) == 401);
  CHECK(Encode(cfg, {kNan, -kInf}) == 400);
  CHECK(Encode(cfg, {29.999, kInf}) == 302);
  CHECK(Encode(cfg, {-kInf, -2}) == 0);
}

TEST_CASE("Encode with nine axes of 98 bins fills all 18 digits") {
  std::vector<TagAxis> axes;
  for (int k = 0; k < kMaxAxes; ++k) axes.push_back(MakeAxis("a" + std::to_string(k), Steps(kMaxBin - 1)));
  const Config cfg = MakeConfig(axes);
  CHECK(Encode(cfg, {-1, 0, 97.5, 98, kNan, kInf, -kInf, 42, 9.99}) == 198999999004310ULL);
  CHECK(Encode(cfg, {kInf, kInf, kInf, kInf, kInf, kInf, kInf, kInf, kInf}) == 999999999999999999ULL);
  CHECK(Encode(cfg, {-1, -1, -1, -1, -1, -1, -1, -1, 0}) == 1);
  CHECK(Encode(cfg, {1, 2, 3, 4, 5, 6, 7, 8, 9}) == 20304050607080910ULL);
}

TEST_CASE("EncodeFile tags each sample event from float, double, int and bool fields") {
  const std::string dir = FreshDir("codec_file");
  const std::string in = dir + "/sample.analysistree.root";
  REQUIRE(WriteTree(in, SampleSpec()) == 8);
  const Config cfg = ReadConfig(WriteYaml("codec_file", R"(
input: {tree: rTree}
tags:
  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], width: 4}
  - {name: psi, branch: SimEventHeader, field: psi, edges: [0, 1, 2, 3]}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}
  - {name: trig, branch: RecEventHeader, field: trig, edges: [0, 1, 2]}
  - {name: E, branch: RecEventHeader, field: E, edges: [0, 25, 50]}
)"));
  const EncodeResult r = EncodeFile(in, cfg, dir);
  CHECK(r.events == 8);
  CHECK(ReadTags(r.output, "rTree") == std::vector<ULong64_t>{1010100, 101010201, 102020101, 102020201, 403030102,
                                                              503030202, 504050103, 204050203});
}

TEST_CASE("random values survive Encode, FormatTag, ParseTag, Bins and DecodeBin") {
  std::mt19937 rng(20261121);
  std::uniform_int_distribution<int> n_axes_dist(1, kMaxAxes);
  std::uniform_int_distribution<int> n_bins_dist(1, kMaxBin - 1);
  std::uniform_real_distribution<double> unit(0., 1.);
  std::uniform_int_distribution<int> kind_dist(0, 9);
  for (int round = 0; round < 300; ++round) {
    std::vector<TagAxis> axes;
    const int n_axes = n_axes_dist(rng);
    for (int k = 0; k < n_axes; ++k) {
      const int n_bins = n_bins_dist(rng);
      std::vector<double> edges{std::uniform_real_distribution<double>(-100., 100.)(rng)};
      for (int i = 0; i < n_bins; ++i) edges.push_back(edges.back() + 0.01 + 10. * unit(rng));
      axes.push_back(MakeAxis("ax" + std::to_string(k), edges));
    }
    const Config cfg = MakeConfig(axes);
    for (int event = 0; event < 20; ++event) {
      std::array<double, kMaxAxes> values{};
      for (int k = 0; k < n_axes; ++k) {
        const std::vector<double>& e = cfg.axes[k].edges;
        const int kind = kind_dist(rng);
        if (kind == 0) values[k] = kNan;
        else if (kind == 1) values[k] = unit(rng) < 0.5 ? -kInf : kInf;
        else if (kind <= 4) values[k] = e[std::uniform_int_distribution<std::size_t>(0, e.size() - 1)(rng)];
        else values[k] = e.front() - 5. + (e.back() - e.front() + 10.) * unit(rng);
      }
      const ULong64_t tag = Encode(cfg, values);
      const std::string text = FormatTag(cfg, tag);
      CAPTURE(text);
      REQUIRE(text.size() == static_cast<std::size_t>(n_axes * kDigitsPerAxis));
      REQUIRE(ParseTag(cfg, text) == tag);
      const std::array<int, kMaxAxes> bins = Bins(tag, cfg.axes.size());
      for (int k = 0; k < n_axes; ++k) {
        const TagAxis& axis = cfg.axes[k];
        const double x = values[k];
        CAPTURE(k);
        CAPTURE(x);
        const int n = static_cast<int>(axis.edges.size()) - 1;
        REQUIRE(bins[k] == ExpectedBin(axis.edges, x));
        REQUIRE(BinOf(tag, cfg.axes.size(), k) == bins[k]);
        const DecodedBin d = DecodeBin(axis, bins[k]);
        CHECK(d.axis == &axis);
        CHECK(d.bin == bins[k]);
        const std::string s = Describe(d);
        CHECK(Contains(s, axis.name));
        if (d.underflow) {
          CHECK_FALSE(d.overflow);
          CHECK(d.lo == -kInf);
          CHECK(x < d.hi);
          CHECK(Contains(s, "(underflow)"));
        } else if (d.overflow) {
          CHECK(d.hi == kInf);
          CHECK((std::isnan(x) || x >= d.lo));
          CHECK(Contains(s, "(overflow or NaN)"));
        } else {
          CHECK(d.lo <= x);
          CHECK(x < d.hi);
          CHECK(Contains(s, "(bin " + std::to_string(d.bin) + " of " + std::to_string(n) + ")"));
          CHECK(Contains(s, " <= " + axis.name + " < "));
        }
      }
    }
  }
}

TEST_CASE("Describe shows the bin range and the underflow and overflow words") {
  const TagAxis axis = MakeAxis("b", {0, 2, 4});
  CHECK(Describe(DecodeBin(axis, 0)) == "b < 0  (underflow)");
  CHECK(Describe(DecodeBin(axis, 1)) == "0 <= b < 2  (bin 1 of 2)");
  CHECK(Describe(DecodeBin(axis, 2)) == "2 <= b < 4  (bin 2 of 2)");
  CHECK(Describe(DecodeBin(axis, 3)) == "b >= 4  (overflow or NaN)");
}

TEST_CASE("DecodeBin throws for a bin below 0 or above the overflow bin") {
  const TagAxis axis = MakeAxis("b", {0, 2, 4});
  CHECK_THROWS(DecodeBin(axis, -1));
  CHECK_THROWS(DecodeBin(axis, 4));
  CHECK_THROWS(DecodeBin(axis, kMaxBin));
  CHECK_NOTHROW(DecodeBin(axis, 3));
}

TEST_CASE("ParseTag and Bins throw for bad tags") {
  const Config cfg = MakeConfig({MakeAxis("a", {0, 1, 2, 3}), MakeAxis("c", {0, 1})});
  CHECK_THROWS(ParseTag(cfg, "010"));
  CHECK_THROWS(ParseTag(cfg, "01020"));
  CHECK_THROWS(ParseTag(cfg, ""));
  CHECK_THROWS(ParseTag(cfg, "01a2"));
  CHECK_THROWS(ParseTag(cfg, "-102"));
  CHECK_THROWS(ParseTag(cfg, "0502"));
  CHECK_THROWS(ParseTag(cfg, "0403"));
  CHECK(ParseTag(cfg, "0402") == 402);
  CHECK_THROWS(Bins(10402, 2));
  CHECK_THROWS(BinOf(10402, 2, 0));
}
