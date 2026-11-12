// End-to-end check of an EventTagTask run (macro/run_evtag.C) on one input file.
//   check_task <config.yaml> <input.root> <output_dir>
// Verifies <output_dir>/evtag.analysistree.root (all input branches + EventTag., values recomputed
// from the input) and the CSV rows. Exit code 0 = all checks passed; every failure is printed.
#include <filesystem>
#include <iostream>
#include <map>
#include <sstream>

#include "../EventTagCommon.hpp"

namespace fs = std::filesystem;
using namespace AnalysisTree;

static int g_fail = 0;
#define EXPECT(cond, msg)                                                        \
  do {                                                                           \
    if (!(cond)) {                                                               \
      ++g_fail;                                                                  \
      if (g_fail <= 20) std::cerr << "FAIL " << __LINE__ << ": " << msg << "\n"; \
    }                                                                            \
  } while (0)

int main(int argc, char** argv) {
  if (argc != 4) {
    std::cerr << "usage: check_task config.yaml input.root output_dir\n";
    return 2;
  }
  try {
    Config cfg = ReadConfig(argv[1]);
    const fs::path out_dir = argv[3];
    TFile in(argv[2], "READ");
    TFile out((out_dir / "evtag.analysistree.root").c_str(), "READ");
    if (in.IsZombie() || out.IsZombie()) throw std::runtime_error("cannot open input or output file");
    auto* in_conf = in.Get<Configuration>("Configuration");
    auto* out_conf = out.Get<Configuration>("Configuration");
    if (!in_conf || !out_conf) throw std::runtime_error("missing Configuration");
    TTree* tin = FindTree(in, cfg.tree);
    TTree* tout = FindTree(out, cfg.tree);// the macro keeps the input tree name

    EXPECT(tout->GetEntries() == tin->GetEntries(), "entry count differs");
    for (auto* b : *tin->GetListOfBranches())
      EXPECT(tout->GetBranch(b->GetName()), "branch " << b->GetName() << " not copied");
    EXPECT(tout->GetBranch("EventTag."), "no EventTag. branch");
    EXPECT(tout->GetListOfBranches()->GetEntries() == tin->GetListOfBranches()->GetEntries() + 1, "expected exactly one new branch");
    for (const auto& b : in_conf->GetBranchConfigs())
      EXPECT(out_conf->GetBranchConfig(b.second.GetName()).GetType() == b.second.GetType(), "branch config " << b.second.GetName() << " lost");

    const auto& tag_bc = out_conf->GetBranchConfig("EventTag");
    EXPECT(tag_bc.GetType() == DetType::kEventHeader, "EventTag is not an event header");
    std::vector<int> out_ids;
    for (const auto& t : cfg.tags) {
      EXPECT(tag_bc.HasField("evtag_" + t.name), "EventTag has no field evtag_" << t.name);
      out_ids.push_back(tag_bc.GetFieldId("evtag_" + t.name));
    }

    // recompute every tag from the input
    ResolveFields(cfg, *in_conf);
    std::map<std::string, EventHeader*> headers;
    AttachHeaders(*tin, cfg, headers);
    EventHeader* tag_header = nullptr;
    tout->SetBranchStatus("*", false);
    tout->SetBranchStatus("EventTag.*", true);
    tout->SetBranchAddress("EventTag.", &tag_header);

    const Long64_t n = tin->GetEntries();
    std::vector<std::string> expected(n);
    for (Long64_t i = 0; i < n; ++i) {
      tin->GetEntry(i);
      tout->GetEntry(i);
      std::vector<int> want;
      for (size_t k = 0; k < cfg.tags.size(); ++k) {
        const auto& t = cfg.tags[k];
        want.push_back(t.Bin(ReadField(*headers[t.branch], t)));
        const int got = tag_header->GetField<int>(out_ids[k]);
        EXPECT(got == want.back(), "entry " << i << " tag " << t.name << ": got " << got << " want " << want.back());
      }
      expected[i] = FormatTag(want);
    }
    tin->ResetBranchAddresses();
    tout->ResetBranchAddresses();

    // CSV: header, one row per event, same tags as the ROOT file
    std::ifstream csv(out_dir / cfg.csv);
    EXPECT(bool(csv), "CSV missing");
    std::string line;
    std::getline(csv, line);
    EXPECT(line == CsvHeader(cfg), "CSV header '" << line << "'");
    Long64_t rows = 0;
    while (std::getline(csv, line)) {
      std::istringstream is(line);
      std::string file, entry, tag;
      std::getline(is, file, ',');
      std::getline(is, entry, ',');
      std::getline(is, tag, ',');
      EXPECT(file == "evtag.analysistree.root", "CSV row " << rows << ": file '" << file << "'");
      EXPECT(entry == std::to_string(rows), "CSV row " << rows << ": entry " << entry);
      if (rows < n) EXPECT(tag == expected[rows], "CSV row " << rows << ": tag " << tag << " want " << expected[rows]);
      ++rows;
    }
    EXPECT(rows == n, "CSV has " << rows << " rows, tree has " << n);

    std::cout << "checked " << n << " entries, " << cfg.tags.size() << " tags: " << (g_fail ? "FAILED" : "OK") << "\n";
  } catch (const std::exception& e) {
    std::cerr << "check_task: " << e.what() << "\n";
    return 1;
  }
  return g_fail ? 1 : 0;
}
