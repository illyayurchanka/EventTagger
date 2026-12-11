# EventTagger validation: a tutorial

In this tutorial you tag 3000 simulated CBM events twice, with two configs, and then check with a ROOT macro that every tag agrees with the AnalysisTree values it was made from. You need about ten minutes; the run itself takes a few seconds.

1. [Get the data](#1-get-the-data)
2. [Build EventTagger](#2-build-eventtagger)
3. [Run the whole validation](#3-run-the-whole-validation)
4. [The same, step by step](#4-the-same-step-by-step)
5. [What the macro checks](#5-what-the-macro-checks)
6. [Why phiRP comes first: the `% 100` arithmetic](#6-why-phirp-comes-first-the--100-arithmetic)
7. [Result on this data](#7-result-on-this-data)
8. [Troubleshooting](#8-troubleshooting)

## 1. Get the data

The validation runs on three AnalysisTree files from the CBM day-1 simulation on the GSI lustre:

```
/lustre/cbm/data/sim/mc/urqmd_v4.0/jul25p2_v18.8.2_jan24p5/eb/geant3/auau/pbeam12agev/bmax6.71fm/day1/AT/
```

| Path part                 | Meaning |
|---------------------------|---------|
| `urqmd_v4.0`              | event generator UrQMD 4.0 |
| `jul25p2_v18.8.2_jan24p5` | software: CbmRoot jul25p2, FairRoot v18.8.2, FairSoft jan24p5 |
| `eb`                      | event-by-event simulation |
| `geant3`                  | transport with GEANT3 |
| `auau`, `pbeam12agev`     | Au+Au, beam momentum 12 AGeV/c |
| `bmax6.71fm`              | impact parameter b ≤ 6.71 fm |
| `day1`                    | CBM day-1 detector setup |
| `AT/`                     | AnalysisTree files, one per run |

Each file holds 1000 events in the tree `aTree`, written by AnalysisTree v2.4.2. The validation reads three branches: `AnaEventHeader` (reconstructed event, e.g. the STS track multiplicity `M`), `SimEventHeader` (MC truth, e.g. the reaction-plane angle `psi_RP` and the impact parameter `b`) and `VtxTracks` (reconstructed tracks).

Put the files in `validation/data/`. Git ignores them (`*.root`).

On a GSI machine that mounts `/lustre` (e.g. a Virgo submit node), link them:

```bash
AT=/lustre/cbm/data/sim/mc/urqmd_v4.0/jul25p2_v18.8.2_jan24p5/eb/geant3/auau/pbeam12agev/bmax6.71fm/day1/AT
mkdir -p EventTagger/validation/data
ln -s $AT/0000{1,2,3}.analysistree.root EventTagger/validation/data/
```

Anywhere else, copy them (about 180 MB each) over SSH through such a machine:

```bash
AT=/lustre/cbm/data/sim/mc/urqmd_v4.0/jul25p2_v18.8.2_jan24p5/eb/geant3/auau/pbeam12agev/bmax6.71fm/day1/AT
mkdir -p EventTagger/validation/data
rsync -av --progress <user>@<gsi-host>:$AT/0000{1,2,3}.analysistree.root EventTagger/validation/data/
```

Check:

```bash
ls EventTagger/validation/data
#   00001.analysistree.root  00002.analysistree.root  00003.analysistree.root
```

The validation uses every `*.analysistree.root` in the folder, so you can add more runs the same way.

## 2. Build EventTagger

If you haven't yet (details in the [main README](../README.md#installation)):

```bash
cmake -S EventTagger -B EventTagger/build -DEVENTTAGGER_TESTS=OFF
cmake --build EventTagger/build -j
```

## 3. Run the whole validation

From the workspace folder (the one holding `EventTagger/`):

```bash
EventTagger/validation/run_validation.sh
```

It builds what it needs, tags the data with both configs, runs the ROOT macro and prints the report:

```
== 1. file list: 3 files from .../EventTagger/validation/data
== 2. build
== 3. encode first.yaml
   Tagging .../validation/data/00001.analysistree.root
     1000 events -> .../validation/out/first/00001.evtag.root
   ...
== 4. encode second.yaml
   ...
== 5. ROOT validation (log: .../validation/out/validate.log)
input 00001: entries AT 1000, first 1000, second 1000
input 00002: entries AT 1000, first 1000, second 1000
input 00003: entries AT 1000, first 1000, second 1000
second tag order: phiRP (element 0, most significant), nSTS (element 1)
================ EventTagger consistency validation (3000 events, 3 files) ================
tag layout: one ULong64_t evtag per event, 2 decimal digits per tag, first tag most significant
  first = nSTS,  second = phiRP*100 + nSTS

checks (must be 0):
  tag file entries != AT file entries                 : 0
  first != second % 100                               : 0
  phiRP != second % 1e4 / 1e2                         : 0
  first != nSTS element of second (config order)      : 0
  nSTS category != Bin(AnaEventHeader.M)              : 0
  phiRP category != Bin(SimEventHeader.psi_RP)        : 0
  tag file is not exactly one tree with one evtag     : 0
  ParseTag(FormatTag(evtag)) != evtag                 : 0
  AnaEventHeader.M != number of VtxTracks             : 0
info:
  events in an underflow/overflow category            : 0
plots: .../validation/out/nsts_vs_category.{pdf,png}, .../validation/out/phirp_vs_category.{pdf,png}
VALIDATION PASSED
```

The script exits with 0 only if every check is 0. Other folders: `run_validation.sh [DATA_DIR] [OUT_DIR]` (defaults `validation/data`, `validation/out`).

Everything lands in `validation/out/` (git-ignored):

| Output                                   | What it is |
|------------------------------------------|------------|
| `files.txt`                              | the input file list |
| `first/<run>.evtag.root`                 | tags from `first.yaml`, one file per input |
| `second/<run>.evtag.root`                | tags from `second.yaml` |
| `nsts_vs_category.{pdf,png}`             | `AnaEventHeader.M` vs the nSTS category of `first` |
| `phirp_vs_category.{pdf,png}`            | `SimEventHeader.psi_RP` vs the phiRP category of `second` |
| `first.encoder.log`, `second.encoder.log`, `validate.log` | full logs |

Both plots should be a staircase along the dashed line, which goes through the bin centres: every event's value lies inside the bin its tag names.

## 4. The same, step by step

Run these from `EventTagger/validation/`, with the EventTagger and AnalysisTree libraries on ROOT's paths:

```bash
cd EventTagger/validation
source ../build/evtag_env.sh
```

### 4.1 Look at the input

An AnalysisTree file describes its branches in `Configuration`. Print the two event headers:

```bash
root -l -b -q -e 'TFile f("data/00001.analysistree.root");
  auto c = f.Get<AnalysisTree::Configuration>("Configuration");
  c->GetBranchConfig("AnaEventHeader").Print();
  c->GetBranchConfig("SimEventHeader").Print();'
```

```
Branch AnaEventHeader () consists of:
Integer fields:
Id        Name         Info
0         M            total multiplicity in STS(+MVD)
...
Floating fields:
7         centrality_tracks    centrality, %
...
Branch SimEventHeader () consists of:
Floating fields:
1         b             fm, impact parameter
0         psi_RP        reaction plane orientation
...
```

A tag axis names a branch and a field from this list. The id is where the value sits in the header (`ints_[0]` for `M`, `floats_[0]` for `psi_RP`); you need it only for `TTree::Draw` in step 4.5.

### 4.2 The two configs

`first.yaml` tags one quantity, the STS multiplicity:

```yaml
input:
  tree: aTree
output:
  dir: out/first
tags:
  - {name: nSTS, branch: AnaEventHeader, field: M, range: [150, 650], width: 25}
```

`second.yaml` adds the reaction-plane angle in front of it, with the same nSTS binning:

```yaml
tags:
  - {name: phiRP, branch: SimEventHeader, field: psi_RP, range: [0, 6.283185307179586], width: 0.20943951023931953}
  - {name: nSTS,  branch: AnaEventHeader, field: M,      range: [150, 650], width: 25}
```

- nSTS: `M` lies in [186, 637] in these 3000 events, so [150, 650] in 20 bins of 25 has no underflow or overflow.
- phiRP: `psi_RP` is uniform in [0, 2π); 30 bins of 2π/30.

Bin 0 is underflow and bin N+1 overflow, so nSTS uses bins 1..20 and phiRP bins 1..30. Why phiRP is listed first: [section 6](#6-why-phirp-comes-first-the--100-arithmetic).

### 4.3 Encode

```bash
mkdir -p out
ls data/*.analysistree.root > out/files.txt
../build/EventTagCodec encode -i first.yaml  -f out/files.txt -o out/first  2> out/first.encoder.log
../build/EventTagCodec encode -i second.yaml -f out/files.txt -o out/second 2> out/second.encoder.log
```

```
Tagging data/00001.analysistree.root
  1000 events -> out/first/00001.evtag.root
...
```

Each input `<run>.analysistree.root` gets a tag file `<run>.evtag.root`: tree `evTree`, branch `evtag` (`ULong64_t`), one entry per event in the input's order. The logs hold ROOT's streamer warnings, see [Troubleshooting](#8-troubleshooting).

### 4.4 Read a tag back

A tag is two digits per axis, in config order. The first event of run 00001 has tag `1005` in `second`:

```bash
../build/EventTagCodec decode -i second.yaml 1005
```

```
tag 1005
  SimEventHeader.psi_RP  1.88495559215388 <= phiRP < 2.0943951023932  (bin 10 of 30)
  AnaEventHeader.M       250 <= nSTS < 275  (bin 5 of 20)
```

### 4.5 Friend the tags to the AnalysisTree in ROOT

Entry *i* of a tag file belongs to entry *i* of its input, so a ROOT friend lines them up. Chain the inputs and the tag files in the same order (both globs sort by name):

```bash
root -l -b -q -e 'TChain at("aTree");   at.Add("data/*.analysistree.root");
  TChain tag("evTree"); tag.Add("out/second/*.evtag.root");
  at.AddFriend(&tag);
  at.Scan("evtag:evtag / 100 % 100:SimEventHeader.floats_[0]:evtag % 100:AnaEventHeader.ints_[0]", "", "colsize=12", 5);'
```

```
*    Row   *        evtag * evtag / 100  * SimEventHead *  evtag % 100 * AnaEventHead *
*        0 *         1005 *           10 * 1.8996115922 *            5 *          265 *
*        1 *          205 *            2 * 0.2102309763 *            5 *          273 *
*        2 *         2509 *           25 * 5.0967679023 *            9 *          350 *
*        3 *         1211 *           12 * 2.4157104492 *           11 *          421 *
*        4 *         1815 *           18 * 3.6021289825 *           15 *          501 *
```

Event 0: ψ_RP = 1.90 is in phiRP bin 10, M = 265 in nSTS bin 5, as decoded in 4.4. Selections work the same way, e.g. `at.GetEntries("evtag % 100 == 20")` counts the events with 625 ≤ M < 650 (2 here).

Three things to watch for:

- In a `Draw`/`Scan` expression `%` binds more loosely than `/`: `evtag % 10000 / 100` means `evtag % 100` there. Write the phiRP category as `evtag / 100 % 100`.
- Friend without an alias, or with a neutral one such as `tags`. With the alias `second`, `Scan` reads wrong values.
- In your own event loop, if you switch branches off with `at.SetBranchStatus("*", false)`, switch the tag back on through the AT chain, after `AddFriend`: `at.SetBranchStatus("evtag", true)`. Otherwise every tag reads as 0.

### 4.6 Run the checks

```bash
root -l -b -q 'validate_evtag.C("out/files.txt", "out/first", "out/second", "first.yaml", "second.yaml", "out")'
```

`validate_evtag.C` chains the inputs and both sets of tag files as in 4.5, recomputes every bin from the AnalysisTree value, and prints the report from step 3.

## 5. What the macro checks

All counts are per event unless noted, and all must be 0:

1. **Tag file entries != AT file entries** (per file): each tag file has one entry per event of its input.
2. **`first != second % 100`**: the nSTS digits of `second` equal `first`.
3. **`phiRP != second % 1e4 / 1e2`**: the phiRP digits of `second` are where the formula expects them.
4. **`first !=` nSTS element of `second`**: the same as 2, but the element is located from the config order (`BinOf`) instead of a fixed formula.
5. **nSTS category `!= Bin(AnaEventHeader.M)`** and **phiRP category `!= Bin(SimEventHeader.psi_RP)`**: each bin is recomputed with `TagAxis::Bin` from the value read through the friend.
6. **Tag file layout**: each tag file holds exactly one key, the tree, and the tree exactly one branch, `evtag`.
7. **`ParseTag(FormatTag(evtag)) != evtag`**: tag → text → tag is lossless.
8. **`AnaEventHeader.M !=` number of `VtxTracks`**: `M` really is the number of reconstructed STS tracks. This also shows the values are read correctly despite the streamer warnings.

For information, it also counts events in an underflow or overflow category.

## 6. Why phiRP comes first: the `% 100` arithmetic

The tag puts the first axis in the most significant digits, so for `second`:

```
second = phiRP * 100 + nSTS        e.g. phiRP bin 10, nSTS bin 5 -> 1005
second % 100         =  5 = nSTS  = first
second % 1e4 / 1e2   = 10 = phiRP
```

Checks 2 and 3 use these two formulas, and they hold only if nSTS is the last axis and phiRP the one before it. With nSTS listed first, the formulas would swap the two categories; the right extraction would then be `nSTS = second / 100` and `phiRP = second % 100`. In general, bin k of an n-axis tag is `(evtag / 100^(n-1-k)) % 100`, which is what `BinOf(evtag, n, k)` computes and what checks 4 and 5 use.

## 7. Result on this data

All checks are 0 for the 3000 events of runs 00001–00003, with no events in underflow or overflow. The ranges are M ∈ [186, 637], ψ_RP ∈ [0.003, 6.282] rad, b ∈ [0.28, 6.71] fm.

Negative test: with a `second` config that lists nSTS first, checks 2 and 3 report 2909 mismatches each, so they do catch a wrong layout. In the other 91 events both bins happen to be equal. Checks 4 and 5 locate the bins from the config order and stay at 0.

## 8. Troubleshooting

- **`TStreamerInfo` warnings, `Register StreamerInfo ... on non-empty slot`.** The files were written with AnalysisTree v2.4.2, whose `EventHeader::vtx_pos_` has another layout than the AnalysisTree built here. The values are still read correctly (check 8 passes). `run_validation.sh` sends the warnings to the logs.
- **`data folder not found` or `no *.analysistree.root`.** Do [step 1](#1-get-the-data), or pass the folder: `run_validation.sh /path/to/folder`.
- **`tree 'aTree' not found`, or a branch/field not found.** Other productions use other names, e.g. older ones have the tree `rTree` and `RecEventHeader` instead of `AnaEventHeader`. Look them up as in [4.1](#41-look-at-the-input) and change `input.tree` and `branch:` in both configs. The macro expects `first` = {nSTS} and `second` = {phiRP, nSTS} with the same nSTS binning, nSTS an integer field and phiRP a float field.

## Files

| File                | Purpose |
|---------------------|---------|
| `first.yaml`        | config 1: nSTS (`AnaEventHeader.M`), 20 bins over [150, 650] |
| `second.yaml`       | config 2: phiRP (`SimEventHeader.psi_RP`, 30 bins over [0, 2π)), then nSTS as in config 1 |
| `run_validation.sh` | driver: file list → build → encode twice → ROOT macro |
| `validate_evtag.C`  | ROOT macro: friends the tag files to the AnalysisTree chain, runs the checks, draws the plots |
| `data/`             | input AnalysisTree files (not in git, see step 1) |
| `out/`              | output (git-ignored) |
