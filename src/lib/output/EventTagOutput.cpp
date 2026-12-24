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
#include <TList.h>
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
      "evtag: one ULong64_t per event, 2 decimal digits per axis, first axis in the most significant digits",
      "bin 0 = underflow, 1..N = bins, N+1 = overflow or NaN", ""};
  for (const Row& row : rows) {
    std::ostringstream line;
    for (std::size_t c = 0; c + 1 < row.size(); ++c)
      line << (right[c] ? std::right : std::left) << std::setw(static_cast<int>(width[c])) << row[c] << "  ";
    line << row.back();
    lines.push_back(line.str());
  }

  std::string norms = kNormLine;
  for (const TagAxis& a : cfg.axes) norms += " " + Show(a.norm);
  lines.push_back("");
  lines.push_back(norms);
  return lines;
}

void WriteReadMe(TDirectory& dir, const Config& cfg) {
  TMacro readme(kReadMe, "how to read evtag");
  for (const std::string& line : ReadMeLines(cfg)) readme.AddLine(line.c_str());
  dir.WriteObject(&readme, kReadMe);
}

std::vector<double> ReadNorms(const std::string& tag_file) {
  const std::unique_ptr<TFile> file(TFile::Open(tag_file.c_str(), "READ"));
  if (!file || file->IsZombie()) throw std::runtime_error("cannot open " + tag_file);
  const std::unique_ptr<TMacro> readme(file->Get<TMacro>(kReadMe));
  if (!readme) throw std::runtime_error("no " + std::string(kReadMe) + " in " + tag_file + ": encode again");

  const std::string prefix = kNormLine;
  const TList* lines = readme->GetListOfLines();
  const std::string last = lines && lines->Last() ? lines->Last()->GetName() : "";
  std::vector<double> norms;
  if (last.rfind(prefix, 0) == 0) {
    std::istringstream values(last.substr(prefix.size()));
    for (double norm = 0; values >> norm;) norms.push_back(norm);
  }
  if (norms.empty())
    throw std::runtime_error("no norms in the " + std::string(kReadMe) + " of " + tag_file + ": encode again");
  return norms;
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
