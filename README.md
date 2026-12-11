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

The programs work straight from `build/`. The ROOT macros need one more step, see [AnalysisTree task](#analysistree-task).

### 4. Install (optional)

To use EventTagger outside the source tree, or from another CMake project:

```bash
cmake --install build --prefix ~/opt/eventtagger
```

Programs go to `bin/`, libraries to `lib/`, headers to `include/EventTagger/`, the macros and `evtag_env.sh` to `share/EventTagger/`. Another CMake project can then use `find_package(EventTagger)` with `-DEventTagger_DIR=~/opt/eventtagger/lib/cmake/EventTagger` and link `EventTagger::EventTag`.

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

## Usage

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

# 3. Events near a tag: see Filtering below
$B/EventTagFilter -i config.yaml -t 040203 -d 1

# 4. Plots: evtag_viz.pdf / .png in output.dir
$B/EventTagViz -i config.yaml
```

## AnalysisTree task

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

Select events by their tag, either from the command line or in your own code. Both work on the tag files written by `EventTagCodec encode` or `EventTagTask`, or on the tag of the current event while `EventTagTask` runs.

### Command line

```bash
$B/EventTagFilter -i config.yaml -t 040203 -d 1
#   evtag_out/00001.evtag.root  301  040203  0
#   evtag_out/00001.evtag.root  302  040303  1
#   ...
#   380 events within distance 1 of 040203
```

Prints every event whose tag is at most `-d` from `-t`: tag file, entry, tag, squared distance. The distance is the Euclidean distance between the bin indices, so `-d 1` keeps the tag itself and its direct neighbours on each axis. The tag files are read from `output.dir`, one per file in `input.filelist`.

### Library

`TagFilter` (`filter/EventTagFilter.hpp`, in `libEventTag`) needs no config: it compares tags digit by digit.

```cpp
const TagFilter filter("040203", 1.);
filter.Pass(40303);
```

`Pass(tag)` is true when `tag` is at most the distance from the center, the same cut as `EventTagFilter`. It throws for a tag with more axes than the center.

Write `--` for an axis in the center to cut on the other axes only: that axis takes any bin and adds nothing to the distance.

```cpp
const TagFilter filter("04--03", 0.);   // axis 0 in bin 4 and axis 2 in bin 3, axis 1 any bin
filter.Pass(49903);                      // true
```

Give one width per axis instead of a distance for a box cut: every axis must be within its width of the center. The widths need one entry per axis; `--` axes still take any bin.

```cpp
const TagFilter box("040203", {1, 0, 2});   // axis 0 in 3..5, axis 1 = 2, axis 2 in 1..5
box.Pass(50205);                            // true
```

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

The `TaskManager` still reads every event; `Pass()` only lets `Exec()` skip the ones that fail.

To read faster in your own macro, turn off the branches no task uses, after `TaskManager::Init` (the `TaskManager` reads every branch by default, and `SimParticles` alone is most of the data), and turn on ROOT's implicit multithreading before it, since `Init` creates the chain:

```cpp
ROOT::EnableImplicitMT(4);
man->Init({"files.txt"}, {"rTree"});
man->GetChain()->SetBranchStatus("SimParticles*", false);
man->Run(-1);
```

On the example data, reading takes 510 µs per event with every branch, 233 without `SimParticles`, 290 with `ImplicitMT(4)` and 137 with both. Turn off only branches that none of your tasks read, `EventTagTask` included: a task that reads a turned-off branch silently sees stale values. Multithreading only pays off for big events: with just the event headers, as `run_evtag.C` reads them, it makes reading about 6× slower.

From another CMake project:

```cmake
find_package(EventTagger REQUIRED)   # -DEventTagger_DIR=<install>/lib/cmake/EventTagger
target_link_libraries(my_analysis PRIVATE EventTagger::EventTag)   # EventTagger::Task for TagSelection
```

In a ROOT macro, `source build/evtag_env.sh` first, then `#include "filter/EventTagFilter.hpp"` (or `"EventTagSelection.hpp"`), and `R__LOAD_LIBRARY(libEventTagTask)` (it loads `libEventTag` too).
