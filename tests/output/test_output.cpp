#include "doctest.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <TFile.h>
#include <TKey.h>
#include <TLeaf.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "TestFiles.hpp"
#include "TestTree.hpp"
#include "config/EventTagConfig.hpp"
#include "output/EventTagOutput.hpp"
#include "tag/EventTagLayout.hpp"

namespace fs = std::filesystem;

namespace {
Config SampleConfig(const std::string& name) {
  return ReadConfig(WriteYaml(name, R"(
input: {tree: rTree}
tags:
  - {name: b, branch: SimEventHeader, field: b, range: [0, 16], width: 2}
  - {name: M, branch: RecEventHeader, field: M, edges: [0, 50, 100, 400, 1000]}
)"));
}

std::string SampleInput(const std::string& dir) {
  const std::string path = dir + "/sample.analysistree.root";
  WriteTree(path, SampleSpec());
  return path;
}

std::string RegularFile(const std::string& dir) { return WriteText(dir + "/regular.txt", "x"); }
}

TEST_CASE("TagFileWriter::Open into a missing or unwritable directory throws cannot create") {
  const std::string dir = FreshDir("output_open_bad");
  const std::string blocker = RegularFile(dir);
  TagFileWriter w;
  CHECK_THROWS_WITH_AS(w.Open(blocker + "/tags.root", "rTree"), doctest::Contains("cannot create"), std::runtime_error);
  CHECK_FALSE(w.IsOpen());
  CHECK_THROWS_WITH_AS(w.Open(dir + "/missing/tags.root", "rTree"), doctest::Contains("cannot create"),
                       std::runtime_error);
  CHECK_FALSE(w.IsOpen());

  const fs::path locked = fs::path(dir) / "locked";
  fs::create_directories(locked);
  fs::permissions(locked, fs::perms::owner_read | fs::perms::owner_exec);
  CHECK_THROWS_WITH_AS(w.Open((locked / "tags.root").string(), "rTree"), doctest::Contains("cannot create"),
                       std::runtime_error);
  fs::permissions(locked, fs::perms::owner_all);
}

TEST_CASE("EncodeFile throws on an unreadable input") {
  const std::string dir = FreshDir("output_encode_bad_input");
  const Config cfg = SampleConfig("output_encode_bad_input");
  const std::string missing = "cannot open " + dir + "/missing.root";
  CHECK_THROWS_WITH_AS(EncodeFile(dir + "/missing.root", cfg, dir), doctest::Contains(missing.c_str()), std::runtime_error);
  const std::string regular = RegularFile(dir);
  const std::string not_root = "cannot open " + regular;
  CHECK_THROWS_WITH_AS(EncodeFile(regular, cfg, dir), doctest::Contains(not_root.c_str()), std::runtime_error);
}

TEST_CASE("EncodeFile throws on a damaged basket") {
  const std::string dir = FreshDir("output_encode_damaged");
  std::vector<double> x;
  for (int i = 0; i < 200000; ++i) x.push_back(i % 3 + 0.5);
  TreeSpec spec;
  spec.branches = {{"H", AnalysisTree::DetType::kEventHeader, {{"x", AnalysisTree::Types::kFloat, x}}}};
  const std::string in = dir + "/damaged.analysistree.root";
  WriteTree(in, spec);
  {
    std::fstream f(in, std::ios::in | std::ios::out | std::ios::binary);
    f.seekp(static_cast<std::streamoff>(fs::file_size(in) * 2 / 5));
    const std::string junk(4000, '\x5a');
    f.write(junk.data(), static_cast<std::streamsize>(junk.size()));
  }
  const Config cfg = ReadConfig(
      WriteYaml("output_encode_damaged", "input: {tree: rTree}\ntags:\n  - {name: x, branch: H, field: x, edges: [0, 1, 2, 3]}\n"));
  CHECK_THROWS_WITH_AS(EncodeFile(in, cfg, dir), doctest::Contains("cannot read entry"), std::runtime_error);
}

TEST_CASE("EncodeFile throws on an input without Configuration") {
  const std::string dir = FreshDir("output_encode_noconf");
  TreeSpec spec = SampleSpec();
  spec.with_configuration = false;
  const std::string in = dir + "/noconf.root";
  WriteTree(in, spec);
  CHECK_THROWS_WITH_AS(EncodeFile(in, SampleConfig("output_encode_noconf"), dir), doctest::Contains("Configuration"),
                       std::runtime_error);
}

TEST_CASE("EncodeFile throws when the input tree name differs from the config") {
  const std::string dir = FreshDir("output_encode_tree_name");
  TreeSpec spec = SampleSpec();
  spec.tree = "aTree";
  const std::string in = dir + "/other.root";
  WriteTree(in, spec);
  CHECK_THROWS_WITH_AS(EncodeFile(in, SampleConfig("output_encode_tree_name"), dir), doctest::Contains("rTree"),
                       std::runtime_error);
}

TEST_CASE("EncodeFile throws when out_dir cannot be written") {
  const std::string dir = FreshDir("output_encode_bad_out");
  const std::string in = SampleInput(dir);
  CHECK_THROWS_WITH_AS(EncodeFile(in, SampleConfig("output_encode_bad_out"), RegularFile(dir)),
                       doctest::Contains("cannot create"), std::runtime_error);
}

TEST_CASE("Fill before Open throws") {
  TagFileWriter w;
  CHECK_THROWS_AS(w.Fill(1), std::runtime_error);
}

TEST_CASE("Fill after Close throws") {
  const std::string dir = FreshDir("output_fill_after_close");
  TagFileWriter w;
  w.Open(dir + "/tags.root", "rTree");
  w.Close();
  CHECK_THROWS_AS(w.Fill(1), std::runtime_error);
}

TEST_CASE("TagFilePath puts evtag.<input filename> inside out_dir") {
  CHECK(TagFilePath("out", "/data/run/a.analysistree.root") == (fs::path("out") / "evtag.a.analysistree.root").string());
  CHECK(TagFilePath("/tmp/o", "a.root") == (fs::path("/tmp/o") / "evtag.a.root").string());
  CHECK(TagFilePath("/tmp/o", "../x/y/b.root") == (fs::path("/tmp/o") / "evtag.b.root").string());
}

TEST_CASE("CheckTagFilePaths throws on two inputs with the same file name and names both") {
  CHECK_NOTHROW(CheckTagFilePaths("out", {"/d1/a.root", "/d1/b.root", "/d2/c.root"}));
  CHECK_THROWS_AS(CheckTagFilePaths("out", {"/d1/a.root", "/d2/b.root", "/d2/a.root"}), std::runtime_error);
  CHECK_THROWS_WITH(CheckTagFilePaths("out", {"/d1/a.root", "/d2/a.root"}),
                    doctest::Contains("/d1/a.root and /d2/a.root"));
  CHECK_THROWS_WITH(CheckTagFilePaths("out", {"/d1/a.root", "/d1/a.root"}), doctest::Contains("evtag.a.root"));
}

TEST_CASE("TagFileWriter reports IsOpen, Path and Entries") {
  const std::string dir = FreshDir("output_writer_state");
  const std::string path = dir + "/tags.root";
  TagFileWriter w;
  CHECK_FALSE(w.IsOpen());
  CHECK(w.Entries() == 0);
  w.Open(path, "rTree");
  CHECK(w.IsOpen());
  CHECK(w.Path() == path);
  CHECK(w.Entries() == 0);
  w.Fill(5);
  w.Fill(7);
  CHECK(w.Entries() == 2);
  w.Close();
  CHECK_FALSE(w.IsOpen());
  CHECK(w.Entries() == 0);
  CHECK(ReadTags(path, "rTree") == std::vector<ULong64_t>{5, 7});
}

TEST_CASE("Open on an open writer closes the first file") {
  const std::string dir = FreshDir("output_reopen");
  TagFileWriter w;
  w.Open(dir + "/first.root", "rTree");
  w.Fill(11);
  w.Fill(12);
  w.Open(dir + "/second.root", "rTree");
  CHECK(w.Path() == dir + "/second.root");
  CHECK(w.Entries() == 0);
  w.Fill(21);
  w.Close();
  CHECK(ReadTags(dir + "/first.root", "rTree") == std::vector<ULong64_t>{11, 12});
  CHECK(ReadTags(dir + "/second.root", "rTree") == std::vector<ULong64_t>{21});
}

TEST_CASE("Close twice and destroying without Close still write the file") {
  const std::string dir = FreshDir("output_close");
  {
    TagFileWriter w;
    w.Open(dir + "/twice.root", "rTree");
    w.Fill(3);
    w.Close();
    CHECK_NOTHROW(w.Close());
  }
  CHECK(ReadTags(dir + "/twice.root", "rTree") == std::vector<ULong64_t>{3});
  {
    TagFileWriter w;
    w.Open(dir + "/dtor.root", "rTree");
    w.Fill(4);
    w.Fill(5);
  }
  CHECK(ReadTags(dir + "/dtor.root", "rTree") == std::vector<ULong64_t>{4, 5});
}

TEST_CASE("the tag file holds one tree named like the config tree with one ULong64_t branch evtag") {
  const std::string dir = FreshDir("output_layout");
  const EncodeResult r = EncodeFile(SampleInput(dir), SampleConfig("output_layout"), dir);
  TFile f(r.output.c_str(), "READ");
  REQUIRE_FALSE(f.IsZombie());
  REQUIRE(f.GetListOfKeys()->GetEntries() == 1);
  auto* key = static_cast<TKey*>(f.GetListOfKeys()->At(0));
  CHECK(std::string(key->GetClassName()) == "TTree");
  CHECK(std::string(key->GetName()) == "rTree");
  auto* tree = f.Get<TTree>("rTree");
  REQUIRE(tree);
  REQUIRE(tree->GetListOfBranches()->GetEntries() == 1);
  auto* leaf = tree->GetLeaf(kTagBranch);
  REQUIRE(leaf);
  CHECK(std::string(leaf->GetTypeName()) == "ULong64_t");
}

TEST_CASE("EncodeFile output is a friend of the input tree") {
  const std::string dir = FreshDir("output_friend");
  const std::string in = SampleInput(dir);
  const Config cfg = SampleConfig("output_friend");
  fs::create_directories(dir + "/tags");
  const EncodeResult r = EncodeFile(in, cfg, dir + "/tags");
  CHECK(r.output == TagFilePath(dir + "/tags", in));

  TFile f(in.c_str(), "READ");
  auto* tree = f.Get<TTree>("rTree");
  REQUIRE(tree);
  CHECK(r.events == tree->GetEntries());
  REQUIRE(tree->AddFriend("tags=rTree", r.output.c_str()));
  CHECK(tree->GetFriend("tags")->GetEntries() == tree->GetEntries());

  auto* conf = f.Get<AnalysisTree::Configuration>("Configuration");
  REQUIRE(conf);
  const int b_id = conf->GetBranchConfig("SimEventHeader").GetFieldId("b");
  auto* header = new AnalysisTree::EventHeader();
  ULong64_t tag = 0;
  REQUIRE(tree->SetBranchAddress("SimEventHeader.", &header) >= 0);
  REQUIRE(tree->SetBranchAddress(kTagBranch, &tag) >= 0);
  for (Long64_t i = 0; i < tree->GetEntries(); ++i) {
    tree->GetEntry(i);
    const float b = header->GetField<float>(b_id);
    CHECK(BinOf(tag, cfg.axes.size(), 0) == cfg.axes[0].Bin(b));
  }
  tree->ResetBranchAddresses();
  delete header;
}
