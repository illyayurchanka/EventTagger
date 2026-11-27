#include "doctest.h"

#include <cmath>
#include <filesystem>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

#include <TFile.h>
#include <TTree.h>

#include <TVector3.h>

#include <AnalysisTree/BranchConfig.hpp>
#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "TestFiles.hpp"
#include "TestTree.hpp"
#include "config/EventTagConfig.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"

using AnalysisTree::DetType;
using AnalysisTree::Types;
namespace fs = std::filesystem;

namespace {
std::string SampleFile(const std::string& dir) {
  const std::string path = dir + "/sample.analysistree.root";
  WriteTree(path, SampleSpec());
  return path;
}

Config SampleConfig(const std::string& name, const std::string& tags) {
  return ReadConfig(WriteYaml(name, "input: {tree: rTree}\ntags:\n" + tags));
}

const std::string kFourAxes = R"(
  - {name: b, branch: SimEventHeader, field: b, edges: [0, 16]}
  - {name: psi, branch: SimEventHeader, field: psi, edges: [0, 6]}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 1000]}
  - {name: trig, branch: RecEventHeader, field: trig, edges: [0, 1, 2]}
)";

void Resolve(Config& cfg, const std::string& path) {
  TFile f(path.c_str(), "READ");
  auto* conf = f.Get<AnalysisTree::Configuration>("Configuration");
  REQUIRE(conf);
  ResolveFields(cfg, *conf);
}

std::string ResolveError(const std::string& name, const std::string& tags) {
  Config cfg = SampleConfig(name, tags);
  try {
    Resolve(cfg, SampleFile(FreshDir(name)));
  } catch (const std::runtime_error& e) {
    return e.what();
  }
  return "";
}

void WriteHeaderFile(const std::string& path, const std::string& tree_branch, const std::vector<float>& x,
                     const std::vector<float>& vtx_z) {
  REQUIRE(x.size() == vtx_z.size());
  TFile file(path.c_str(), "RECREATE");
  REQUIRE_FALSE(file.IsZombie());
  auto* tree = new TTree("rTree", "header tree");
  AnalysisTree::BranchConfig bc("Hdr", DetType::kEventHeader);
  bc.AddField<float>("x");
  auto* header = new AnalysisTree::EventHeader(bc.GetId());
  header->Init(bc);
  tree->Branch(tree_branch.c_str(), &header);
  const int x_id = bc.GetFieldId("x");
  for (std::size_t i = 0; i < x.size(); ++i) {
    header->SetField(x[i], x_id);
    header->SetVertexPosition3(TVector3(0, 0, vtx_z[i]));
    tree->Fill();
  }
  tree->Write();
  AnalysisTree::Configuration conf("test");
  conf.AddBranchConfig(bc);
  conf.Write("Configuration");
  file.Close();
  delete header;
}

std::vector<ULong64_t> EncodeTags(const std::string& path, const Config& cfg, const std::string& dir) {
  const EncodeResult r = EncodeFile(path, cfg, dir);
  return ReadTags(r.output, cfg.tree);
}

std::string EncodeError(const std::string& name, const std::string& tags) {
  const std::string dir = FreshDir(name);
  const Config cfg = SampleConfig(name, tags);
  try {
    EncodeFile(SampleFile(dir), cfg, dir);
  } catch (const std::runtime_error& e) {
    return e.what();
  }
  return "";
}
}

TEST_CASE("ResolveFields sets type and field id of every axis") {
  const std::string path = SampleFile(FreshDir("input_resolve"));
  Config cfg = SampleConfig("input_resolve", kFourAxes);
  Resolve(cfg, path);

  TFile f(path.c_str(), "READ");
  auto* conf = f.Get<AnalysisTree::Configuration>("Configuration");
  REQUIRE(conf);
  const Types expected[] = {Types::kFloat, Types::kDouble, Types::kInteger, Types::kBool};
  for (std::size_t k = 0; k < cfg.axes.size(); ++k) {
    const auto& axis = cfg.axes[k];
    CAPTURE(axis.name);
    CHECK(axis.type == expected[k]);
    CHECK(axis.field_id == conf->GetBranchConfig(axis.branch).GetFieldId(axis.field));
  }
}

TEST_CASE("TreeHeaders shares one header between axes on the same branch") {
  const std::string path = SampleFile(FreshDir("input_headers"));
  Config cfg = SampleConfig("input_headers", kFourAxes);
  Resolve(cfg, path);
  TFile f(path.c_str(), "READ");
  TTree* tree = FindTree(f, cfg.tree);
  const TreeHeaders headers(*tree, cfg);
  const AxisHeaders& h = headers.ByAxis();
  CHECK(h[0] != nullptr);
  CHECK(h[2] != nullptr);
  CHECK(h[0] == h[1]);
  CHECK(h[2] == h[3]);
  CHECK(h[0] != h[2]);
}

TEST_CASE("TreeBranchName finds dotted and plain branches") {
  TTree t("t", "t");
  int plain = 0;
  int dotted = 0;
  t.Branch("Plain", &plain, "Plain/I");
  t.Branch("Dotted.", &dotted, "Dotted/I");
  CHECK(TreeBranchName(t, "Plain") == "Plain");
  CHECK(TreeBranchName(t, "Dotted") == "Dotted.");
  CHECK_THROWS_WITH_AS(TreeBranchName(t, "Nope"), doctest::Contains("branch Nope not in tree"), std::runtime_error);
}

TEST_CASE("ReadValues returns every field type per event") {
  const TreeSpec spec = SampleSpec();
  const std::string path = SampleFile(FreshDir("input_values"));
  Config cfg = SampleConfig("input_values", kFourAxes);
  Resolve(cfg, path);
  TFile f(path.c_str(), "READ");
  TTree* tree = FindTree(f, cfg.tree);
  const TreeHeaders headers(*tree, cfg);
  const auto& b = FieldOf(spec, "SimEventHeader", "b").values;
  const auto& psi = FieldOf(spec, "SimEventHeader", "psi").values;
  const auto& m = FieldOf(spec, "RecEventHeader", "M").values;
  const auto& trig = FieldOf(spec, "RecEventHeader", "trig").values;
  REQUIRE(tree->GetEntries() == static_cast<Long64_t>(b.size()));
  for (Long64_t i = 0; i < tree->GetEntries(); ++i) {
    CAPTURE(i);
    const auto e = static_cast<std::size_t>(i);
    tree->GetEntry(i);
    const auto v = ReadValues(headers.ByAxis(), cfg);
    if (std::isnan(b[e]))
      CHECK(std::isnan(v[0]));
    else
      CHECK(static_cast<float>(v[0]) == static_cast<float>(b[e]));
    CHECK(v[1] == psi[e]);
    CHECK(v[2] == m[e]);
    CHECK(v[3] == trig[e]);
  }
}

TEST_CASE("ResolveFields rejects a missing branch") {
  const std::string msg = ResolveError("input_nobranch", "  - {name: x, branch: Nope, field: b, edges: [0, 1]}\n");
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("tag 'x'"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("no branch Nope"));
}

TEST_CASE("ResolveFields rejects a missing field") {
  const std::string msg = ResolveError("input_nofield", "  - {name: x, branch: SimEventHeader, field: zz, edges: [0, 1]}\n");
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("tag 'x'"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("no field zz in SimEventHeader"));
}

TEST_CASE("ResolveFields rejects a branch that is not an event header") {
  const std::string msg = ResolveError("input_particles", "  - {name: w, branch: SimParticles, field: w, edges: [0, 10]}\n");
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("tag 'w'"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("SimParticles is not an event header"));
}

TEST_CASE("TreeHeaders rejects a branch missing from the tree") {
  const std::string path = SampleFile(FreshDir("input_treebranch"));
  Config cfg = SampleConfig("input_treebranch", "  - {name: x, branch: Nope, field: b, edges: [0, 1]}\n");
  TFile f(path.c_str(), "READ");
  TTree* tree = FindTree(f, cfg.tree);
  CHECK_THROWS_WITH_AS(TreeHeaders(*tree, cfg), doctest::Contains("branch Nope not in tree"), std::runtime_error);
}

TEST_CASE("FindTree rejects a missing tree and an empty name") {
  const std::string path = SampleFile(FreshDir("input_findtree"));
  TFile f(path.c_str(), "READ");
  CHECK(FindTree(f, "rTree") != nullptr);
  CHECK_THROWS_WITH_AS(FindTree(f, "nope"), doctest::Contains("tree 'nope' not found"), std::runtime_error);
  CHECK_THROWS_WITH_AS(FindTree(f, ""), doctest::Contains("input.tree is required"), std::runtime_error);
}

TEST_CASE("ReadFileList rejects a missing file") {
  const std::string path = FreshDir("input_nolist") + "/missing.list";
  CHECK_THROWS_WITH_AS(ReadFileList(path), doctest::Contains("cannot open file list"), std::runtime_error);
}

TEST_CASE("ReadFileList skips blank lines, comments and whitespace") {
  const std::string path =
      WriteText(FreshDir("input_list") + "/files.list", "a.root\n\n   \n# comment\n  b.root  \t\n\tc.root # note\r\nd.root\r\n");
  CHECK(ReadFileList(path) == std::vector<std::string>{"a.root", "b.root", "c.root", "d.root"});
}

TEST_CASE("EncodeFile rejects a file without Configuration") {
  const std::string dir = FreshDir("input_noconf");
  TreeSpec spec = SampleSpec();
  spec.with_configuration = false;
  const std::string in = dir + "/noconf.analysistree.root";
  WriteTree(in, spec);
  const Config cfg = SampleConfig("input_noconf", "  - {name: b, branch: SimEventHeader, field: b, edges: [0, 16]}\n");
  CHECK_THROWS_WITH_AS(EncodeFile(in, cfg, dir), doctest::Contains("no Configuration"), std::runtime_error);
}

TEST_CASE("EncodeFile accepts a field with only some values out of range") {
  const std::string dir = FreshDir("input_partial");
  const Config cfg = SampleConfig("input_partial", "  - {name: b, branch: SimEventHeader, field: b, edges: [0, 16]}\n");
  CHECK(EncodeTags(SampleFile(dir), cfg, dir) == std::vector<ULong64_t>{0, 1, 1, 1, 1, 2, 2, 1});
}

TEST_CASE("EncodeFile reads a header branch written without a trailing dot") {
  const std::string dir = FreshDir("input_plain_branch");
  const std::string path = dir + "/plain.analysistree.root";
  WriteHeaderFile(path, "Hdr", {-1.f, 0.5f, 1.5f, 3.f}, {0.f, 0.f, 0.f, 0.f});
  const Config cfg = SampleConfig("input_plain_branch", "  - {name: x, branch: Hdr, field: x, edges: [0, 1, 2]}\n");
  CHECK(EncodeTags(path, cfg, dir) == std::vector<ULong64_t>{0, 1, 2, 3});
}

TEST_CASE("EncodeFile tags the built-in field vtx_z") {
  const std::string dir = FreshDir("input_vtx_z");
  const std::string path = dir + "/vtx.analysistree.root";
  WriteHeaderFile(path, "Hdr.", {0.f, 0.f, 0.f, 0.f}, {-50.f, -5.f, 5.f, 50.f});
  const Config cfg = SampleConfig("input_vtx_z", R"(
  - {name: x, branch: Hdr, field: x, edges: [-1, 1]}
  - {name: z, branch: Hdr, field: vtx_z, edges: [-10, 0, 10]}
)");
  CHECK(EncodeTags(path, cfg, dir) == std::vector<ULong64_t>{100, 101, 102, 103});
}

TEST_CASE("EncodeFile puts infinite and too large float values into underflow and overflow") {
  const std::string dir = FreshDir("input_float_inf");
  const double inf = std::numeric_limits<double>::infinity();
  TreeSpec spec;
  spec.branches = {{"H", DetType::kEventHeader, {{"x", Types::kFloat, {inf, -inf, 1e39, -1e39, 0.5}}}}};
  const std::string path = dir + "/inf.analysistree.root";
  WriteTree(path, spec);
  const Config cfg = SampleConfig("input_float_inf", "  - {name: x, branch: H, field: x, edges: [0, 1, 2]}\n");
  CHECK(EncodeTags(path, cfg, dir) == std::vector<ULong64_t>{3, 0, 3, 0, 1});
}

TEST_CASE("EncodeFile writes an empty tag file for an input without events") {
  const std::string dir = FreshDir("input_empty");
  TreeSpec spec;
  spec.branches = {{"H", DetType::kEventHeader, {{"x", Types::kFloat, {}}}}};
  const std::string path = dir + "/empty.analysistree.root";
  WriteTree(path, spec);
  const Config cfg = SampleConfig("input_empty", "  - {name: x, branch: H, field: x, edges: [0, 1]}\n");
  const EncodeResult r = EncodeFile(path, cfg, dir);
  CHECK(r.events == 0);
  CHECK(ReadTags(r.output, "rTree").empty());
}

TEST_CASE("EncodeFile finds fields by name when files order them differently") {
  const std::string dir = FreshDir("input_field_order");
  const FieldSpec a{"a", Types::kFloat, {0.5, 1.5}};
  const FieldSpec c{"c", Types::kInteger, {2, 0}};
  TreeSpec ac;
  ac.branches = {{"H", DetType::kEventHeader, {a, c}}};
  TreeSpec ca;
  ca.branches = {{"H", DetType::kEventHeader, {c, a}}};
  const std::string ac_path = dir + "/ac.analysistree.root";
  const std::string ca_path = dir + "/ca.analysistree.root";
  WriteTree(ac_path, ac);
  WriteTree(ca_path, ca);
  const Config cfg = SampleConfig("input_field_order", R"(
  - {name: a, branch: H, field: a, edges: [0, 1, 2]}
  - {name: c, branch: H, field: c, edges: [0, 1, 2, 3]}
)");
  const std::vector<ULong64_t> expected{103, 201};
  CHECK(EncodeTags(ac_path, cfg, dir) == expected);
  CHECK(EncodeTags(ca_path, cfg, dir) == expected);
}

TEST_CASE("EncodeFile names a config branch written with a trailing dot") {
  const std::string msg = EncodeError("input_dotted_cfg", "  - {name: b, branch: SimEventHeader., field: b, edges: [0, 16]}\n");
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("tag 'b'"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("SimEventHeader."));
}

TEST_CASE("EncodeFile rejects fractional edges on an integer field") {
  const std::string msg = EncodeError("input_frac_int", "  - {name: mult, branch: RecEventHeader, field: M, edges: [0, 49.5, 100]}\n");
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("mult"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("integer"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("49.5 bins the same as 50"));
}

TEST_CASE("whole-number edges written as decimals on an integer field are accepted") {
  CHECK(EncodeError("input_whole_int", "  - {name: mult, branch: RecEventHeader, field: M, edges: [0, 50.0, 100]}\n").empty());
}

TEST_CASE("range+width that makes fractional edges on an integer field throws") {
  const std::string msg = EncodeError("input_frac_range", "  - {name: mult, branch: RecEventHeader, field: M, range: [0, 10], width: 2.5}\n");
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("tag 'mult'"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("2.5"));
}

TEST_CASE("EncodeFile rejects fractional edges on a bool field") {
  const std::string msg = EncodeError("input_frac_bool", "  - {name: trigger, branch: RecEventHeader, field: trig, edges: [0, 0.5, 1]}\n");
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("trigger"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("bool"));
}

TEST_CASE("EncodeFile rejects a field with every value out of range") {
  const std::string msg = EncodeError("input_allout", "  - {name: energy, branch: RecEventHeader, field: E, edges: [100, 200]}\n");
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("energy"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("-5"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("60"));
  CHECK(doctest::String(msg.c_str()) == doctest::Contains("range"));
}

TEST_CASE("the all-out-of-range error names the input and removes its tag file") {
  const std::string dir = FreshDir("input_allout_file");
  const std::string in = SampleFile(dir);
  const Config cfg = SampleConfig("input_allout_file", "  - {name: energy, branch: RecEventHeader, field: E, edges: [100, 200]}\n");
  CHECK_THROWS_WITH(EncodeFile(in, cfg, dir), doctest::Contains(in.c_str()));
  CHECK_FALSE(fs::exists(TagFilePath(dir, in)));
}

TEST_CASE("a field with only NaN values is out of range") {
  const std::string dir = FreshDir("input_all_nan");
  const std::string in = dir + "/nan.analysistree.root";
  TreeSpec spec;
  spec.branches = {{"H", DetType::kEventHeader, {{"x", Types::kFloat, {std::nan(""), std::nan("")}}}}};
  WriteTree(in, spec);
  const Config cfg = ReadConfig(WriteYaml("input_all_nan", "input: {tree: rTree}\ntags:\n  - {name: x, branch: H, field: x, edges: [0, 1]}\n"));
  CHECK_THROWS_WITH(EncodeFile(in, cfg, dir), doctest::Contains("no value is a finite number"));
}

TEST_CASE("one value inside the edges is enough") {
  CHECK(EncodeError("input_one_inside", "  - {name: energy, branch: RecEventHeader, field: E, edges: [55, 100]}\n").empty());
}
