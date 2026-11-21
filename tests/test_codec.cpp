#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <vector>

#include "config/EventTagConfig.hpp"
#include "decode/EventTagDecode.hpp"
#include "distance/EventTagDistance.hpp"
#include "encode/EventTagEncode.hpp"
#include "format/EventTagFormat.hpp"
#include "tag/EventTagLayout.hpp"

namespace {
constexpr double kInf = std::numeric_limits<double>::infinity();

std::string ConfigPath(int n) { return std::string(ET_CONFIG_DIR) + "/tags_" + std::to_string(n) + ".yaml"; }

int ExpectedBin(const std::vector<double>& edges, double x) {
  if (std::isnan(x)) return static_cast<int>(edges.size());
  int b = 0;
  for (double e : edges) b += e <= x;
  return b;
}

ULong64_t TagOf(const std::array<int, kMaxAxes>& bins, int n) {
  ULong64_t tag = 0;
  for (int k = 0; k < n; ++k) tag = AppendBin(tag, bins[k]);
  return tag;
}

std::vector<double> Probes(const std::vector<double>& e) {
  const double span = e.back() - e.front();
  std::vector<double> v{e.front() - span, -kInf, std::nextafter(e.front(), -kInf)};
  for (size_t i = 0; i + 1 < e.size(); ++i) {
    v.push_back(e[i]);
    v.push_back(0.5 * (e[i] + e[i + 1]));
    v.push_back(std::nextafter(e[i + 1], -kInf));
  }
  v.push_back(e.back());
  v.push_back(e.back() + span);
  v.push_back(kInf);
  v.push_back(std::nan(""));
  return v;
}

std::string Digits(const std::array<int, kMaxAxes>& bins, int n) {
  std::string s;
  for (int k = 0; k < n; ++k) s += std::string(bins[k] < 10 ? "0" : "") + std::to_string(bins[k]);
  return s;
}

void RoundTrip(int n) {
  const Config cfg = ReadConfig(ConfigPath(n));
  REQUIRE(cfg.axes.size() == static_cast<size_t>(n));

  std::vector<std::vector<double>> probes;
  size_t events = 0;
  for (const auto& a : cfg.axes) {
    probes.push_back(Probes(a.edges));
    events = std::max(events, probes.back().size());
  }

  std::vector<std::set<int>> seen(n);
  for (size_t j = 0; j < events; ++j) {
    std::array<double, kMaxAxes> values{};
    std::array<int, kMaxAxes> expected{};
    for (int k = 0; k < n; ++k) {
      values[k] = probes[k][(j + k) % probes[k].size()];
      expected[k] = ExpectedBin(cfg.axes[k].edges, values[k]);
    }
    CAPTURE(j);

    const ULong64_t tag = Encode(cfg, values);
    CHECK(tag == TagOf(expected, n));
    REQUIRE(Bins(tag, cfg.axes.size()) == expected);
    for (int k = 0; k < n; ++k) CHECK(BinOf(tag, cfg.axes.size(), k) == expected[k]);

    const std::string text = FormatTag(cfg, tag);
    CAPTURE(text);
    CHECK(text == Digits(expected, n));
    REQUIRE(ParseTag(cfg, text) == tag);
    CHECK(TagDistance(tag, tag) == 0.);

    for (int k = 0; k < n; ++k) {
      const auto& e = cfg.axes[k].edges;
      const int b = expected[k], nb = static_cast<int>(e.size()) - 1;
      CAPTURE(k);
      CAPTURE(values[k]);
      seen[k].insert(b);
      const DecodedBin d = DecodeBin(cfg.axes[k], BinOf(tag, cfg.axes.size(), k));
      CHECK(d.axis == &cfg.axes[k]);
      CHECK(d.bin == b);
      CHECK(d.underflow == (b == 0));
      CHECK(d.overflow == (b == nb + 1));
      CHECK(d.lo == (b == 0 ? -kInf : e[b - 1]));
      CHECK(d.hi == (b == nb + 1 ? kInf : e[b]));
      if (std::isnan(values[k])) CHECK(d.overflow);
      else CHECK((d.lo <= values[k] && (values[k] < d.hi || (d.overflow && values[k] == kInf))));
    }
  }
  for (int k = 0; k < n; ++k)
    CHECK_MESSAGE(seen[k].size() == cfg.axes[k].edges.size() + 1, "tag " << cfg.axes[k].name);

  std::array<int, kMaxAxes> top{};
  for (int k = 0; k < n; ++k) top[k] = static_cast<int>(cfg.axes[k].edges.size());
  const ULong64_t max_tag = TagOf(top, n);
  CHECK(Bins(max_tag, cfg.axes.size()) == top);
  CHECK(ParseTag(cfg, FormatTag(cfg, max_tag)) == max_tag);
  CHECK(FormatTag(cfg, 0) == std::string(2 * n, '0'));
}
}

TEST_CASE("codec tags_1") { RoundTrip(1); }
TEST_CASE("codec tags_2") { RoundTrip(2); }
TEST_CASE("codec tags_7") { RoundTrip(7); }
TEST_CASE("codec tags_8") { RoundTrip(8); }
TEST_CASE("codec tags_9") { RoundTrip(9); }

TEST_CASE("codec tags_10 is rejected") {
  CHECK_THROWS_WITH_AS(ReadConfig(ConfigPath(10)), doctest::Contains("no more than 9 tags are supported"),
                       std::runtime_error);
}

TEST_CASE("codec errors") {
  const Config cfg2 = ReadConfig(ConfigPath(2));
  const Config cfg9 = ReadConfig(ConfigPath(9));

  CHECK(AppendBin(704, 1) == 70401);
  CHECK(TagOf({7, 4}, 2) == 704);
  CHECK(FormatTag(cfg2, 704) == "0704");
  CHECK(ParseTag(cfg2, "0704") == 704);
  CHECK(Bins(704, cfg2.axes.size()) == std::array<int, kMaxAxes>{7, 4});
  CHECK(BinOf(704, cfg2.axes.size(), 0) == 7);
  CHECK(BinOf(704, cfg2.axes.size(), 1) == 4);
  CHECK_THROWS_AS(BinOf(704, cfg2.axes.size(), 2), std::out_of_range);
  CHECK_THROWS_AS(FormatTag(cfg2, 10000), std::out_of_range);
  CHECK_THROWS_WITH_AS(FormatTag(cfg2, 7), doctest::Contains("bin 7 of axis 'M' is above its overflow bin 6"),
                       std::out_of_range);
  CHECK_THROWS_AS(Bins(70401, cfg2.axes.size()), std::out_of_range);
  CHECK_THROWS_AS(BinOf(70401, cfg2.axes.size(), 0), std::out_of_range);
  CHECK_THROWS_AS(DecodeBin(cfg2.axes[1], 7), std::runtime_error);

  const std::array<int, kMaxAxes> nine{9, 6, 5, 9, 5, 5, 6, 9, 4};
  const ULong64_t t9 = TagOf(nine, 9);
  CHECK(t9 == 90605090505060904ULL);
  CHECK(FormatTag(cfg9, t9) == "090605090505060904");
  CHECK(Bins(t9, cfg9.axes.size()) == nine);

  CHECK_THROWS_WITH(ParseTag(cfg2, "07x1"), doctest::Contains("only digits allowed"));
  CHECK_THROWS_WITH(ParseTag(cfg2, "070"), doctest::Contains("need exactly 4"));
  CHECK_THROWS_WITH(ParseTag(cfg2, "070401"), doctest::Contains("need exactly 4"));
  CHECK_THROWS_WITH(ParseTag(cfg2, " 0704"), doctest::Contains("need exactly 4"));
  CHECK_THROWS_WITH(ParseTag(cfg2, ""), doctest::Contains("need exactly 4"));
  CHECK_THROWS_WITH(ParseTag(cfg2, "1000"), doctest::Contains("bin 10 of axis 'b' is above its overflow bin 9"));
  CHECK_THROWS_WITH(ParseTag(cfg2, "0007"), doctest::Contains("bin 7 of axis 'M' is above its overflow bin 6"));
  CHECK(ParseTag(cfg2, "0906") == 906);

  CHECK(TagDistance(70401, 70401) == 0.);
  CHECK(TagDistance(70401, 70402) == 1.);
  CHECK(TagDistance(70401, 40401) == 3.);
  CHECK(TagDistance(304, 0) == 5.);
  CHECK(TagDistance(10203, 30201) == doctest::Approx(std::sqrt(8.)));
  CHECK(TagDistance(990000, 0) == 99.);
}
