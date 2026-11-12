// Unit tests for EventTagDecoder.cpp: DecodeBin, ParseTag, Decode, Describe,
// and the encode/decode round trip against Tag::Bin. No ROOT file needed.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#define EVENTTAGDECODER_NO_MAIN
#include "../EventTagDecoder.cpp"

#include <cmath>
#include <filesystem>
#include <random>

namespace {
std::string TempFile(const std::string& name, const std::string& text) {
  const auto p = std::filesystem::temp_directory_path() / ("evtag_dec_test_" + name);
  std::ofstream(p) << text;
  return p.string();
}

Tag MakeTag(std::vector<double> edges, std::string name = "x") {
  Tag t;
  t.name = std::move(name);
  t.branch = "B";
  t.field = t.name;
  t.edges = std::move(edges);
  return t;
}

// same tags as EventTagger/config.yaml
const char* kExample =
    "tags:\n"
    "  - {name: b,   branch: SimEventHeader, field: b,      range: [0.0, 16.0], width: 2.0}\n"
    "  - {name: psi, branch: SimEventHeader, field: psi_RP, edges: [0.0, 1.5708, 3.1416, 4.7124, 6.2832]}\n"
    "  - {name: M,   branch: RecEventHeader, field: M,      edges: [0, 50, 100, 200, 400, 1000]}\n";

constexpr double kInf = std::numeric_limits<double>::infinity();
}// namespace

// ---------------------------------------------------------------- DecodeBin

TEST_CASE("DecodeBin: underflow, bins, overflow") {
  const Tag t = MakeTag({0, 2, 4, 6});
  auto d = DecodeBin(t, 0);
  CHECK(d.underflow);
  CHECK_FALSE(d.overflow);
  CHECK(d.lo == -kInf);
  CHECK(d.hi == 0);

  d = DecodeBin(t, 1);
  CHECK_FALSE(d.underflow);
  CHECK_FALSE(d.overflow);
  CHECK(d.lo == 0);
  CHECK(d.hi == 2);

  d = DecodeBin(t, 3);
  CHECK(d.lo == 4);
  CHECK(d.hi == 6);

  d = DecodeBin(t, 4);
  CHECK(d.overflow);
  CHECK(d.lo == 6);
  CHECK(d.hi == kInf);
}

TEST_CASE("DecodeBin: indices outside 0..N+1 are rejected") {
  const Tag t = MakeTag({0, 2, 4, 6});
  CHECK_THROWS_AS(DecodeBin(t, -1), std::runtime_error);
  CHECK_THROWS_AS(DecodeBin(t, 5), std::runtime_error);
}

// ---------------------------------------------------------------- round trip

TEST_CASE("round trip: value -> Bin -> DecodeBin contains the value") {
  const Config c = ReadConfig(TempFile("ex.yaml", kExample));
  std::mt19937 rng(12345);
  for (const auto& t : c.tags) {
    const double lo = t.edges.front(), hi = t.edges.back(), span = hi - lo;
    std::uniform_real_distribution<double> u(lo - 0.2 * span, hi + 0.2 * span);
    std::vector<double> xs = t.edges;// every edge exactly
    for (int i = 0; i < 2000; ++i) xs.push_back(u(rng));
    xs.push_back(-kInf);
    xs.push_back(kInf);
    for (double x : xs) {
      const auto d = DecodeBin(t, t.Bin(x));
      CHECK_MESSAGE(d.lo <= x, t.name << ": x=" << x << " bin " << d.bin);
      CHECK_MESSAGE((x < d.hi || (d.overflow && x == kInf)), t.name << ": x=" << x << " bin " << d.bin);
    }
    // NaN is encoded as overflow; the decoder reports it as such
    CHECK(DecodeBin(t, t.Bin(std::nan(""))).overflow);
  }
}

TEST_CASE("round trip: bin -> DecodeBin -> any value inside -> Bin gives the bin back") {
  const Config c = ReadConfig(TempFile("ex2.yaml", kExample));
  for (const auto& t : c.tags) {
    const int nb = int(t.edges.size()) - 1;
    for (int bin = 0; bin <= nb + 1; ++bin) {
      const auto d = DecodeBin(t, bin);
      const double inside = d.underflow ? d.hi - 1 : d.overflow ? d.lo + 1 : 0.5 * (d.lo + d.hi);
      CHECK_MESSAGE(t.Bin(inside) == bin, t.name << " bin " << bin);
      CHECK(t.Bin(d.lo) == bin);// lower edge is inclusive (-inf for underflow)
    }
  }
}

TEST_CASE("Decode: whole tag in config order") {
  const Config c = ReadConfig(TempFile("ex3.yaml", kExample));
  const auto d = Decode(c, {7, 4, 1});
  REQUIRE(d.size() == 3);
  CHECK(d[0].tag->name == "b");
  CHECK(d[0].lo == 12);
  CHECK(d[0].hi == 14);
  CHECK(d[1].tag->name == "psi");
  CHECK(d[1].lo == doctest::Approx(4.7124));
  CHECK(d[1].hi == doctest::Approx(6.2832));
  CHECK(d[2].tag->name == "M");
  CHECK(d[2].lo == 0);
  CHECK(d[2].hi == 50);
  CHECK_THROWS_AS(Decode(c, {7, 4}), std::runtime_error);      // too short
  CHECK_THROWS_AS(Decode(c, {7, 4, 1, 1}), std::runtime_error);// too long
}

TEST_CASE("Describe: readable text") {
  const Tag t = MakeTag({0, 50, 100}, "M");
  CHECK(Describe(DecodeBin(t, 0)) == "M < 0  (underflow)");
  CHECK(Describe(DecodeBin(t, 2)) == "50 <= M < 100  (bin 2 of 2)");
  CHECK(Describe(DecodeBin(t, 3)) == "M >= 100  (overflow or NaN)");
}

// ---------------------------------------------------------------- ParseTag

TEST_CASE("ParseTag: two digits per element") {
  CHECK(ParseTag("070401") == std::vector<int>{7, 4, 1});// encoder CSV evtag column
  CHECK(ParseTag("120003") == std::vector<int>{12, 0, 3});
  CHECK(ParseTag(" 0704 \n") == std::vector<int>{7, 4});
  CHECK(ParseTag("99") == std::vector<int>{99});
  CHECK(ParseTag("00") == std::vector<int>{0});
}

TEST_CASE("ParseTag: bad input") {
  CHECK_THROWS_AS(ParseTag(""), std::runtime_error);
  CHECK_THROWS_AS(ParseTag("   "), std::runtime_error);
  CHECK_THROWS_AS(ParseTag("7"), std::runtime_error);      // odd length
  CHECK_THROWS_AS(ParseTag("07041"), std::runtime_error);  // odd length
  CHECK_THROWS_AS(ParseTag("7;4;1"), std::runtime_error);  // old format
  CHECK_THROWS_AS(ParseTag("07 04"), std::runtime_error);  // no separators
  CHECK_THROWS_AS(ParseTag("07a4"), std::runtime_error);
  CHECK_THROWS_AS(ParseTag("-704"), std::runtime_error);
}

TEST_CASE("FormatTag: encoder format, inverse of ParseTag") {
  const std::vector<int> bins{7, 0, 12};
  CHECK(FormatTag(bins) == "070012");
  CHECK(FormatTag({3}) == "03");
  CHECK(FormatTag({99}) == "99");
  CHECK(FormatTag({}) == "");
  CHECK(ParseTag(FormatTag(bins)) == bins);
  CHECK_THROWS_AS(FormatTag({100}), std::out_of_range);
  CHECK_THROWS_AS(FormatTag({-1}), std::out_of_range);
}
