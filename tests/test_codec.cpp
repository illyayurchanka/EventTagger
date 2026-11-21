// Encode/decode round trip through the library API (ctest label "codec"), no ROOT file.
// For each tests/configs/tags_N.yaml (N = 1, 2, 7, 8, 9): known values per tag (underflow, every
// edge, every bin centre, overflow, NaN, +-inf) -> EncodeValues -> FormatTag -> ParseTag ->
// Decode, and the bins and intervals must come back as computed independently here.
// tags_10.yaml must be rejected by ReadConfig.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <vector>

#include "EventTagConfig.hpp"
#include "EventTagDecode.hpp"
#include "EventTagEncode.hpp"
#include "EventTagFormat.hpp"

namespace {
constexpr double kInf = std::numeric_limits<double>::infinity();

std::string ConfigPath(int n) { return std::string(ET_CONFIG_DIR) + "/tags_" + std::to_string(n) + ".yaml"; }

// the bin convention, written out without Tag::Bin: number of edges <= x, NaN -> overflow
int ExpectedBin(const std::vector<double>& edges, double x) {
  if (std::isnan(x)) return int(edges.size());
  int b = 0;
  for (double e : edges) b += e <= x;
  return b;
}

// values that hit every index 0..N+1 of a tag, including the edges themselves and NaN / inf
std::vector<double> Probes(const std::vector<double>& e) {
  const double span = e.back() - e.front();
  std::vector<double> v{e.front() - span, -kInf, std::nextafter(e.front(), -kInf)};// underflow 0
  for (size_t i = 0; i + 1 < e.size(); ++i) {
    v.push_back(e[i]);                          // lower edge belongs to the bin
    v.push_back(0.5 * (e[i] + e[i + 1]));       // centre
    v.push_back(std::nextafter(e[i + 1], -kInf));// just below the upper edge
  }
  v.push_back(e.back());                         // overflow N+1: the last edge itself,
  v.push_back(e.back() + span);                  // above it,
  v.push_back(kInf);
  v.push_back(std::nan(""));                     // and NaN
  return v;
}

void RoundTrip(int n) {
  const Config cfg = ReadConfig(ConfigPath(n));
  REQUIRE(cfg.tags.size() == size_t(n));

  std::vector<std::vector<double>> probes;
  size_t events = 0;
  for (const auto& t : cfg.tags) {
    probes.push_back(Probes(t.edges));
    events = std::max(events, probes.back().size());
  }

  std::vector<std::set<int>> seen(n);// bin indices hit per tag
  for (size_t j = 0; j < events; ++j) {
    // event j: tag k takes probe (j + k) of its list, so tags do not move in lockstep
    std::vector<double> values(n);
    std::vector<int> expected(n);
    for (int k = 0; k < n; ++k) {
      values[k] = probes[k][(j + k) % probes[k].size()];
      expected[k] = ExpectedBin(cfg.tags[k].edges, values[k]);
    }
    CAPTURE(j);

    const std::vector<int> bins = EncodeValues(cfg, values);
    REQUIRE(bins == expected);

    const std::string text = FormatTag(bins);
    CAPTURE(text);
    CHECK(text.size() == size_t(2 * n));// two zero-padded digits per tag
    const std::vector<int> parsed = ParseTag(text);
    REQUIRE(parsed == bins);

    const auto dec = Decode(cfg, parsed);
    REQUIRE(dec.size() == size_t(n));
    for (int k = 0; k < n; ++k) {
      const auto& e = cfg.tags[k].edges;
      const int b = bins[k], nb = int(e.size()) - 1;
      CAPTURE(k);
      CAPTURE(values[k]);
      seen[k].insert(b);
      CHECK(dec[k].tag == &cfg.tags[k]);
      CHECK(dec[k].bin == b);
      CHECK(dec[k].underflow == (b == 0));
      CHECK(dec[k].overflow == (b == nb + 1));
      CHECK(dec[k].lo == (b == 0 ? -kInf : e[b - 1]));// the interval of bin b, exactly
      CHECK(dec[k].hi == (b == nb + 1 ? kInf : e[b]));
      if (std::isnan(values[k])) CHECK(dec[k].overflow);
      else CHECK((dec[k].lo <= values[k] && (values[k] < dec[k].hi || (dec[k].overflow && values[k] == kInf))));
    }
  }
  for (int k = 0; k < n; ++k)// every index 0..N+1 of every tag was round-tripped
    CHECK_MESSAGE(seen[k].size() == cfg.tags[k].edges.size() + 1, "tag " << cfg.tags[k].name);
}
}// namespace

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
  const Config cfg = ReadConfig(ConfigPath(2));
  CHECK_THROWS_AS(EncodeValues(cfg, {1.0}), std::invalid_argument);          // one value per tag
  CHECK_THROWS_AS(Decode(cfg, {1}), std::runtime_error);                      // one index per tag
  CHECK_THROWS_AS(Decode(cfg, {1, 7}), std::runtime_error);                   // M has 5 bins: 0..6
  CHECK_THROWS_AS(FormatTag({100}), std::out_of_range);                       // two digits only
  CHECK_THROWS_WITH(ParseTag("0701x"), doctest::Contains("only digits allowed"));
  CHECK_THROWS_WITH(ParseTag("07041"), doctest::Contains("not a multiple of 2"));
  CHECK(FormatTag({7, 4, 1}) == "070401");
  CHECK(ParseTag(" 120003\n") == std::vector<int>{12, 0, 3});
}
