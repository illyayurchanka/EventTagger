#include "output/EventTagOutput.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include <TDirectory.h>
#include <TFile.h>
#include <TMacro.h>
#include <TTree.h>

#include "codec/EventTagCodec.hpp"
#include "input/EventTagInput.hpp"
#include "tag/EventTagLayout.hpp"

namespace fs = std::filesystem;

std::string RunName(const std::string& in_path) {
  const std::string name = fs::path(in_path).filename().string();
  return name.substr(0, name.find('.'));
}

std::string TagFilePath(const std::string& out_dir, const std::string& in_path) {
  return (fs::path(out_dir) / (RunName(in_path) + ".evtag.root")).string();
}

std::vector<std::string> ReadMeLines(const Config& cfg) {
  std::vector<std::string> lines = {
      "evtag: one ULong64_t per event, 2 decimal digits per axis, first axis in the most significant digits",
      "bin 0 = underflow, 1..N = bins, N+1 = overflow or NaN"};
  const int n = static_cast<int>(cfg.axes.size());
  for (int k = 0; k < n; ++k) {
    const TagAxis& a = cfg.axes[k];
    std::string edges;
    for (double e : a.edges) edges += " " + Show(e);
    const ULong64_t divisor = Pow10(kDigitsPerAxis * (n - 1 - k));
    const std::string bin = divisor == 1 ? "evtag%100" : "evtag/" + std::to_string(divisor) + "%100";
    lines.push_back(a.name + ": " + a.branch + "." + a.field + " from " + Show(a.edges.front()) + " to " +
                    Show(a.edges.back()) + ", " + std::to_string(a.edges.size() - 1) + " bins, edges" + edges +
                    ", bin = " + bin);
  }
  return lines;
}

void WriteReadMe(TDirectory& dir, const Config& cfg) {
  TMacro readme(kReadMe, "how to read evtag");
  for (const std::string& line : ReadMeLines(cfg)) readme.AddLine(line.c_str());
  dir.WriteObject(&readme, kReadMe);
}

Long64_t EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir) {
  const InputFile in(in_path, cfg);
  TTree& tree = in.Tree();

  const std::string out_path = TagFilePath(out_dir, in_path);
  TFile out(out_path.c_str(), "RECREATE");
  if (out.IsZombie()) throw std::runtime_error("cannot create " + out_path);
  auto* tags = new TTree(kTagTree, "event tags");
  ULong64_t tag = 0;
  tags->Branch(kTagBranch, &tag, "evtag/l");

  const Long64_t n = tree.GetEntries();
  for (Long64_t i = 0; i < n; ++i) {
    if (tree.GetEntry(i) <= 0) throw std::runtime_error("cannot read entry " + std::to_string(i) + " of " + in_path);
    tag = Encode(in.Resolved(), ReadValues(in.Headers(), in.Resolved()));
    tags->Fill();
  }
  out.Write();
  WriteReadMe(out, cfg);
  return n;
}
