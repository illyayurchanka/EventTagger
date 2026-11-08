// Writes tiny AnalysisTree-like files for the error-path and no-dot tests.
//   make_fixtures <dir>
// creates
//   nodot.root    Configuration + tree "rTree" with event header branch "Hdr" (no trailing dot), 5 events, x = 0.5 .. 4.5
//   noconf.root   tree "rTree" with branch "Hdr." but no Configuration
//   twotrees.root Configuration + two trees "rTree" and "aTree"
#include <filesystem>
#include <iostream>
#include <string>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

using namespace AnalysisTree;
namespace fs = std::filesystem;

static void Write(const fs::path& path, const std::string& branch, bool with_conf, int ntrees) {
  BranchConfig bc("Hdr", DetType::kEventHeader, "test header");
  bc.AddField<float>("x", "test value");
  bc.AddField<int>("k", "test int");
  const int x_id = bc.GetFieldId("x"), k_id = bc.GetFieldId("k");

  TFile f(path.c_str(), "RECREATE");
  for (int t = 0; t < ntrees; ++t) {
    auto* h = new EventHeader(bc.GetId(), bc);
    auto* tree = new TTree(t == 0 ? "rTree" : "aTree", "test tree");
    tree->Branch(branch.c_str(), "AnalysisTree::EventHeader", &h);
    for (int i = 0; i < 5; ++i) {
      h->SetField(float(i + 0.5), x_id);
      h->SetField(int(i), k_id);
      tree->Fill();
    }
    tree->Write();
    delete h;
  }
  if (with_conf) {
    Configuration conf("Configuration");
    conf.AddBranchConfig(bc);
    conf.Write("Configuration");
  }
  f.Close();
}

int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "usage: make_fixtures <dir>\n";
    return 2;
  }
  const fs::path dir = argv[1];
  fs::create_directories(dir);
  Write(dir / "nodot.root", "Hdr", true, 1);
  Write(dir / "noconf.root", "Hdr.", false, 1);
  Write(dir / "twotrees.root", "Hdr.", true, 2);
  std::cout << "fixtures written to " << dir << "\n";
  return 0;
}
