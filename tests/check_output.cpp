// End-to-end check of one EventTagEncoder output file against its input.
//   check_output <config.yaml> <input.root> <output_dir>
// Verifies the tagged copy evtag.<input>, its Configuration, and the CSV rows for it.
// Exit code 0 = all checks passed; every failure is printed.
#define EVENTTAGGER_NO_MAIN
#include "../EventTagEncoder.cpp"

#include <cstdio>

using AnalysisTree::Types;

static int g_fail = 0;
#define EXPECT(cond, msg)                                                                     \
  do {                                                                                        \
    if (!(cond)) {                                                                            \
      ++g_fail;                                                                               \
      if (g_fail <= 20) std::cerr << "FAIL " << __LINE__ << ": " << msg << "\n";              \
    }                                                                                         \
  } while (0)

static std::vector<std::string> Split(const std::string& s, char d) {
  std::vector<std::string> out;
  std::string cur;
  std::istringstream is(s);
  while (std::getline(is, cur, d)) out.push_back(cur);
  if (!s.empty() && s.back() == d) out.emplace_back();
  return out;
}

int main(int argc, char** argv) {
  if (argc != 4) {
    std::cerr << "usage: check_output config.yaml input.root output_dir\n";
    return 2;
  }
  try {
    Config cfg = ReadConfig(argv[1]);
    const std::string in_path = argv[2];
    const fs::path out_dir = argv[3];
    const std::string out_name = "evtag." + fs::path(in_path).filename().string();
    const fs::path out_path = out_dir / out_name;
    const size_t ntag = cfg.tags.size();

    // ---------------- open both files
    TFile in(in_path.c_str(), "READ");
    TFile out(out_path.c_str(), "READ");
    if (in.IsZombie() || out.IsZombie()) throw std::runtime_error("cannot open input or output file");
    auto* in_conf = in.Get<Configuration>("Configuration");
    auto* out_conf = out.Get<Configuration>("Configuration");
    if (!in_conf || !out_conf) throw std::runtime_error("missing Configuration");
    TTree* tin = FindTree(in, cfg.tree);
    TTree* tout = out.Get<TTree>(tin->GetName());
    if (!tout) throw std::runtime_error("output tree missing");

    // ---------------- structure
    EXPECT(tout->GetEntries() == tin->GetEntries(), "entry count differs");
    for (auto* b : *tin->GetListOfBranches())
      EXPECT(tout->GetBranch(b->GetName()), "branch " << b->GetName() << " not copied");
    EXPECT(tout->GetBranch("EventTag."), "no EventTag. branch");
    EXPECT(tout->GetBranch("evtag"), "no evtag branch");
    EXPECT(tout->GetListOfBranches()->GetEntries() == tin->GetListOfBranches()->GetEntries() + 2,
           "expected exactly two new top-level branches");

    for (auto* obj : *in.GetListOfKeys()) {// every other top-level object copied
      const std::string k = obj->GetName();
      EXPECT(out.GetListOfKeys()->FindObject(k.c_str()), "top-level object " << k << " not copied");
    }

    const auto& tag_bc = out_conf->GetBranchConfig("EventTag");
    EXPECT(tag_bc.GetType() == DetType::kEventHeader, "EventTag is not an event header");
    for (const auto& b : in_conf->GetBranchConfigs())
      EXPECT(out_conf->GetBranchConfig(b.second.GetName()).GetType() == b.second.GetType(), "branch config " << b.second.GetName() << " lost");
    std::vector<int> out_ids;
    for (const auto& t : cfg.tags) {
      const std::string f = "evtag_" + t.name;
      EXPECT(tag_bc.HasField(f), "EventTag has no field " << f);
      EXPECT(tag_bc.GetFieldType(f) == Types::kInteger, f << " is not int");
      out_ids.push_back(tag_bc.GetFieldId(f));
    }

    // ---------------- per-event values: recompute bins from the input
    std::map<std::string, EventHeader*> headers;
    for (auto& t : cfg.tags) {
      const auto& bc = in_conf->GetBranchConfig(t.branch);
      t.type = bc.GetFieldType(t.field);
      t.field_id = bc.GetFieldId(t.field);
      if (!headers.count(t.branch)) {
        headers[t.branch] = nullptr;
        tin->SetBranchAddress(TreeBranchName(*tin, t.branch).c_str(), &headers[t.branch]);
      }
    }
    std::vector<int>* evtag = nullptr;
    EventHeader* tag_header = nullptr;
    tout->SetBranchStatus("*", false);
    tout->SetBranchStatus("evtag*", true);
    tout->SetBranchStatus("EventTag.*", true);
    tout->SetBranchAddress("evtag", &evtag);
    tout->SetBranchAddress("EventTag.", &tag_header);

    // independent check of the b tag (no Tag::Bin): uniform bins of width w from lo
    const Tag* tb = nullptr;
    for (const auto& t : cfg.tags)
      if (t.field == "b") tb = &t;

    const Long64_t n = tin->GetEntries();
    std::vector<std::vector<int>> expected(n);
    for (Long64_t i = 0; i < n; ++i) {
      tin->GetEntry(i);
      tout->GetEntry(i);
      EXPECT(evtag && evtag->size() == ntag, "entry " << i << ": evtag size " << (evtag ? evtag->size() : 0));
      if (!evtag || evtag->size() != ntag) continue;
      for (size_t k = 0; k < ntag; ++k) {
        const auto& t = cfg.tags[k];
        const int want = t.Bin(ReadField(*headers[t.branch], t));
        expected[i].push_back(want);
        EXPECT((*evtag)[k] == want, "entry " << i << " tag " << t.name << ": got " << (*evtag)[k] << " want " << want);
        EXPECT(tag_header->GetField<int>(out_ids[k]) == (*evtag)[k], "entry " << i << ": EventTag." << t.name << " != evtag");
        EXPECT((*evtag)[k] >= 0 && (*evtag)[k] <= int(t.edges.size()), "entry " << i << ": index out of range");
      }
      if (tb) {
        const double b = headers[tb->branch]->GetField<float>(tb->field_id);
        const double lo = tb->edges.front(), hi = tb->edges.back(), w = tb->edges[1] - tb->edges[0];
        const int want = b < lo ? 0 : b >= hi ? int(tb->edges.size()) : int(std::floor((b - lo) / w)) + 1;
        size_t kb = 0;
        while (&cfg.tags[kb] != tb) ++kb;
        EXPECT((*evtag)[kb] == want, "entry " << i << ": b=" << b << " gives " << (*evtag)[kb] << ", independent bin " << want);
      }
    }
    tin->ResetBranchAddresses();
    tout->ResetBranchAddresses();

    // ---------------- CSV
    std::ifstream csv(out_dir / cfg.csv);
    EXPECT(bool(csv), "CSV missing");
    std::string line;
    std::getline(csv, line);
    std::string header = "file,entry,evtag";
    for (const auto& t : cfg.tags) header += ",evtag_" + t.name;
    EXPECT(line == header, "CSV header '" << line << "' want '" << header << "'");
    Long64_t rows = 0;
    while (std::getline(csv, line)) {
      const auto col = Split(line, ',');
      if (col.empty() || col[0] != out_name) continue;// rows of other files
      EXPECT(col.size() == 3 + ntag, "CSV row has " << col.size() << " columns");
      if (col.size() != 3 + ntag) continue;
      const Long64_t entry = std::stoll(col[1]);
      EXPECT(entry == rows, "CSV entries not in order: " << entry << " at row " << rows);
      std::vector<std::string> packed;
      for (size_t p = 0; p + 1 < col[2].size(); p += 2) packed.push_back(std::to_string(std::stoi(col[2].substr(p, 2))));
      EXPECT(col[2].size() == 2 * ntag, "CSV evtag '" << col[2] << "' is not 2 digits per tag");
      EXPECT(packed.size() == ntag, "CSV evtag '" << col[2] << "' has wrong length");
      for (size_t k = 0; k < ntag && k < packed.size(); ++k) {
        EXPECT(packed[k] == col[3 + k], "CSV row " << entry << ": packed and column differ");
        if (entry >= 0 && entry < n && k < expected[entry].size())
          EXPECT(std::stoi(col[3 + k]) == expected[entry][k], "CSV row " << entry << " tag " << k << " differs from ROOT");
      }
      ++rows;
    }
    EXPECT(rows == n, "CSV has " << rows << " rows for " << out_name << ", tree has " << n);

    std::cout << "checked " << n << " entries, " << ntag << " tags: " << (g_fail ? "FAILED" : "OK") << "\n";
  } catch (const std::exception& e) {
    std::cerr << "check_output: " << e.what() << "\n";
    return 1;
  }
  return g_fail ? 1 : 0;
}
