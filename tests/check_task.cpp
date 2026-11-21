// Checks the output of EventTagTask (run by macro/run_evtag.C through the TaskManager) against
// the input files (ctest label "task"):
//   check_task <config.yaml> <file list> <output_dir>
// For every event of every input file (in list order = entry order of the merged output):
// the bins recomputed from the input values (ReadField + EncodeValues) must equal the
// evtag_<name> fields of the output's EventTag branch, and that tag must survive
// FormatTag -> ParseTag -> Decode with each input value inside its decoded interval.
// Exit code 0 = all checks passed; every failure is printed (the first 20).
#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "EventTagConfig.hpp"
#include "EventTagDecode.hpp"
#include "EventTagEncode.hpp"
#include "EventTagFormat.hpp"
#include "EventTagInput.hpp"

using AnalysisTree::Configuration;
using AnalysisTree::EventHeader;

static int g_fail = 0;
#define EXPECT(cond, msg)                                                        \
  do {                                                                           \
    if (!(cond) && ++g_fail <= 20) std::cerr << "FAIL " << msg << "\n";          \
  } while (0)

int main(int argc, char** argv) {
  if (argc != 4) {
    std::cerr << "usage: check_task config.yaml files.txt output_dir\n";
    return 2;
  }
  try {
    Config cfg = ReadConfig(argv[1]);
    const auto files = ReadFileList(argv[2]);
    const std::string out_path = (std::filesystem::path(argv[3]) / "evtag.analysistree.root").string();
    const size_t ntag = cfg.tags.size();

    // ---------------- output: EventTag branch with one int field per tag
    TFile out(out_path.c_str(), "READ");
    if (out.IsZombie()) throw std::runtime_error("cannot open " + out_path);
    auto* out_conf = out.Get<Configuration>("Configuration");
    if (!out_conf) throw std::runtime_error("no Configuration in " + out_path);
    const auto& tag_bc = out_conf->GetBranchConfig("EventTag");
    EXPECT(tag_bc.GetType() == AnalysisTree::DetType::kEventHeader, "EventTag is not an event header");
    std::vector<int> out_ids;
    for (const auto& t : cfg.tags) {
      const std::string f = "evtag_" + t.name;
      if (!tag_bc.HasField(f)) throw std::runtime_error("EventTag has no field " + f);
      EXPECT(tag_bc.GetFieldType(f) == AnalysisTree::Types::kInteger, f << " is not an int field");
      out_ids.push_back(tag_bc.GetFieldId(f));
    }
    TTree* out_tree = FindTree(out, cfg.tree);
    out_tree->SetBranchStatus("*", false);
    out_tree->SetBranchStatus("EventTag.*", true);
    EventHeader* out_hdr = nullptr;
    if (out_tree->SetBranchAddress("EventTag.", &out_hdr) < 0) throw std::runtime_error("no EventTag. branch in " + out_path);

    // ---------------- inputs, in order
    Long64_t entry = 0, under = 0, over = 0;
    for (const auto& path : files) {
      TFile in(path.c_str(), "READ");
      if (in.IsZombie()) throw std::runtime_error("cannot open " + path);
      auto* in_conf = in.Get<Configuration>("Configuration");
      if (!in_conf) throw std::runtime_error("no Configuration in " + path);
      TTree* tree = FindTree(in, cfg.tree);
      ResolveFields(cfg, *in_conf);
      std::map<std::string, EventHeader*> headers;
      AttachHeaders(*tree, cfg, headers);

      for (Long64_t i = 0; i < tree->GetEntries(); ++i, ++entry) {
        tree->GetEntry(i);
        if (entry >= out_tree->GetEntries()) break;// counted below
        out_tree->GetEntry(entry);

        std::vector<double> values(ntag);
        for (size_t k = 0; k < ntag; ++k) values[k] = ReadField(*headers[cfg.tags[k].branch], cfg.tags[k]);
        const std::vector<int> expected = EncodeValues(cfg, values);
        std::vector<int> got(ntag);
        for (size_t k = 0; k < ntag; ++k) got[k] = out_hdr->GetField<int>(out_ids[k]);
        EXPECT(got == expected, "entry " << entry << ": EventTag " << FormatTag(got) << ", recomputed " << FormatTag(expected));

        const std::vector<int> parsed = ParseTag(FormatTag(got));
        EXPECT(parsed == got, "entry " << entry << ": FormatTag/ParseTag changed " << FormatTag(got));
        const auto dec = Decode(cfg, parsed);
        for (size_t k = 0; k < ntag; ++k) {
          const double x = values[k];
          const bool ok = std::isnan(x) ? dec[k].overflow : (dec[k].lo <= x && x < dec[k].hi);
          EXPECT(ok, "entry " << entry << " " << cfg.tags[k].name << "=" << x << " not in [" << dec[k].lo << ", "
                              << dec[k].hi << ")");
          under += dec[k].underflow;
          over += dec[k].overflow;
        }
      }
      tree->ResetBranchAddresses();
    }
    EXPECT(entry == out_tree->GetEntries(), "output has " << out_tree->GetEntries() << " entries, inputs " << entry);
    out_tree->ResetBranchAddresses();
    std::cout << "check_task: " << entry << " events from " << files.size() << " files, " << ntag << " tags ("
              << under << " underflow, " << over << " overflow values): " << (g_fail ? "FAILED" : "OK") << "\n";
  } catch (const std::exception& e) {
    std::cerr << "check_task: " << e.what() << "\n";
    return 1;
  }
  return g_fail ? 1 : 0;
}
