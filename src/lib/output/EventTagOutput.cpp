#include "output/EventTagOutput.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <sstream>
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

namespace {

std::string FullPath(const std::string& path) {
  return path.find("://") == std::string::npos ? fs::weakly_canonical(path).string() : path;
}

}

std::string RunName(const std::string& in_path) {
  const std::string name = fs::path(in_path).filename().string();
  return name.substr(0, name.find('.'));
}

std::string TagFilePath(const std::string& out_dir, const std::string& in_path) {
  return (fs::path(out_dir) / (RunName(in_path) + ".evtag.root")).string();
}

std::vector<std::string> ReadMeLines(const Config& cfg, const std::string& in_path) {
  using Row = std::array<std::string, 7>;
  const std::array<bool, 7> right = {false, false, true, true, true, false, false};
  std::vector<Row> rows = {{"axis", "branch.field", "from", "to", "bins", "bin =", "edges"}};
  const int n = static_cast<int>(cfg.axes.size());
  for (int k = 0; k < n; ++k) {
    const TagAxis& a = cfg.axes[k];
    std::string edges;
    for (double e : a.edges) edges += (edges.empty() ? "" : " ") + Show(e);
    const ULong64_t divisor = Pow10(kDigitsPerAxis * (n - 1 - k));
    rows.push_back({a.name, a.branch + "." + a.field, Show(a.edges.front()), Show(a.edges.back()),
                    std::to_string(a.edges.size() - 1),
                    divisor == 1 ? "evtag%100" : "evtag/" + std::to_string(divisor) + "%100", edges});
  }

  std::array<std::size_t, 7> width{};
  for (const Row& row : rows)
    for (std::size_t c = 0; c < row.size(); ++c) width[c] = std::max(width[c], row[c].size());

  std::vector<std::string> lines = {
      "input: " + FullPath(in_path), "",
      "evtag: one ULong64_t per event, 2 decimal digits per axis, first axis in the most significant digits",
      "bin 0 = underflow, 1..N = bins, N+1 = overflow or NaN", ""};
  for (const Row& row : rows) {
    std::ostringstream line;
    for (std::size_t c = 0; c + 1 < row.size(); ++c)
      line << (right[c] ? std::right : std::left) << std::setw(static_cast<int>(width[c])) << row[c] << "  ";
    line << row.back();
    lines.push_back(line.str());
  }

  std::string norms = "norm per axis:";
  for (const TagAxis& a : cfg.axes) norms += " " + Show(a.norm);
  lines.push_back("");
  lines.push_back(norms);
  return lines;
}

void WriteReadMe(TDirectory& dir, const Config& cfg, const std::string& in_path) {
  TMacro readme(kReadMe, "how to read evtag");
  for (const std::string& line : ReadMeLines(cfg, in_path)) readme.AddLine(line.c_str());
  dir.WriteObject(&readme, kReadMe);
}

std::vector<double> Norms(const Config& cfg) {
  std::vector<double> norms;
  for (const TagAxis& a : cfg.axes) norms.push_back(a.norm);
  return norms;
}

void WriteNorms(TDirectory& dir, const Config& cfg) {
  const std::vector<double> norms = Norms(cfg);
  dir.WriteObject(&norms, kNorm);
}

std::vector<double> ReadNorms(TDirectory& tag_file) {
  const std::unique_ptr<std::vector<double>> norms(tag_file.Get<std::vector<double>>(kNorm));
  if (!norms)
    throw std::runtime_error("no " + std::string(kNorm) + " in " + tag_file.GetName() + ", encode it again");
  return *norms;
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
  WriteNorms(out, cfg);
  WriteReadMe(out, cfg, in_path);
  return n;
}
