#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include <TFile.h>
#include <TKey.h>
#include <TLeaf.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>

#include "config/EventTagConfig.hpp"
#include "decode/EventTagDecode.hpp"
#include "encode/EventTagEncode.hpp"
#include "format/EventTagFormat.hpp"
#include "input/EventTagInput.hpp"
#include "output/EventTagOutput.hpp"
#include "tag/EventTagLayout.hpp"

static int g_fail = 0;
#define EXPECT(cond, msg)                                                        \
  do {                                                                           \
    if (!(cond) && ++g_fail <= 20) std::cerr << "FAIL " << msg << "\n";          \
  } while (0)

struct TagFile {
  std::unique_ptr<TFile> file;
  TTree* tree{nullptr};
  ULong64_t tag{0};
};

static std::unique_ptr<TagFile> OpenTagFile(const std::string& path, const Config& cfg, Long64_t entries) {
  auto p = std::make_unique<TagFile>();
  TagFile& tf = *p;
  tf.file.reset(TFile::Open(path.c_str(), "READ"));
  if (!tf.file || tf.file->IsZombie()) throw std::runtime_error("cannot open " + path);
  const auto* keys = tf.file->GetListOfKeys();
  EXPECT(keys->GetEntries() == 1, path << ": " << keys->GetEntries() << " keys, expected 1");
  for (auto* o : *keys) {
    auto* key = static_cast<TKey*>(o);
    EXPECT(key->GetName() == cfg.tree && std::string(key->GetClassName()) == "TTree",
           path << ": unexpected key " << key->GetName() << " (" << key->GetClassName() << ")");
  }
  tf.tree = FindTree(*tf.file, cfg.tree);
  const auto* branches = tf.tree->GetListOfBranches();
  EXPECT(branches->GetEntries() == 1 && tf.tree->GetBranch(kTagBranch), path << ": expected exactly the branch evtag");
  const auto* leaf = tf.tree->GetLeaf(kTagBranch);
  EXPECT(leaf && std::string(leaf->GetTypeName()) == "ULong64_t", path << ": evtag is not a ULong64_t leaf");
  EXPECT(tf.tree->GetEntries() == entries, path << ": " << tf.tree->GetEntries() << " entries, input has " << entries);
  if (tf.tree->SetBranchAddress(kTagBranch, &tf.tag) < 0) throw std::runtime_error(path + ": cannot read evtag");
  return p;
}

int main(int argc, char** argv) {
  if (argc != 4 && argc != 5) {
    std::cerr << "usage: check_task config.yaml files.txt task_output_dir [encoder_output_dir]\n";
    return 2;
  }
  try {
    Config cfg = ReadConfig(argv[1]);
    const auto files = ReadFileList(argv[2]);
    const std::string task_dir = argv[3];
    const bool compare = argc == 5;
    const std::size_t n_axes = cfg.axes.size();

    Long64_t total = 0, under = 0, over = 0;
    for (const auto& path : files) {
      TFile in(path.c_str(), "READ");
      if (in.IsZombie()) throw std::runtime_error("cannot open " + path);
      auto* in_conf = in.Get<AnalysisTree::Configuration>("Configuration");
      if (!in_conf) throw std::runtime_error("no Configuration in " + path);
      TTree* tree = FindTree(in, cfg.tree);
      ResolveFields(cfg, *in_conf);
      const Long64_t n = tree->GetEntries();

      const auto task = OpenTagFile(TagFilePath(task_dir, path), cfg, n);
      const auto enc = compare ? OpenTagFile(TagFilePath(argv[4], path), cfg, n) : nullptr;
      if (task->tree->GetEntries() != n || (enc && enc->tree->GetEntries() != n)) continue;

      const TreeHeaders headers(*tree, cfg);
      const AxisHeaders& h = headers.ByAxis();
      for (Long64_t i = 0; i < n; ++i, ++total) {
        tree->GetEntry(i);
        task->tree->GetEntry(i);
        const ULong64_t expected = Encode(cfg, [&h](const TagAxis& a, std::size_t k) { return ReadField(*h[k], a); });
        EXPECT(task->tag == expected, path << " entry " << i << ": evtag " << task->tag << ", recomputed " << expected);
        if (compare) {
          enc->tree->GetEntry(i);
          EXPECT(enc->tag == task->tag, path << " entry " << i << ": encoder " << enc->tag << ", task " << task->tag);
        }
        EXPECT(ParseTag(cfg, FormatTag(cfg, task->tag)) == task->tag, path << " entry " << i << ": FormatTag/ParseTag changed " << task->tag);
        for (std::size_t k = 0; k < n_axes; ++k) {
          const double x = ReadField(*h[k], cfg.axes[k]);
          const DecodedBin d = DecodeBin(cfg.axes[k], BinOf(task->tag, cfg.axes.size(), k));
          const bool ok = std::isnan(x) ? d.overflow : (d.lo <= x && x < d.hi);
          EXPECT(ok, path << " entry " << i << " " << cfg.axes[k].name << "=" << x << " not in [" << d.lo << ", " << d.hi << ")");
          under += d.underflow;
          over += d.overflow;
        }
      }
    }
    std::cout << "check_task: " << total << " events from " << files.size() << " files, " << n_axes << " tags (" << under
              << " underflow, " << over << " overflow values)" << (compare ? ", encoder == task" : "") << ": "
              << (g_fail ? "FAILED" : "OK") << "\n";
  } catch (const std::exception& e) {
    std::cerr << "check_task: " << e.what() << "\n";
    return 1;
  }
  return g_fail ? 1 : 0;
}
