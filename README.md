# EventTagger

Tags every event of [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree) files with one number built from binned event-header fields. How it works: [project.md](project.md).

## Installation

### 1. Prerequisites

- C++17 compiler, [CMake](https://gitlab.kitware.com/cmake/cmake) ≥ 3.16
- [ROOT](https://github.com/root-project/root) 6, built with C++17 or newer
- yaml-cpp built by [cbmanalysistools](https://git.cbm.gsi.de/physics/cbmanalysistools)
- [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree)
- Python 3 + pytest, only for the tests

### 2. EventTagger

```bash
git clone https://git.cbm.gsi.de/i.yurchanka/eventtagger.git EventTagger
cd EventTagger
cmake -S . -B build -DEVENTTAGGER_TESTS=OFF
cmake --build build -j
```

If cmake can't find a dependency, point it there:

- AnalysisTree somewhere else: `-DAnalysisTree_DIR=/path/to/AT/install/lib/cmake/AnalysisTree`
- yaml-cpp from cbmanalysistools: `-DCMAKE_PREFIX_PATH=/path/to/cbmanalysistools/build/external/install`

Leave out `-DEVENTTAGGER_TESTS=OFF` once the Python environment from [Tests](#tests) exists.

Options: `-DEVENTTAGGER_BUILD_TASK=OFF` (no `EventTagTask`), `-DEVENTTAGGER_BUILD_APPS=OFF` (library only), `-DEVENTTAGGER_TESTS=OFF`.

### 3. Check

```bash
build/EventTagCodec --help
```

The programs work straight from `build/`. Your own ROOT macros need one more step, see [AnalysisTree task](#analysistree-task).

### 4. Install (optional)

To use EventTagger outside the source tree, or from another CMake project:

```bash
cmake --install build --prefix ~/opt/eventtagger
```

Programs go to `bin/`, libraries to `lib/`, headers to `include/EventTagger/`, `evtag_env.sh` to `share/EventTagger/`. Another CMake project can then use `find_package(EventTagger)` with `-DEventTagger_DIR=~/opt/eventtagger/lib/cmake/EventTagger` and link `EventTagger::EventTag`.

## Tests

The tests are Python (pytest) and call the C++ library through PyROOT, so they need the Python that ROOT was built for, plus pytest. Make that environment once, before configuring:

```bash
uv venv --system-site-packages --python $(which python3) .venv
uv pip install pytest
```

Without a `.venv`, cmake uses `python3`; it stops with a hint if that Python can't import ROOT and pytest. If uv answers "Broken Python installation" (Homebrew Python on macOS 26.2 links an old system `libexpat`), put `DYLD_LIBRARY_PATH=/opt/homebrew/opt/expat/lib` in front of both uv commands.

Then run them all with `ctest --test-dir build --output-on-failure`, or one file with `cd tests && ../.venv/bin/python -m pytest test_config.py`. To use another Python, pass `-DEVENTTAGGER_PYTHON=/path/to/python` to cmake.

## Config

```yaml
input:
  filelist: files.txt          # one AnalysisTree file per line
  tree: rTree
output:
  dir: evtag_out
tags:
  - {name: b,        branch: SimEventHeader, field: b,      range: [0.0, 16.0], width: 2.0}
  - {name: psi,      branch: SimEventHeader, field: psi_RP, edges: [0.0, 1.5708, 3.1416, 4.7124, 6.2832]}
  - {name: STS_Mull, branch: RecEventHeader, field: M,      edges: [0, 50, 100, 200, 400, 1000]}
```

Each entry of `tags:` gives its bins in one of three ways:

| Keys | Example | Bins |
|---|---|---|
| `edges` | `edges: [0, 50, 100, 400]` | as written |
| `range` + `width` | `range: [0, 16], width: 2` | 2 wide each; the width must divide the range evenly |
| `range` + `n_bins` | `range: [0, 16], n_bins: 8` | 8 equal ones |

At most 98 bins fit in one entry.

`norm` is an optional number > 0 per entry, 1 by default, e.g. `norm: 2`. The filter divides the entry's bin difference by it, so a larger norm makes the axis count less in the distance. It changes neither the bins nor the tags, but it is stored in the tag files, where the filter finds it: after changing it, encode again.

### Tag layout

The tag is packed in **decimal digits, not bits**: every entry of `tags:` takes 2 decimal digits (bin 00–99: 0 underflow, 1..N bins, N+1 overflow or NaN), and **the first entry is in the most significant digits (MSB-first), the last in the two lowest digits**. For `n` entries, entry `k` (counting from 0, top to bottom) is

```
bin_k = tag / 100^(n-1-k) % 100        (integer division)
tag   = bin_0 * 100^(n-1) + ... + bin_(n-1)
```

For the config above (`n = 3`), the tag `040201`:

```
written with leading zeros    0 4   0 2   0 1
                              ---   ---   ---
field                         b     psi   STS_Mull     (tags[0], tags[1], tags[2])
digits                        5-4   3-2   1-0          (digit 0 = units)
bin                           4     2     1
meaning                       6 <= b < 8,  1.5708 <= psi < 3.1416,  0 <= STS_Mull < 50
stored ULong64_t              40201
```

Read one field with a division and a modulo, not a shift and a mask: `b = 40201 / 10000 % 100 = 4`, `psi = 40201 / 100 % 100 = 2`, `STS_Mull = 40201 % 100 = 1`. The binary form of the same tag, `1001110100001001`, has no field boundaries. In C++ use `BinOf(tag, n_axes, k)` or `Bins(tag, n_axes)` from `tag/EventTagLayout.hpp`; in a `TTree::Draw` cut, e.g. `evtag/100%100 == 2` selects `psi` bin 2. At most 9 entries fit into a `ULong64_t` this way.

#### Underflow and overflow

The edges `e_0 < e_1 < ... < e_N` of an entry make `N` bins, each closed on the left and open on the right: bin `i` holds `e_(i-1) <= x < e_i`. Every event gets a bin, also when its value is outside the edges:

| bin | holds |
|---|---|
| `0` (underflow) | `x < e_0` |
| `1 .. N` | `e_(i-1) <= x < e_i` |
| `N+1` (overflow) | `x >= e_N`, so the last edge itself too, and `NaN` |

For the config above:

```
field      bins   underflow (bin 0)   overflow (bin N+1)
b          8      b < 0               9: b >= 16 or NaN
psi        4      psi < 0             5: psi >= 6.2832 or NaN
STS_Mull   5      STS_Mull < 0        6: STS_Mull >= 1000 or NaN
```

No event is dropped for being out of range. To keep only values inside the edges, cut the two outer bins away, e.g. `evtag/10000%100 >= 1 && evtag/10000%100 <= 8` keeps `0 <= b < 16`.

Every `<run>.evtag.root` also holds the full path of its input file, this rule, one line per entry of `tags:` and the norms, as a `TMacro` named `ReadMe`, next to `evTree`:

```
$ root -l run.evtag.root
root [1] ReadMe->Print()
input: /data/run.analysistree.root

evtag: one ULong64_t per event, 2 decimal digits per axis, first axis in the most significant digits
bin 0 = underflow, 1..N = bins, N+1 = overflow or NaN

axis      branch.field           from      to  bins  bin =            edges
b         SimEventHeader.b          0      16     8  evtag/10000%100  0 2 4 6 8 10 12 14 16
psi       SimEventHeader.psi_RP     0  6.2832     4  evtag/100%100    0 1.5708 3.1416 4.7124 6.2832
STS_Mull  RecEventHeader.M          0    1000     5  evtag%100        0 50 100 200 400 1000

norm per axis: 1 1 1
```

The norms are also stored as numbers, in the `std::vector<double>` named `norm`. The filter reads that one, not the text.

## Usage

### ROOT

Run from the workspace folder (the one holding `EventTagger/` and `config.yaml`):

```bash
B=$PWD/build

# Move to directory with config.yaml
# 1. Encode: one tag file per input into output.dir (evtag_out/)
$B/EventTagCodec encode -i config.yaml
#   -f other_files.txt / -o other_dir override the config

# 2. Decode a tag back into value intervals
$B/EventTagCodec decode -i config.yaml 040201
#   SimEventHeader.b       6 <= b < 8  (bin 4 of 8)
#   SimEventHeader.psi_RP  1.5708 <= psi < 3.1416  (bin 2 of 4)
#   RecEventHeader.M       0 <= STS_Mull < 50  (bin 1 of 5)

# 3. Plots: evtag_viz.pdf / .png in output.dir
$B/EventTagViz -i config.yaml
```

### AT::Task

`EventTagTask` is an `AnalysisTree::Task` that writes the same tag files as `EventTagCodec encode`, but inside the AnalysisTree `TaskManager`, so tagging can run in the same pass as other tasks. It is built by default (`-DEVENTTAGGER_BUILD_TASK=ON`).

ROOT needs the EventTagger and AnalysisTree libraries and headers on its paths. Load them once per shell:

```bash
source EventTagger/build/evtag_env.sh                 # build tree
source ~/opt/eventtagger/share/EventTagger/evtag_env.sh  # or after cmake --install
```

In your own macro, add `EventTagTask` to the `TaskManager` before the tasks that need the tag; they read the current event's tag with `GetTag()` (see [Filtering](#filtering)):

```cpp
#include "EventTagTask.hpp"
#include <AnalysisTree/TaskManager.hpp>

R__LOAD_LIBRARY(libEventTagTask)

void my_analysis() {
  auto* tagger = new EventTagTask("config.yaml");
  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->AddTask(tagger);
  man->Init({tagger->GetConfig().filelist}, {tagger->GetConfig().tree});
  man->Run(-1);
  man->Finish();
}
```

## Filtering

Select events by their tag in your own code. It works on the tag files written by `EventTagCodec encode` or `EventTagTask`, or on the tag of the current event while `EventTagTask` runs.

### ROOT

`TagFilter` (`filter/EventTagFilter.hpp`, in `libEventTag`) needs no config: it compares tags digit by digit. The center is a tag with two digits per axis, in config order. There are three kinds of cut:

| Cut | Example | Passes |
|---|---|---|
| Distance | `TagFilter("040203", 1.)` | Euclidean distance between the bin indices at most 1: the center and its direct neighbours on each axis |
| Any bin on an axis | `TagFilter("04--03", 0.)` | axis 0 in bin 4 and axis 2 in bin 3, axis 1 any bin |
| Box | `TagFilter("040203", {1, 0, 2})` | axis 0 in 3..5, axis 1 in bin 2, axis 2 in 1..5 |

```cpp
const TagFilter near("040203", 1.);
near.Pass(40303);                        // true: one bin away on axis 1

const TagFilter axes("04--03", 0.);
axes.Pass(49903);                        // true: axis 1 is not cut on

const TagFilter box("040203", {1, 0, 2});
box.Pass(50205);                         // true: every axis within its width
```

- **Distance:** `Pass(tag)` is true when `tag` is at most the distance from the center.
- **Norm:** a distance cut can weigh the axes, see [Normalised distance](#normalised-distance).
- **Any bin:** write `--` for an axis in the center. That axis is not cut on and adds nothing to the distance. It works with both the distance and the box.
- **Box:** give one width per axis instead of a distance. Every axis must be within its width of the center, |bin − center| ≤ width. The widths need exactly one entry per axis, `--` axes included (their width is ignored), and none may be negative. Widths are symmetric around the center, so a window with no middle bin, like 3..6, needs a cut of your own with `BinOf` (`tag/EventTagLayout.hpp`).

`Pass` throws for a tag with more axes than the center. `Distance2(tag)` gives the squared distance to the center over the axes that are cut on, for every kind of cut.

To list the passing events of one tag file, `NearEvents` walks it and yields each entry that passes with its tag and squared distance:

```cpp
NearEvents near("evtag_out/00001.evtag.root", TagFilter("04--03", {1, 0, 0}));
for (NearEvent e; near.Next(e);) std::cout << e.entry << " " << e.tag << " " << e.distance2 << "\n";
```

#### Normalised distance

One bin means something different on each axis, so a distance cut divides the bin difference on each axis by the axis's norm: distance² = Σ ((bin − center) / norm)². A larger norm makes an axis count less.

The norm comes from the tag files, where it is stored from the config when they are encoded. `NearEvents` and `TagSelection` read it by themselves, so there is nothing to pass. To use other numbers, give them to the filter, one per axis in config order; they win over the tag file:

```cpp
const TagFilter own_norm("040203", 1., {2, 1, 1});
own_norm.Pass(60203);                    // true: two bins away on axis 0, distance 2 / 2 = 1
own_norm.Pass(40403);                    // false: two bins away on axis 1, distance 2
```

The norm needs exactly one value per axis, `--` axes included (their norm is ignored), and each must be a finite number above 0. `Distance2` and `NearEvents` give the normalised squared distance. The box takes no norm: its widths are always in bins. Encode all files you read together with the same config, or the same cut means something different in each.

### AT::Task

In an `AnalysisTree::Task`, use `TagSelection` (`EventTagSelection.hpp`, in `libEventTagTask`). After `TaskManager::Init`, `AddTagFriend(chain, tag_dir)` friends the tag files to the chain under `evTree`, one per input file in the chain's order, so each event's tag is loaded with the event:

```cpp
class MyTask : public AnalysisTree::Task {
 public:
  explicit MyTask(TagSelection selection) : selection_(std::move(selection)) {}

  void Init() override {}
  void Exec() override {
    if (!selection_.Pass()) return;
    // ... the event passed
  }
  void Finish() override {}

 private:
  TagSelection selection_;
};

void my_analysis() {
  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->AddTask(new MyTask(TagSelection(TagFilter("040203", 1.))));
  man->Init({"files.txt"}, {"rTree"});
  AddTagFriend(*man->GetChain(), "evtag_out");
  man->Run(-1);
  man->Finish();
}
```

How the tag of each event is found:

- **File:** for each input file of the chain, in the chain's order, the tag file with the same run name (the input's name up to its first dot): `00001.analysistree.root` → `evtag_out/00001.evtag.root`. Other files in the folder are ignored.
- **Event:** entry *i* of the input goes with entry *i* of its tag file. The tag file was written in the input's order, one entry per event; there is no event-ID lookup.

If the tag files aren't all in one folder, pass them as a list instead, one per input in the same order as the inputs:

```cpp
AddTagFriend(*man->GetChain(), ReadFileList("tags.txt"));
```

`AddTagFriend` throws if an input has no tag file, if the list has another number of files than the chain has inputs, or if a tag file's run name isn't its input's. On each new input file `TagSelection` checks that the tag file is the input's (same run name) and has as many entries, and throws if not. The friend is a plain ROOT friend, so `evTree.evtag` also works in `chain->Draw` and `chain->GetEntries(selection)`. The chain owns the tag chain and deletes it with itself.

With `EventTagTask` in the same `TaskManager`, take the tag from it instead and skip the tag files: `TagSelection(TagFilter("040203", 1.), *tagger)`, with the tagger added before your task.

Any of the three cuts goes into `TagSelection`. To fill several regions in one pass, add one task per region:

```cpp
man->AddTask(new MyTask(TagSelection(TagFilter("040203", 1.))));          // near the point (4, 2, 3)
man->AddTask(new MyTask(TagSelection(TagFilter("04----", {0, 0, 0}))));    // axis 0 in bin 4, the rest free
man->AddTask(new MyTask(TagSelection(TagFilter("----03", {0, 0, 2}))));    // axis 2 in 1..5, the rest free
```

A task that already has the tag, from `tagger->GetTag()` or its own reading, can call the filter directly: `if (cut.Pass(tag))`. Such a filter reads no tag file, so its norm is all ones unless you give it one; `TagSelection` takes care of that for you.

The `TaskManager` still reads every event; `Pass()` only lets `Exec()` skip the ones that fail.


#### Multiple Filters

If you want complex condition you can pass multiple conditions in yours task

```cpp
class MyMultiTask : public AnalysisTree::Task {
 public:
  MyMultiTask(std::vector<TagFilter> filters)
      : selections_(std::move(filters)) {}

  void Exec() override {
    bool pass = true;
    for (TagSelection& s : selections_)
      pass = (pass || s.Pass());
    if (pass) ++passed_;
  }

 private:
  std::vector<TagSelection> selections_;   // moved from the filters
};
```

And than just pass multiple filters:
```cpp
man->AddTask(new MyMultiTask({
                    TagFilter("040203", 1.), 
                    TagFilter("04----", {0, 0, 0}), 
                    TagFilter("----03", {0, 0, 2})}
));
```

#### Optimization

To read faster in your own macro, turn off the branches no task uses, after `TaskManager::Init` (the `TaskManager` reads every branch by default, and `SimParticles` alone is most of the data), and turn on ROOT's implicit multithreading before it, since `Init` creates the chain:

```cpp
ROOT::EnableImplicitMT(4);
man->Init({"files.txt"}, {"rTree"});
man->GetChain()->SetBranchStatus("SimParticles*", false);
man->Run(-1);
```

On the example data, reading takes 510 µs per event with every branch, 233 without `SimParticles`, 290 with `ImplicitMT(4)` and 137 with both. Turn off only branches that none of your tasks read, `EventTagTask` included: a task that reads a turned-off branch silently sees stale values. Multithreading only pays off for big events: with just the event headers it makes reading about 6× slower.


## Integration
From another CMake project:

```cmake
find_package(EventTagger REQUIRED)   # -DEventTagger_DIR=<install>/lib/cmake/EventTagger
target_link_libraries(my_analysis PRIVATE EventTagger::EventTag)   # EventTagger::Task for TagSelection
```

In a ROOT macro, `source build/evtag_env.sh` first, then `#include "filter/EventTagFilter.hpp"` (or `"EventTagSelection.hpp"`), and `R__LOAD_LIBRARY(libEventTagTask)` (it loads `libEventTag` too).
