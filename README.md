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
B=build

# 1. Encode: one tag file per input into output.dir (evtag_out/)
$B/EventTagCodec encode -i config.yaml
#   -f other_files.txt / -o other_dir override the config

# 2. Decode a tag back into value intervals
$B/EventTagCodec decode -i config.yaml 040201
#   SimEventHeader.b       6 <= b < 8  (bin 4 of 8)
#   SimEventHeader.psi_RP  1.5708 <= psi < 3.1416  (bin 2 of 4)
#   RecEventHeader.M       0 <= STS_Mull < 50  (bin 1 of 5)

# 3. Events near a tag (last column = squared distance)
$B/EventTagFilter -i config.yaml -t 040203 -d 1
#   evtag_out/evtag.00001.analysistree.root  301  040203  0
#   evtag_out/evtag.00001.analysistree.root  302  040303  1
#   ...
#   380 events within distance 1 of 040203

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

Tag all files from the config:

```bash
root -l -b -q 'EventTagger/macro/run_evtag.C("config.yaml")'
#   EventTagTask: tagged 3000 events into 3 files in evtag_out
```

`run_evtag.C(yaml_cfg, file_list = "", output_dir = "", n_events = -1)`: empty `file_list` / `output_dir` take `input.filelist` / `output.dir` from the config; `n_events = -1` runs over all events.

Tag and also write a mask per input (`evmask.<input>`, branch `evmask`: true if the event is within the distance):

```bash
root -l -b -q 'EventTagger/macro/run_evdistance.C("config.yaml", "040203", 1.)'
#   EventDistanceTask: 380 of 3000 events within distance 1 of 040203, masks in 3 files in evtag_out
```

`run_evdistance.C(yaml_cfg, center_tag, max_distance, file_list = "", output_dir = "", n_events = -1)`.

In your own macro, add `EventTagTask` to the `TaskManager` before the tasks that need the tag; they read the current event's tag with `GetTag()`, as `EventDistanceTask` does:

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
