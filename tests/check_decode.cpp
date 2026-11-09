// End-to-end round trip on real data: decode the evtag branch that EventTagEncoder wrote and
// check that every event's original field value (read from the input file) lies in the
// decoded interval.
//   check_decode <config.toml> <input.root> <output_dir>
// Exit code 0 = all checks passed.
#define EVENTTAGGER_NO_MAIN
#include "../EventTagEncoder.cpp"
#define EVENTTAGDECODER_NO_MAIN
#include "../EventTagDecoder.cpp"

int main(int argc, char** argv) {
  if (argc != 4) {
    std::cerr << "usage: check_decode config.toml input.root output_dir\n";
    return 2;
  }
  int fail = 0;
  try {
    Config cfg = ReadConfig(argv[1]);
    const std::string in_path = argv[2];
    const fs::path out_path = fs::path(argv[3]) / ("evtag." + fs::path(in_path).filename().string());

    // original values
    TFile in(in_path.c_str(), "READ");
    if (in.IsZombie()) throw std::runtime_error("cannot open " + in_path);
    auto* conf = in.Get<Configuration>("Configuration");
    if (!conf) throw std::runtime_error("no Configuration in " + in_path);
    TTree* tree = FindTree(in, cfg.tree);
    ResolveFields(cfg, *conf);
    std::map<std::string, EventHeader*> headers;
    AttachHeaders(*tree, cfg, headers);

    // tags written by the encoder
    TFile out(out_path.c_str(), "READ");
    if (out.IsZombie()) throw std::runtime_error("cannot open " + out_path.string());
    TTree* out_tree = FindTree(out, cfg.tree);
    out_tree->SetBranchStatus("*", false);
    out_tree->SetBranchStatus("evtag", true);
    std::vector<int>* evtag = nullptr;
    if (out_tree->SetBranchAddress("evtag", &evtag) < 0) throw std::runtime_error("no evtag branch in " + out_path.string());

    if (out_tree->GetEntries() != tree->GetEntries()) {
      ++fail;
      std::cerr << "FAIL output has " << out_tree->GetEntries() << " entries, input has " << tree->GetEntries() << "\n";
    }
    const Long64_t n = std::min(tree->GetEntries(), out_tree->GetEntries());
    for (Long64_t entry = 0; entry < n; ++entry) {
      tree->GetEntry(entry);
      out_tree->GetEntry(entry);
      const auto dec = Decode(cfg, *evtag);
      for (size_t k = 0; k < dec.size(); ++k) {
        const auto& t = cfg.tags[k];
        const double x = ReadField(*headers[t.branch], t);
        const bool ok = std::isnan(x) ? dec[k].overflow : (dec[k].lo <= x && x < dec[k].hi);
        if (!ok && ++fail <= 20)
          std::cerr << "FAIL entry " << entry << " " << t.name << "=" << x << " not in [" << dec[k].lo << ", " << dec[k].hi << ")\n";
      }
    }
    tree->ResetBranchAddresses();
    out_tree->ResetBranchAddresses();
    std::cout << "decoded " << n << " entries, " << cfg.tags.size() << " tags: " << (fail ? "FAILED" : "OK") << "\n";
  } catch (const std::exception& e) {
    std::cerr << "check_decode: " << e.what() << "\n";
    return 1;
  }
  return fail ? 1 : 0;
}
