#include "doctest.h"

#include <cmath>
#include <memory>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>

#include "TestFiles.hpp"
#include "TestTree.hpp"
#include "config/EventTagConfig.hpp"
#include "output/EventTagOutput.hpp"

TEST_CASE("WriteTree writes the sample tree with its Configuration") {
  const std::string dir = FreshDir("common");
  const TreeSpec spec = SampleSpec();
  const std::string path = dir + "/sample.analysistree.root";
  REQUIRE(WriteTree(path, spec) == 8);

  TFile f(path.c_str(), "READ");
  REQUIRE_FALSE(f.IsZombie());
  auto* tree = f.Get<TTree>("rTree");
  REQUIRE(tree);
  CHECK(tree->GetEntries() == 8);
  auto* conf = f.Get<AnalysisTree::Configuration>("Configuration");
  REQUIRE(conf);
  CHECK(conf->GetBranchConfig("SimEventHeader").HasField("b"));
  CHECK(conf->GetBranchConfig("RecEventHeader").GetFieldType("trig") == AnalysisTree::Types::kBool);
  CHECK(conf->GetBranchConfig("SimParticles").GetType() == AnalysisTree::DetType::kParticle);
}

TEST_CASE("WriteTree without Configuration and with unequal fields") {
  const std::string dir = FreshDir("common_bad");
  TreeSpec spec = SampleSpec();
  spec.with_configuration = false;
  const std::string path = dir + "/noconf.root";
  WriteTree(path, spec);
  TFile f(path.c_str(), "READ");
  CHECK_FALSE(f.Get<AnalysisTree::Configuration>("Configuration"));

  spec.branches[0].fields[0].values.pop_back();
  CHECK_THROWS(WriteTree(dir + "/unequal.root", spec));
}

TEST_CASE("ReadTags reads back what TagFileWriter wrote") {
  const std::string dir = FreshDir("common_tags");
  TagFileWriter w;
  w.Open(dir + "/tags.root", "rTree");
  w.Fill(70401);
  w.Fill(0);
  w.Close();
  CHECK(ReadTags(dir + "/tags.root", "rTree") == std::vector<ULong64_t>{70401, 0});
}

TEST_CASE("the sample tree is readable by EncodeFile") {
  const std::string dir = FreshDir("common_encode");
  const std::string in = dir + "/sample.analysistree.root";
  WriteTree(in, SampleSpec());
  const Config cfg = ReadConfig(WriteYaml("common_encode", R"(
input: {tree: rTree}
tags:
  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], width: 2}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}
  - {name: trig, branch: RecEventHeader, field: trig, edges: [0, 1, 2]}
)"));
  const EncodeResult r = EncodeFile(in, cfg, dir);
  CHECK(r.events == 8);
  CHECK(ReadTags(r.output, "rTree") ==
        std::vector<ULong64_t>{101, 10102, 10201, 20202, 80301, 90302, 90501, 40502});
}
