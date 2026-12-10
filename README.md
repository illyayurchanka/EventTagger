# EventTagger

Tags every event of [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree) files with one number built from binned event-header fields. How it works: [project.md](project.md).

## Installation

### 1. Prerequisites

| Package | Version | Notes |
|---|---|---|
| C++ compiler | C++17 | gcc ≥ 9 or clang ≥ 10 |
| CMake | ≥ 3.16 | |
| ROOT | 6, built with C++17 or newer | `root-config --cflags` should show `-std=c++17` or later |
| yaml-cpp | 0.6 or newer | |
| AnalysisTree | 2.x | built in step 2 |
| Python 3 + pytest | | only for the tests; must be the Python ROOT was built for |

macOS (Homebrew):

```bash
brew install cmake root yaml-cpp
```

Linux (Debian/Ubuntu):

```bash
sudo apt install build-essential cmake git libyaml-cpp-dev
```

then install ROOT from [root.cern/install](https://root.cern/install/) (binary release, conda or CVMFS), and load it in every new shell:

```bash
source /path/to/root/bin/thisroot.sh
```

### 2. AnalysisTree

EventTagger looks for AnalysisTree in `../AT/install`, so build it next to this folder:

```bash
mkdir eventtagger && cd eventtagger
git clone https://github.com/HeavyIonAnalysis/AnalysisTree.git AT
cmake -S AT -B AT/build -DCMAKE_INSTALL_PREFIX=$PWD/AT/install
cmake --build AT/build -j
cmake --install AT/build
```

### 3. EventTagger

```bash
git clone https://github.com/illyayurchanka/EventTagger.git
cd EventTagger
cmake -S . -B build -DEVENTTAGGER_TESTS=OFF
cmake --build build -j
```

If cmake can't find a dependency, point it there:

- AnalysisTree somewhere else: `-DAnalysisTree_DIR=/path/to/AT/install/lib/cmake/AnalysisTree`
- yaml-cpp or ROOT in a non-standard place: `-DCMAKE_PREFIX_PATH=/path/to/yaml-cpp/install`

Leave out `-DEVENTTAGGER_TESTS=OFF` once the Python environment from [Tests](#tests) exists.

Options: `-DEVENTTAGGER_BUILD_TASK=OFF` (no `EventTagTask`), `-DEVENTTAGGER_BUILD_APPS=OFF` (library only), `-DEVENTTAGGER_TESTS=OFF`.

### 4. Check

```bash
build/EventTagCodec --help
```

The programs work straight from `build/`. For the ROOT macro, first `source build/evtag_env.sh` (see [Usage](#usage)).

### 5. Install (optional)

To use EventTagger outside the source tree, or from another CMake project:

```bash
cmake --install build --prefix ~/opt/eventtagger
source ~/opt/eventtagger/share/EventTagger/evtag_env.sh
root -l -b -q '~/opt/eventtagger/share/EventTagger/macro/run_evtag.C("config.yaml")'
```

Programs go to `bin/`, libraries to `lib/`, headers to `include/EventTagger/`. Another CMake project can then use `find_package(EventTagger)` with `-DEventTagger_DIR=~/opt/eventtagger/lib/cmake/EventTagger` and link `EventTagger::EventTag`.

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

# 5. Same tagging as step 1, but through the AnalysisTree TaskManager
source $B/evtag_env.sh
root -l -b -q 'EventTagger/macro/run_evtag.C("config.yaml")'
#   EventTagTask: tagged 3000 events into 3 files in evtag_out

# 6. Step 5 plus a mask per input (evmask.<input>, branch evmask: true if within the distance)
root -l -b -q 'EventTagger/macro/run_evdistance.C("config.yaml", "040203", 1.)'
#   EventDistanceTask: 380 of 3000 events within distance 1 of 040203, masks in 3 files in evtag_out
```
