# EventTagger

Tags every event of [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree) with a pre-configured tag system for fast filtering and file selection.

Tags can be built from any event-header field; integer fields, such as a multiplicity, need whole-number bin edges.

It has three parts:

1. **EventTag**: the main library that holds the program logic.
2. **EventTagCodec** and **EventTagViz**: command-line tools to tag files, decode tags and plot the binning.
3. **EventTagTask**: an AnalysisTree task library, to tag and filter events in your own `AT::Task`.

## Table of contents

- [Building from source](#building-from-source)
  - [Prerequisites](#1-prerequisites)
  - [Building](#2-building)
  - [Check](#3-check)
- [EventTag](#eventtag)
  - [Tag with one feature](#tag-with-one-feature)
  - [Tag with several features](#tag-with-several-features)
  - [Configuration](#configuration)
- [Tagging an event](#tagging-an-event)
  - [Command line](#command-line)
  - [Tagging in an AT::Task](#tagging-in-an-attask)
  - [Output](#output)
- [Filtering](#filtering)
  - [Filtering in ROOT](#filtering-in-root)
  - [Normalised distance](#normalised-distance)
  - [Filtering in an AT::Task](#filtering-in-an-attask)
- [Integration](#integration)
  - [ROOT macro](#root-macro)
  - [Your own CMake project](#your-own-cmake-project)
  - [Common errors](#common-errors)

## Building from source

### 1. Prerequisites

- C++17 compiler, [CMake](https://gitlab.kitware.com/cmake/cmake) ≥ 3.16
- [ROOT](https://github.com/root-project/root) 6, built with C++17 or newer
- yaml-cpp built by [cbmanalysistools](https://git.cbm.gsi.de/physics/cbmanalysistools)
- [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree)

### 2. Building

```bash
git clone https://git.cbm.gsi.de/i.yurchanka/eventtagger.git EventTagger
cd EventTagger
cmake -S . -B build
cmake --build build -j
```

If cmake can't find a dependency, point it there:

- AnalysisTree somewhere else: `-DAnalysisTree_DIR=/path/to/AT/install/lib/cmake/AnalysisTree`
- yaml-cpp from cbmanalysistools: `-DCMAKE_PREFIX_PATH=/path/to/cbmanalysistools/build/external/install`

Options:

- `-DEVENTTAGGER_BUILD_TASK=OFF`: no EventTagTask library
- `-DEVENTTAGGER_BUILD_APPS=OFF`: no CLI apps

### 3. Check

This should print the usage (unless you built with `-DEVENTTAGGER_BUILD_APPS=OFF`):

```bash
build/EventTagCodec --help
```

The programs work straight from `build/`.

## EventTag

### Tag with one feature

The core feature of this tool is tags. A tag is a number that describes the characteristics of an event. Every entry of `tags` takes 2 digits in the range `[00-N+1]`, where `00` describes an underflow, `[01, N]` describes our bins and `N+1` describes an overflow (as you can see, `N` can be up to `98`). For example, a `psi` parameter with values in the range `[0, 3.1416)` can be described by a tag with 6 bins in the following way:

| Bin  | Range of `psi`       |
|------|----------------------|
| `00` | `psi < 0` (underflow) |
| `01` | `[0.0000, 0.5236)`   |
| `02` | `[0.5236, 1.0472)`   |
| `03` | `[1.0472, 1.5708)`   |
| `04` | `[1.5708, 2.0944)`   |
| `05` | `[2.0944, 2.6180)`   |
| `06` | `[2.6180, 3.1416)`   |
| `07` | `psi >= 3.1416` or NaN (overflow) |

Every bin includes its lower edge and excludes its upper edge, so an event with `psi = 1.5708` gets bin `04`.

No event is dropped for being out of range. To keep only values inside the edges, cut the two outer bins away: `tag >= 1 && tag <= 6`.

### Tag with several features

A tag can hold up to 9 features (18 digits). They are packed most significant first: the first entry of `tags` takes the leftmost digits. For example, tag `040201` means bin 4 of the first feature, bin 2 of the second and bin 1 of the third (it is stored as a number, so without the leading zero: `40201`).

With `n` features, the bin of feature `k` (counting from 0) is:

```
bin_k = ( tag / 100^(n-1-k) ) % 100        (integer division)
```

### Configuration

Having an AnalysisTree file (or files), we want to select the features that will be used in our tags and configure them. This is done via a configuration file in `.yaml` format. Here is an example:

```yaml
input:
  filelist: files.txt
  tree: rTree
output:
  dir: evtag_out
tags:
  - {name: b,        branch: SimEventHeader, field: b,      range: [0.0, 16.0], width: 2.0}
  - {name: psi,      branch: SimEventHeader, field: psi_RP, range: [0.0, 6.2832], n_bins: 6}
  - {name: STS_Mull, branch: RecEventHeader, field: M,      edges: [0, 50, 100, 200, 400, 1000], norm: 2}
```

It has three blocks:

1. **`input`**: `filelist` is a text file that lists the AnalysisTree files, one full path per line, as in ATKFPF and other AnalysisTree-based tools. `tree` is the name of the tree in these files.
2. **`output`**: `dir` is the directory for the tag files, see [Output](#output).
3. **`tags`**: one entry per feature. `branch` and `field` say where to find it in the AnalysisTree file, `name` is what EventTagger calls it.

The bins of a feature can be given in one of three ways:

| Keys | Example | Bins |
|---|---|---|
| `range` + `width` | `range: [0, 16], width: 2` | 2 wide each; the width must divide the range evenly |
| `range` + `n_bins` | `range: [0, 16], n_bins: 8` | 8 equal ones |
| `edges` | `edges: [0, 50, 100, 400]` | as written |

`norm` is an optional number > 0 per entry, 1 by default. It sets how much the feature counts in a distance cut, see [Normalised distance](#normalised-distance).

## Tagging an event

There are two ways to tag files: with a command-line tool, or as part of your own `AT::Task`.

If you don't want to use the AnalysisTree framework, you can call the library from a plain ROOT macro.

### Command line

`EventTagCodec` encodes files and decodes tags:

```bash
# Go to the directory with config.yaml

# 1. Encode: one tag file per input into output.dir (evtag_out/)
path_to_EventTagger/EventTagger/build/EventTagCodec encode -i config.yaml
#   -f other_files.txt and -o other_dir override the config

# 2. Decode a tag back into value intervals (several tags at once: decode -i config.yaml 040201 050803)
path_to_EventTagger/EventTagger/build/EventTagCodec decode -i config.yaml 040201
#   SimEventHeader.b       6 <= b < 8  (bin 4 of 8)
#   SimEventHeader.psi_RP  1.0472 <= psi < 2.0944  (bin 2 of 6)
#   RecEventHeader.M       0 <= STS_Mull < 50  (bin 1 of 5)
```

`EventTagViz` shows how the bins divide your data:

```bash
# Plots: evtag_viz.pdf / .png in output.dir
path_to_EventTagger/EventTagger/build/EventTagViz -i config.yaml
#   -f other_files.txt and -o other_dir override the config
```

![EventTagViz output: one histogram per feature with its bins](example/results/evtag_viz.png)

### Tagging in an AT::Task

`EventTagTask` is an `AnalysisTree::Task` that writes the same tag files as `EventTagCodec encode`, but inside the AnalysisTree `TaskManager`, so tagging can run in the same pass as other tasks. It is built by default (`-DEVENTTAGGER_BUILD_TASK=ON`).

ROOT needs the EventTagger and AnalysisTree libraries and headers on its paths. Load them once per shell:

```bash
source path_to_EventTagger/EventTagger/build/evtag_env.sh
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

`tagger->SetOutputDir("other_dir")`, called before `Init`, replaces `output.dir` from the config.

### Output

Every input file `<run>.analysistree.root` gets its own tag file `<run>.evtag.root`, where entry *i* is the tag of event *i*. `<run>` is the file name up to its first dot, so inputs that share it need different output folders.

A tag file has three objects:

1. `evTree`: a `TTree` where the tags for each event in a run are stored.
2. `norm`: a `std::vector<double>` with the norm of every feature (1 where the configuration gives none).
3. `ReadMe`: a `TMacro` that describes the configuration that was used. To see it, use `ReadMe->Print()` inside a ROOT session.

## Filtering

Filtering selects events by their tag, in a plain ROOT macro or inside your `AT::Task`. The tags come from the tag files, or from `EventTagTask` while it runs.

In this chapter an **axis** is one feature of the tag. Axes are counted from 0, in the order of the configuration.

### Filtering in ROOT

`TagFilter` (`filter/EventTagFilter.hpp`, in `libEventTag`) compares a tag with a center, bin by bin. The center is written as a tag, two digits per axis. No configuration file is needed. There are three kinds of cut:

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

- **Distance:** `Pass(tag)` is true when `tag` is at most the given distance from the center.
- **Norm:** a distance cut can weigh the axes, see [Normalised distance](#normalised-distance).
- **Any bin:** write `--` for an axis in the center. That axis is not cut on and adds nothing to the distance. It works with both the distance and the box.
- **Box:** give one width per axis instead of a distance. Every axis must be within its width of the center: |bin − center| ≤ width.
  - Give exactly one width per axis, none negative. An `--` axis needs one too, but it is ignored.
  - Widths are symmetric around the center. A window with no middle bin, like 3..6, needs a cut of your own, see [Reading a single bin](#reading-a-single-bin).

`Pass` throws an exception for a tag with more axes than the center. `Distance2(tag)` gives the squared distance to the center over the axes that are cut on, for every kind of cut.

To list the passing events of one tag file, `NearEvents` walks it and yields each entry that passes with its tag and squared distance:

```cpp
NearEvents near("evtag_out/00001.evtag.root", TagFilter("04--03", {1, 0, 0}));
for (NearEvent e; near.Next(e);) std::cout << e.entry << " " << e.tag << " " << e.distance2 << "\n";
```

#### Reading a single bin

For a cut of your own, read the bins directly. `n` is the number of axes and `k` the axis:

```cpp
#include "filter/EventTagFilter.hpp"

BinOf(40201, 3, 1);                              // 2: BinOf(tag, n, k)
Bins(40201, 3);                                  // {4, 2, 1, 0, ...}: all bins at once
evTree->Draw("evtag", "evtag/100%100 == 2");     // the same bin as a cut in a tag file
```

### Normalised distance

One bin means something different on each axis, so a distance cut divides the bin difference on each axis by the axis's norm: distance² = Σ ((bin − center) / norm)². A larger norm makes an axis count less.

The norm comes from the tag files, where it is stored from the config when they are encoded. `NearEvents` and `TagSelection` read it by themselves, so there is nothing to pass. To use other numbers, give them to the filter, one per axis in config order; they win over the tag file:

```cpp
const TagFilter own_norm("040203", 1., {2, 1, 1});
own_norm.Pass(60203);                    // true: two bins away on axis 0, distance 2 / 2 = 1
own_norm.Pass(40403);                    // false: two bins away on axis 1, distance 2
```

- Give exactly one norm per axis, each a finite number above 0. An `--` axis needs one too, but it is ignored.
- `Distance2` and `NearEvents` give the normalised squared distance.
- The box takes no norm: its widths are always in bins.
- Encode all files you read together with the same configuration. Otherwise the same cut means something different in each file.

### Filtering in an AT::Task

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

If the tag files aren't all in one folder, pass them as a list instead, one per input in the same order as the inputs:

```cpp
AddTagFriend(*man->GetChain(), ReadFileList("tags.txt"));
```

Mismatched files are caught with an exception:

- `AddTagFriend` checks that every input has a tag file, that a list has as many files as the chain, and that the run names match.
- `TagSelection` checks on each new input file that the tag file has the same run name and the same number of entries.

The friend is a plain ROOT friend, so `evTree.evtag` also works in `chain->Draw` and `chain->GetEntries(selection)`. The chain owns the tag chain and deletes it with itself.

With `EventTagTask` in the same `TaskManager`, take the tag from it instead and skip the tag files: `TagSelection(TagFilter("040203", 1.), *tagger)`, with the tagger added before your task.

Any of the three cuts goes into `TagSelection`. To fill several regions in one pass, add one task per region:

```cpp
man->AddTask(new MyTask(TagSelection(TagFilter("040203", 1.))));          // near the point (4, 2, 3)
man->AddTask(new MyTask(TagSelection(TagFilter("04----", {0, 0, 0}))));    // axis 0 in bin 4, the rest free
man->AddTask(new MyTask(TagSelection(TagFilter("----03", {0, 0, 2}))));    // axis 2 in 1..5, the rest free
```

A task that already has the tag, from `tagger->GetTag()` or its own reading, can call the filter directly: `if (cut.Pass(tag))`. Such a filter reads no tag file, so its norm is all ones unless you give it one; `TagSelection` takes care of that for you.

The `TaskManager` still reads every event; `Pass()` only lets `Exec()` skip the ones that fail.

#### Multiple filters

For a more complex condition, give your task several filters. This one selects an event if at least one of its filters passes:

```cpp
class MyMultiTask : public AnalysisTree::Task {
 public:
  explicit MyMultiTask(const std::vector<TagFilter>& filters) : selections_(filters.begin(), filters.end()) {}

  void Init() override {}
  void Exec() override {
    bool pass = false;
    for (TagSelection& s : selections_) pass = pass || s.Pass();
    if (pass) ++passed_;
  }
  void Finish() override { std::cout << passed_ << " events passed\n"; }

 private:
  std::vector<TagSelection> selections_;
  long passed_ = 0;
};
```

Then pass the filters:

```cpp
man->AddTask(new MyMultiTask({
    TagFilter("040203", 1.),
    TagFilter("04----", {0, 0, 0}),
    TagFilter("----03", {0, 0, 2}),
}));
```

To select an event only if every filter passes, start with `pass = true` and use `pass = pass && s.Pass()`.

#### Optimization

Two settings make your own macro read faster:

- **Turn off the branches no task uses**, after `TaskManager::Init`. By default the `TaskManager` reads every branch, and `SimParticles` alone is most of the data.
- **Turn on ROOT's implicit multithreading**, before `Init`, because `Init` creates the chain.

```cpp
ROOT::EnableImplicitMT(4);
man->Init({"files.txt"}, {"rTree"});
man->GetChain()->SetBranchStatus("SimParticles*", false);
man->Run(-1);
```

Reading time per event on the example data:

| | One thread | `ImplicitMT(4)` |
|---|---|---|
| Every branch | 510 µs | 290 µs |
| Without `SimParticles` | 233 µs | 137 µs |

- Turn off only branches that none of your tasks read, `EventTagTask` included. A task that reads a turned-off branch silently sees stale values.
- Multithreading only pays off for big events. With just the event headers it makes reading about 6× slower.

## Integration

This chapter shows how to use EventTagger in your own code, step by step. First choose your case:

| Your code | What you need |
|---|---|
| Only a ROOT macro, nothing to compile | [ROOT macro](#root-macro) |
| Your own task in a project with a `CMakeLists.txt` | [Your own CMake project](#your-own-cmake-project) |

Include `EventTagSelection.hpp` for everything from EventTagger in this README, or `filter/EventTagFilter.hpp` if you don't use `AT::Task`.

In both cases the input files must be tagged already, see [Tagging an event](#tagging-an-event).

### ROOT macro

1. Tell ROOT where EventTagger is. Do it once in every new terminal:

   ```bash
   source path_to_EventTagger/EventTagger/build/evtag_env.sh
   ```

2. Add these lines at the top of your macro:

   ```cpp
   #include <AnalysisTree/TaskManager.hpp>

   #include "EventTagSelection.hpp"

   R__LOAD_LIBRARY(libEventTagTask)
   ```

   Keep `TaskManager.hpp` first: with `EventTagSelection.hpp` first, ROOT can fail with `unknown type name 'BranchChannel'`.

Now `TagFilter`, `TagSelection`, `AddTagFriend` and `EventTagTask` work in the macro. A full example is in [Filtering](#filtering).

### Your own CMake project

The example project has a task `MyTask` that counts the events near the tag `040203`:

```
my_project/
├── CMakeLists.txt
├── MyTask.hpp
├── MyTask.cpp
└── run.C
```

#### 1. Install EventTagger

Do this once, in the EventTagger folder, after [building](#2-building) it:

```bash
cmake --install build --prefix $HOME/opt/eventtagger
```

Run it again whenever you update and rebuild EventTagger.

#### 2. Add EventTagger to your `CMakeLists.txt`

If you already have a project, add only the two lines marked `<--`:

```cmake
cmake_minimum_required(VERSION 3.16)
project(MyProject CXX)
set(CMAKE_CXX_STANDARD 17)

find_package(ROOT REQUIRED)
find_package(AnalysisTree REQUIRED)
find_package(EventTagger REQUIRED)                                   # <--

add_library(MyTask SHARED MyTask.cpp)
target_link_libraries(MyTask PUBLIC AnalysisTreeBase AnalysisTreeInfra)
target_link_libraries(MyTask PUBLIC EventTagger::Task)               # <--
```

Put the second line after the `add_library` of your task, with the name of your library instead of `MyTask`. If your other `target_link_libraries` lines have no `PUBLIC` or `PRIVATE`, leave out `PUBLIC` here too: CMake doesn't allow mixing the two styles.

`EventTagger::Task` brings the headers and both libraries (`libEventTag` and `libEventTagTask`), so don't add any EventTagger paths to `target_include_directories` or `target_link_libraries`. If you need only `TagFilter` and no AnalysisTree task, link `EventTagger::EventTag` instead.

#### 3. Use the selection in your task

`MyTask.hpp`: include the header, take a `TagSelection` in the constructor and keep it as a member.

```cpp
#ifndef MYTASK_HPP
#define MYTASK_HPP

#include <utility>

#include <AnalysisTree/Task.hpp>

#include "EventTagSelection.hpp"

class MyTask : public AnalysisTree::Task {
 public:
  explicit MyTask(TagSelection selection) : selection_(std::move(selection)) {}

  void Init() override {}
  void Exec() override;
  void Finish() override;

 private:
  TagSelection selection_;
  long passed_ = 0;
};

#endif
```

`MyTask.cpp`: leave `Exec()` at once if the event doesn't pass.

```cpp
#include "MyTask.hpp"

#include <iostream>

void MyTask::Exec() {
  if (!selection_.Pass()) return;
  ++passed_;
}

void MyTask::Finish() { std::cout << passed_ << " events passed\n"; }
```

#### 4. Build your project

```bash
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=$HOME/opt/eventtagger \
  -DAnalysisTree_DIR=/path/to/AT/install/lib/cmake/AnalysisTree
cmake --build build -j
```

Use `$HOME`, not `~`: in `-DNAME=~/...` the `~` is not replaced by your home folder. If you already pass a `CMAKE_PREFIX_PATH`, add the new folder after a semicolon, in quotes: `"-DCMAKE_PREFIX_PATH=/first/path;$HOME/opt/eventtagger"`.

#### 5. Run it from a macro

`run.C`: give the task its cut, then friend the tag files.

```cpp
#include <AnalysisTree/TaskManager.hpp>

#include "MyTask.hpp"

R__LOAD_LIBRARY(build/libMyTask)

void run() {
  auto* man = AnalysisTree::TaskManager::GetInstance();
  man->AddTask(new MyTask(TagSelection(TagFilter("040203", 1.))));
  man->Init({"files.txt"}, {"rTree"});
  AddTagFriend(*man->GetChain(), "evtag_out");
  man->Run(-1);
  man->Finish();
}
```

`files.txt` lists the input files, `rTree` is the name of their tree, and `evtag_out` is the folder with the tag files. `AddTagFriend` must come after `Init` and before `Run`.

```bash
source $HOME/opt/eventtagger/share/EventTagger/evtag_env.sh   # once in every new terminal
root -l -b -q run.C
```

### Common errors

| Error | Cause and fix |
|---|---|
| `No rule to make target '.../libEventTagTask'` | The library is given as a path without its `.so` or `.dylib` ending, so `make` can't find the file and tries to build it. Remove the path and link `EventTagger::Task`. |
| `Could not find a package configuration file provided by "EventTagger"` | EventTagger isn't installed, or CMake doesn't know where. Do steps 1 and 4. |
| `'EventTagSelection.hpp' file not found` while compiling | `EventTagger::Task` isn't linked to the library your task is in. Do step 2. |
| `'EventTagSelection.hpp' file not found` (or `'AnalysisTree/TaskManager.hpp'`) while running a macro | ROOT doesn't know where EventTagger is. `source evtag_env.sh` in this terminal. |
| `unknown type name 'BranchChannel'` in a macro | `EventTagSelection.hpp` is included first. Include `<AnalysisTree/TaskManager.hpp>` before it. |
| `TagSelection: no friend tree 'evTree'` | `AddTagFriend` is missing. Call it after `Init`. |
| `AddTagFriend: no tag file ...` | This input isn't tagged yet, or the folder is wrong. |
| `no norm in ..., encode it again` | The tag file was made by an older EventTagger. Encode it again. |
