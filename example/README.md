# EventTagger example: tagging CBM day-1 events

In this tutorial you tag 3000 simulated CBM events by impact parameter, STS multiplicity and reaction-plane angle, check in ROOT that every tag matches the values it was made from, and select events by tag. You use only what EventTagger and ROOT already provide: `EventTagCodec`, `run_evtag.C`, `EventTagViz`, `EventTagFilter` and ROOT friend trees. It takes about ten minutes; each command runs in a few seconds.

Everything you create while following along (data, config, tag files) stays out of git. Only this README and the plots in [`results/`](results) are tracked; [Results](#8-results) shows what you should get.

1. [Get the data](#1-get-the-data)
2. [Build and set up](#2-build-and-set-up)
3. [Write the config](#3-write-the-config)
4. [Tag the events](#4-tag-the-events)
5. [Read tags back and look at the bins](#5-read-tags-back-and-look-at-the-bins)
6. [Check every tag in ROOT](#6-check-every-tag-in-root)
7. [Select events by tag](#7-select-events-by-tag)
8. [Results](#8-results)
9. [Troubleshooting](#9-troubleshooting)

## 1. Get the data

The example uses three AnalysisTree files from the CBM day-1 simulation on the GSI lustre:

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

Each file holds 1000 events in the tree `aTree`, written by AnalysisTree v2.4.2. Put them in `EventTagger/example/data/`.

On a GSI machine that mounts `/lustre` (e.g. a Virgo submit node), link them:

```bash
AT=/lustre/cbm/data/sim/mc/urqmd_v4.0/jul25p2_v18.8.2_jan24p5/eb/geant3/auau/pbeam12agev/bmax6.71fm/day1/AT
mkdir -p EventTagger/example/data
ln -s $AT/0000{1,2,3}.analysistree.root EventTagger/example/data/
```

Anywhere else, copy them (about 180 MB each) over SSH through such a machine:

```bash
AT=/lustre/cbm/data/sim/mc/urqmd_v4.0/jul25p2_v18.8.2_jan24p5/eb/geant3/auau/pbeam12agev/bmax6.71fm/day1/AT
mkdir -p EventTagger/example/data
rsync -av --progress <user>@<gsi-host>:$AT/0000{1,2,3}.analysistree.root EventTagger/example/data/
```

## 2. Build and set up

Build EventTagger if you haven't yet (details in the [main README](../README.md#installation)):

```bash
cmake -S EventTagger -B EventTagger/build -DEVENTTAGGER_TESTS=OFF
cmake --build EventTagger/build -j
```

Run everything below from `EventTagger/example/`, with the EventTagger and AnalysisTree libraries on ROOT's paths:

```bash
cd EventTagger/example
source ../build/evtag_env.sh
```

An AnalysisTree file lists its branches and fields in `Configuration`. A tag axis names one branch and one field from this list:

```bash
root -l -b -q -e 'TFile f("data/00001.analysistree.root");
  auto c = f.Get<AnalysisTree::Configuration>("Configuration");
  c->GetBranchConfig("SimEventHeader").Print();
  c->GetBranchConfig("AnaEventHeader").Print();'
```

```
Branch SimEventHeader () consists of:
Floating fields:
1         b             fm, impact parameter
0         psi_RP        reaction plane orientation
...
Branch AnaEventHeader () consists of:
Integer fields:
0         M             total multiplicity in STS(+MVD)
...
```

The number in front of a field is its index in the header: `b` is `floats_[1]`, `psi_RP` is `floats_[0]`, `M` is `ints_[0]`. You need it only for ROOT expressions in [step 6](#6-check-every-tag-in-root).

## 3. Write the config

List the input files, then write the config:

```bash
ls data/*.analysistree.root > files.txt
cat > config.yaml <<'EOF'
input:
  tree: aTree
  filelist: files.txt
output:
  dir: out
tags:
  - {name: b,     branch: SimEventHeader, field: b,      range: [0, 7],                 width: 1}
  - {name: nSTS,  branch: AnaEventHeader, field: M,      range: [150, 650],             width: 25}
  - {name: phiRP, branch: SimEventHeader, field: psi_RP, range: [0, 6.283185307179586], width: 0.7853981633974483}
EOF
```

- **b**, the impact parameter: 7 bins of 1 fm over [0, 7).
- **nSTS**, the number of reconstructed STS tracks: 20 bins of 25 over [150, 650).
- **phiRP**, the reaction-plane angle: 8 bins of π/4 over [0, 2π).

On every axis bin 0 is underflow and bin N+1 overflow, so the real bins are 1..N. The tag of an event is two digits per axis in config order: `070503` means b bin 7, nSTS bin 5, phiRP bin 3. Stored as a number, that is `70503`.

## 4. Tag the events

```bash
../build/EventTagCodec encode -i config.yaml
```

```
Tagging data/00001.analysistree.root
  1000 events -> out/00001.evtag.root
Tagging data/00002.analysistree.root
  1000 events -> out/00002.evtag.root
Tagging data/00003.analysistree.root
  1000 events -> out/00003.evtag.root
```

Each input `<run>.analysistree.root` gets a tag file `out/<run>.evtag.root`: tree `evTree`, branch `evtag`, one entry per event in the input's order. ROOT prints streamer warnings while reading these files; they are harmless, see [Troubleshooting](#9-troubleshooting).

The same tags come out of the AnalysisTree task, through the macro that ships with EventTagger:

```bash
root -l -b -q '../macro/run_evtag.C("config.yaml", "files.txt", "out_task")'
```

```
EventTagTask: tagged 3000 events into 3 files in out_task
```

Friend one set of tag files to the other to compare them event by event:

```bash
root -l -b -q -e 'TChain codec("evTree"); codec.Add("out/*.evtag.root");
  TChain task("evTree");  task.Add("out_task/*.evtag.root");
  codec.AddFriend(&task, "task");
  printf("codec != task: %lld of %lld\n", codec.GetEntries("evtag != task.evtag"), codec.GetEntries());'
```

```
codec != task: 0 of 3000
```

Use the codec for tagging alone; use the task when the tagging should run inside your own AnalysisTree job.

## 5. Read tags back and look at the bins

`decode` turns a tag back into value ranges:

```bash
../build/EventTagCodec decode -i config.yaml 070503
```

```
tag 070503
  SimEventHeader.b       6 <= b < 7  (bin 7 of 7)
  AnaEventHeader.M       250 <= nSTS < 275  (bin 5 of 20)
  SimEventHeader.psi_RP  1.5707963267949 <= phiRP < 2.35619449019234  (bin 3 of 8)
```

`EventTagViz` draws each axis's values with its bin edges and bin numbers on top:

```bash
../build/EventTagViz -i config.yaml -o results
```

![Value distribution of each axis with its bins](results/evtag_viz.png)

Every value falls inside bins 1..N, so no event lands in underflow or overflow.

## 6. Check every tag in ROOT

Entry *i* of a tag file belongs to entry *i* of its input, so a ROOT friend lines them up. Start ROOT and type the lines below; they all run in this one session:

```bash
root -l -b
```

Chain the inputs and the tag files in the same order (both globs sort by name) and look at the first events:

```cpp
TChain at("aTree"); at.Add("data/*.analysistree.root");
TChain tags("evTree"); tags.Add("out/*.evtag.root");
at.AddFriend(&tags);
at.Scan("evtag:SimEventHeader.floats_[1]:AnaEventHeader.ints_[0]:SimEventHeader.floats_[0]", "", "col=06.0f:5.2f:3.0f:5.2f", 4);
```

```
*    Row   *  evtag * SimEv * Ana * SimEv *
*        0 * 070503 *  6.05 * 265 *  1.90 *
*        1 * 060501 *  5.69 * 273 *  0.21 *
*        2 * 050907 *  4.72 * 350 *  5.10 *
*        3 * 041104 *  3.51 * 421 *  2.42 *
```

Event 0: b = 6.05 fm is in b bin 7, M = 265 in nSTS bin 5, ψ_RP = 1.90 in phiRP bin 3, as decoded in step 5.

To check all 3000 events, count those whose bin differs from the bin computed from the value. For a `range` + `width` axis that bin is `int((value - low) / width) + 1`:

```cpp
at.GetEntries("int(evtag / 10000) != int(SimEventHeader.floats_[1]) + 1")                // b:     0
at.GetEntries("evtag / 100 % 100 != int((AnaEventHeader.ints_[0] - 150) / 25) + 1")       // nSTS:  0
at.GetEntries("evtag % 100 != int(SimEventHeader.floats_[0] / (TMath::Pi() / 4)) + 1")    // phiRP: 0
```

All three are 0. Change the last `+ 1` to `+ 2` and you get 3000, so the check does see a wrong bin. To see it, draw each value against its bin:

```cpp
gStyle->SetOptStat(0);
TH2D hb("hb", "b;b bin;b [fm]", 9, -0.5, 8.5, 70, 0, 7);
TH2D hn("hn", "nSTS;nSTS bin;M (STS tracks)", 22, -0.5, 21.5, 100, 150, 650);
TH2D hp("hp", "phiRP;phiRP bin;#psi_{RP} [rad]", 10, -0.5, 9.5, 64, 0, 6.2832);
TCanvas c("c", "", 1500, 450); c.Divide(3, 1);
c.cd(1); at.Draw("SimEventHeader.floats_[1]:int(evtag / 10000)>>hb", "", "colz");
c.cd(2); at.Draw("AnaEventHeader.ints_[0]:evtag / 100 % 100>>hn", "", "colz");
c.cd(3); at.Draw("SimEventHeader.floats_[0]:evtag % 100>>hp", "", "colz");
c.SaveAs("results/values_vs_bins.png");
```

![Each value against the bin its tag names](results/values_vs_bins.png)

Each bin is one step of the staircase and holds exactly the values between its edges.

Three things to know when you write such expressions:

- Use `int(...)`, not `Int_t(...)`: `TTreeFormula` doesn't know `Int_t`.
- `/` divides in floating point and `%` binds more loosely than `/`, so `evtag / 100 % 100` is `int(evtag / 100) % 100`, the middle axis. The first axis needs `int(evtag / 10000)`.
- If your own event loop switches branches off with `at.SetBranchStatus("*", false)`, switch the tag back on after `AddFriend`: `at.SetBranchStatus("evtag", true)`. Otherwise every tag reads as 0.

## 7. Select events by tag

`EventTagFilter` lists the events whose tag is at most a distance from a given tag, counted in bins (the distance between two tags is the Euclidean distance of their bin numbers):

```bash
../build/EventTagFilter -i config.yaml -t 050803 -d 1
```

```
out/00001.evtag.root  38  050903  1
out/00001.evtag.root  50  050703  1
out/00001.evtag.root  53  060803  1
...
95 events within distance 1 of 050803
```

Each line is the tag file, the entry, the tag and the squared distance. With `-d 0` you get only the tag itself, 22 events; in the ROOT session of step 6, `at.GetEntries("evtag == 50803")` counts the same 22.

In your own AnalysisTree task, select events the same way with `TagSelection` and `AddTagFriend`, described in the [main README](../README.md#filtering).

## 8. Results

On runs 00001–00003 (3000 events) you should get:

| Check | Result |
|-------|--------|
| events tagged, codec and task | 3000 in 3 files, about 1 s for the codec, 3.7 µs per event for the task |
| codec tags != task tags | 0 |
| b, nSTS, phiRP bin != bin from the value | 0, 0, 0 |
| events in underflow or overflow | 0 |
| events near `050803` at distance 0, 1, 2 | 22, 95, 338 |
| value ranges | b ∈ [0.28, 6.71] fm, M ∈ [186, 637], ψ_RP ∈ [0.003, 6.282] rad |

The plots are [`results/evtag_viz.png`](results/evtag_viz.png) (step 5) and [`results/values_vs_bins.png`](results/values_vs_bins.png) (step 6).

## 9. Troubleshooting

- **`TStreamerInfo` warnings, `Register StreamerInfo ... on non-empty slot`.** The files were written with AnalysisTree v2.4.2, whose `EventHeader` has another layout than the AnalysisTree built here. The values are still read correctly; step 6 shows every bin matches.
- **`tree 'aTree' not found`, or a branch or field not found.** Other productions use other names, e.g. older ones have the tree `rTree` and `RecEventHeader` instead of `AnaEventHeader`. Look them up as in [step 2](#2-build-and-set-up) and change `input.tree` and `branch:` in the config.
- **`no tag file ...`.** Tag files are found by run name: `out/<run>.evtag.root` for `<run>.analysistree.root`. Run step 4 with the same `files.txt` first.
