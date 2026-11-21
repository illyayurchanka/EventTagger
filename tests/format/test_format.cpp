#include "doctest.h"

#include <stdexcept>
#include <string>

#include "TestFiles.hpp"
#include "config/EventTagConfig.hpp"
#include "format/EventTagFormat.hpp"
#include "tag/EventTagLayout.hpp"

namespace {
Config Load(const std::string& name, const std::string& text) { return ReadConfig(WriteYaml("format_" + name, "input: {tree: rTree}\n" + text)); }

Config OneAxis() { return Load("one", "tags:\n  - {name: b, branch: SimEventHeader, field: b, edges: [0, 2, 16]}\n"); }

Config ThreeAxes() {
  return Load("three",
              "tags:\n"
              "  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], width: 2}\n"
              "  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}\n"
              "  - {name: trig, branch: RecEventHeader, field: trig, edges: [0, 1, 2]}\n");
}

Config NineWideAxes() {
  std::string text = "tags:\n";
  for (int k = 0; k < kMaxAxes; ++k)
    text += "  - {name: a" + std::to_string(k) + ", branch: SimEventHeader, field: b, range: [0, 98], width: 1}\n";
  return Load("nine", text);
}

#define CHECK_PARSE_ERROR(cfg, text, message) \
  CHECK_THROWS_WITH_AS(ParseTag(cfg, text), doctest::Contains(message), std::runtime_error)
}

TEST_CASE("FormatTag zero-pads every axis to two digits") {
  const Config cfg = ThreeAxes();
  CHECK(FormatTag(cfg, 70401) == "070401");
  CHECK(FormatTag(cfg, 0) == "000000");
  CHECK(FormatTag(cfg, 10001) == "010001");
}

TEST_CASE("FormatTag and ParseTag invert each other for one axis") {
  const Config cfg = OneAxis();
  for (ULong64_t tag = 0; tag <= 3; ++tag) CHECK(ParseTag(cfg, FormatTag(cfg, tag)) == tag);
  CHECK(FormatTag(cfg, 0) == "00");
  CHECK(FormatTag(cfg, 3) == "03");
  CHECK(ParseTag(cfg, "02") == 2);
}

TEST_CASE("FormatTag and ParseTag invert each other for two axes") {
  const Config cfg = Load("two",
                          "tags:\n"
                          "  - {name: b, branch: SimEventHeader, field: b, edges: [0, 2, 16]}\n"
                          "  - {name: M, branch: RecEventHeader, field: M, range: [0, 12], width: 1}\n");
  for (int b = 0; b <= 3; ++b)
    for (int m = 0; m <= 13; ++m) {
      const ULong64_t tag = AppendBin(AppendBin(0, b), m);
      CAPTURE(tag);
      CHECK(ParseTag(cfg, FormatTag(cfg, tag)) == tag);
    }
  CHECK(FormatTag(cfg, 0) == "0000");
  CHECK(FormatTag(cfg, 313) == "0313");
  CHECK(ParseTag(cfg, "0313") == 313);
}

TEST_CASE("FormatTag and ParseTag invert each other for nine axes") {
  const Config cfg = NineWideAxes();
  REQUIRE(cfg.axes.size() == static_cast<std::size_t>(kMaxAxes));
  REQUIRE(cfg.axes[0].edges.size() == 99);
  const std::string zeros(kMaxAxes * kDigitsPerAxis, '0');
  const std::string nines(kMaxAxes * kDigitsPerAxis, '9');
  CHECK(FormatTag(cfg, 0) == zeros);
  CHECK(ParseTag(cfg, zeros) == 0);
  CHECK(FormatTag(cfg, 999999999999999999ULL) == nines);
  CHECK(ParseTag(cfg, nines) == 999999999999999999ULL);
  CHECK(ParseTag(cfg, "010203040506070899") == 10203040506070899ULL);
  CHECK(FormatTag(cfg, 10203040506070899ULL) == "010203040506070899");
  for (int k = 0; k < kMaxAxes; ++k) {
    ULong64_t tag = 0;
    for (int i = 0; i < kMaxAxes; ++i) tag = AppendBin(tag, i == k ? 99 : 0);
    CAPTURE(k);
    CHECK(ParseTag(cfg, FormatTag(cfg, tag)) == tag);
  }
}

TEST_CASE("bins exactly at the overflow bin are accepted") {
  const Config cfg = ThreeAxes();
  CHECK(FormatTag(cfg, 90503) == "090503");
  CHECK(ParseTag(cfg, "090503") == 90503);
}

TEST_CASE("ParseTag rejects the wrong number of digits") {
  const Config cfg = ThreeAxes();
  CHECK_PARSE_ERROR(cfg, "07040", "need exactly 6");
  CHECK_PARSE_ERROR(cfg, "0704010", "need exactly 6");
  CHECK_PARSE_ERROR(cfg, "", "need exactly 6");
  CHECK_PARSE_ERROR(cfg, " 070401", "need exactly 6");
  CHECK_PARSE_ERROR(cfg, "070401 ", "need exactly 6");
  CHECK_PARSE_ERROR(cfg, "70401", "need exactly 6");
}

TEST_CASE("ParseTag rejects non-digit characters") {
  const Config cfg = ThreeAxes();
  CHECK_PARSE_ERROR(cfg, "07a401", "only digits");
  CHECK_PARSE_ERROR(cfg, "-70401", "only digits");
  CHECK_PARSE_ERROR(cfg, "07 401", "only digits");
  CHECK_PARSE_ERROR(cfg, "+70401", "only digits");
}

TEST_CASE("ParseTag rejects a bin above the overflow bin and names the axis") {
  const Config cfg = ThreeAxes();
  CHECK_PARSE_ERROR(cfg, "100401", "axis 'b'");
  CHECK_PARSE_ERROR(cfg, "070601", "axis 'M'");
  CHECK_PARSE_ERROR(cfg, "070604", "axis 'M'");
  CHECK_PARSE_ERROR(cfg, "070404", "axis 'trig'");
  CHECK_PARSE_ERROR(cfg, "070499", "overflow bin 3");
}

TEST_CASE("FormatTag rejects a tag with too many digits") {
  const Config cfg = ThreeAxes();
  CHECK_THROWS_AS(FormatTag(cfg, 1000000), std::runtime_error);
  CHECK_THROWS_AS(FormatTag(OneAxis(), 100), std::runtime_error);
}

TEST_CASE("FormatTag rejects a bin above the overflow bin and names the axis") {
  const Config cfg = ThreeAxes();
  CHECK_THROWS_WITH_AS(FormatTag(cfg, 100401), doctest::Contains("axis 'b'"), std::runtime_error);
  CHECK_THROWS_WITH_AS(FormatTag(cfg, 70601), doctest::Contains("axis 'M'"), std::runtime_error);
  CHECK_THROWS_WITH_AS(FormatTag(cfg, 70404), doctest::Contains("axis 'trig'"), std::runtime_error);
}
