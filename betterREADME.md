# EventTagger

Tags every event of [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree) with a pre-configured tag system for fast filtering and file selection.

It consists of 3 parts:

1. The main library that holds the whole logic behind EventTagger.
2. CLI tools that give you the basic EventTagger functionality.
3. **EventTagTask** - an AnalysisTree task library that allows you to integrate EventTagger into your own `AT::Task`.

## Table of contents

- [Building from source](#building-from-source)
  - [Prerequisites](#1-prerequisites)
  - [Building](#2-building)
  - [Check](#3-check)
- [EventTag](#eventtag)
  - [Single Feature Tag](#single-feature-tag)
  - [Multiple Feature Tag](#multiple-feature-tag)
  - [Tags configuration](#tags-configuration)
- [Tagging an event](#tagging-an-event)
  - [CLI Tools](#cli-tools)
  - [AT::Task](#attask)
  - [Output](#output)
- [Filtering](#filtering)
  - [ROOT](#root)
  - [Normalised distance](#normalised-distance)
  - [AT::Task](#attask-1)
- [Integration](#integration)
  - [ROOT macro](#root-macro)
  - [Your own CMake project](#your-own-cmake-project)
  - [Common errors](#common-errors)

# Building from source

## 1. Prerequisites

- C++17 compiler, [CMake](https://gitlab.kitware.com/cmake/cmake) ≥ 3.16
- [ROOT](https://github.com/root-project/root) 6, built with C++17 or newer
- yaml-cpp built by [cbmanalysistools](https://git.cbm.gsi.de/physics/cbmanalysistools)
- [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree)

## 2. Building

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

## 3. Check

If you didn't set the `-DEVENTTAGGER_BUILD_APPS` flag to `OFF`, you should be able to do this:

```bash
build/EventTagCodec --help
```

The programs work straight from `build/`.

# EventTag

## Single Feature Tag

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

Every bin includes its lower edge and excludes its upper edge, so an event with `psi = 1.5708` gets bin `04`. No event is dropped for being out of range. To keep only values inside the edges, cut the two outer bins away, e.g. `tag >= 1 && tag <= 6`.


## Multiple Feature Tag

An EventTag can consist of up to 9 features (18 digits). For `n` entries, entry `k` (counting from 0, top to bottom) can be accessed in the following way:

```
bin_k = ( tag / 100^(n-1-k) ) % 100        (integer division)
```


## Tags configuration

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

It consists of 3 blocks:

1. **Input**: Under `filelist`, provide a `.txt` file that lists the AnalysisTree binaries. It uses the same format as ATKFPF and other AnalysisTree-based tools: one file per line, and each file should be given with a full path. Under `tree`, provide the tree name that is used in the AnalysisTree binaries.
2. **Output**: `dir` sets the name of the output directory. More on the output can be read here: [Output](#output).
3. **Tags**: Sets our tags. `branch` and `field` show where the feature is located inside the AnalysisTree binary, while `name` sets the feature name inside the tag. More on the tags configuration below.

Each feature can be configured in one of three ways:

| Keys | Example | Bins |
|---|---|---|
| `range` + `width` | `range: [0, 16], width: 2` | 2 wide each; the width must divide the range evenly |
| `range` + `n_bins` | `range: [0, 16], n_bins: 8` | 8 equal ones |
| `edges` | `edges: [0, 50, 100, 400]` | as written |

`norm` is an optional number > 0 per entry, 1 by default. It is used in filtering; you can read more about it here: [Normalised distance](#normalised-distance).

Features are packed in most-significant-first order: the first entry of `tags` takes the leftmost digits.

# Tagging an event

There are 2 main ways to tag files: via a CLI tool or as a part of your own `AT::Task`. You can also use the plain library in your ROOT macros if you don't want to use the AnalysisTree framework, see [Integration](#integration).

## CLI Tools

The main CLI tool is `EventTagCodec`, which allows you to encode and decode tags. Here is an example for some arbitrary `config.yaml`:

```bash
# Move to directory with config.yaml
# 1. Encode: one tag file per input into output.dir (evtag_out/)
path_to_EventTagger/EventTagger/build/EventTagCodec encode -i config.yaml
# You can also use flags if you want to change input or output:
# -f other_files.txt / -o other_dir override the config

# 2. Decode a tag back into value intervals
path_to_EventTagger/EventTagger/build/EventTagCodec decode -i config.yaml 040201
#   SimEventHeader.b       6 <= b < 8  (bin 4 of 8)
#   SimEventHeader.psi_RP  1.0472 <= psi < 2.0944  (bin 2 of 6)
#   RecEventHeader.M       0 <= STS_Mull < 50  (bin 1 of 5)
```

There is also the `EventTagViz` tool that can show you how the binning separates the data:

```bash
# 3. Plots: evtag_viz.pdf / .png in output.dir
path_to_EventTagger/EventTagger/build/EventTagViz -i config.yaml
```

![EventTagViz output: one histogram per feature with its bins](example/results/evtag_viz.png)

## AT::Task

`EventTagTask` is an `AnalysisTree::Task` that writes the same tag files as `EventTagCodec encode`, but inside the AnalysisTree `TaskManager`, so tagging can run in the same pass as other tasks. It is built by default (`-DEVENTTAGGER_BUILD_TASK=ON`).

ROOT needs the EventTagger and AnalysisTree libraries and headers on its paths. Load them once per shell:

```bash
source path_to_EventTagger/EventTagger/build/evtag_env.sh                 # build tree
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

## Output

After tagging your data you will get one `<run>.evtag.root` file for each run binary. It consists of 3 elements:

1. `evTree`: a `TTree` where the tags for each event in a run are stored.
2. `norm`: a `vector` that has the normalisation values inside of it. If none were provided, it consists of ones.
3. `ReadMe`: a `TMacro` that describes the configuration that was used. To see it, use `ReadMe->Print()` inside a ROOT session.

# Filtering

Filtering allows you to select only the events that fall under restrictions that can be derived from an EventTag. You can select events by their tag in your own code. It works on the tag files written by `EventTagCodec encode` or `EventTagTask`, or on the tag of the current event while `EventTagTask` runs. You can filter data in a plain ROOT macro or inside your `AT::Task`.


## ROOT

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

- **Distance:** `Pass(tag)` is true when `tag` is at most the given distance from the center.
- **Norm:** a distance cut can weigh the axes, see [Normalised distance](#normalised-distance).
- **Any bin:** write `--` for an axis in the center. That axis is not cut on and adds nothing to the distance. It works with both the distance and the box.
- **Box:** give one width per axis instead of a distance. Every axis must be within its width of the center, |bin − center| ≤ width. The widths need exactly one entry per axis, `--` axes included (their width is ignored), and none may be negative. Widths are symmetric around the center, so a window with no middle bin, like 3..6, needs a cut of your own with `BinOf` (`tag/EventTagLayout.hpp`).

`Pass` throws an exception for a tag with more axes than the center. `Distance2(tag)` gives the squared distance to the center over the axes that are cut on, for every kind of cut.

To list the passing events of one tag file, `NearEvents` walks it and yields each entry that passes with its tag and squared distance:

```cpp
NearEvents near("evtag_out/00001.evtag.root", TagFilter("04--03", {1, 0, 0}));
for (NearEvent e; near.Next(e);) std::cout << e.entry << " " << e.tag << " " << e.distance2 << "\n";
```

## Normalised distance

One bin means something different on each axis, so a distance cut divides the bin difference on each axis by the axis's norm: distance² = Σ ((bin − center) / norm)². A larger norm makes an axis count less.

The norm comes from the tag files, where it is stored from the config when they are encoded. `NearEvents` and `TagSelection` read it by themselves, so there is nothing to pass. To use other numbers, give them to the filter, one per axis in config order; they win over the tag file:

```cpp
const TagFilter own_norm("040203", 1., {2, 1, 1});
own_norm.Pass(60203);                    // true: two bins away on axis 0, distance 2 / 2 = 1
own_norm.Pass(40403);                    // false: two bins away on axis 1, distance 2
```

The norm needs exactly one value per axis, `--` axes included (their norm is ignored), and each must be a finite number above 0. `Distance2` and `NearEvents` give the normalised squared distance. The box takes no norm: its widths are always in bins. Encode all files you read together with the same config, or the same cut means something different in each.

## AT::Task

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

`AddTagFriend` throws an exception if an input has no tag file, if the list has another number of files than the chain has inputs, or if a tag file's run name isn't its input's. On each new input file `TagSelection` checks that the tag file is the input's (same run name) and has as many entries, and throws an exception if not. The friend is a plain ROOT friend, so `evTree.evtag` also works in `chain->Draw` and `chain->GetEntries(selection)`. The chain owns the tag chain and deletes it with itself.

With `EventTagTask` in the same `TaskManager`, take the tag from it instead and skip the tag files: `TagSelection(TagFilter("040203", 1.), *tagger)`, with the tagger added before your task.

Any of the three cuts goes into `TagSelection`. To fill several regions in one pass, add one task per region:

```cpp
man->AddTask(new MyTask(TagSelection(TagFilter("040203", 1.))));          // near the point (4, 2, 3)
man->AddTask(new MyTask(TagSelection(TagFilter("04----", {0, 0, 0}))));    // axis 0 in bin 4, the rest free
man->AddTask(new MyTask(TagSelection(TagFilter("----03", {0, 0, 2}))));    // axis 2 in 1..5, the rest free
```

A task that already has the tag, from `tagger->GetTag()` or its own reading, can call the filter directly: `if (cut.Pass(tag))`. Such a filter reads no tag file, so its norm is all ones unless you give it one; `TagSelection` takes care of that for you.

The `TaskManager` still reads every event; `Pass()` only lets `Exec()` skip the ones that fail.


### Multiple Filters

If you want a complex condition, you can pass multiple filters to your task. This one selects an event if at least one of its filters passes:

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

And then just pass multiple filters:

```cpp
man->AddTask(new MyMultiTask({
    TagFilter("040203", 1.),
    TagFilter("04----", {0, 0, 0}),
    TagFilter("----03", {0, 0, 2}),
}));
```

To select an event only if every filter passes, start with `pass = true` and use `pass = pass && s.Pass()`.

### Optimization

To read faster in your own macro, turn off the branches no task uses, after `TaskManager::Init` (the `TaskManager` reads every branch by default, and `SimParticles` alone is most of the data), and turn on ROOT's implicit multithreading before it, since `Init` creates the chain:

```cpp
ROOT::EnableImplicitMT(4);
man->Init({"files.txt"}, {"rTree"});
man->GetChain()->SetBranchStatus("SimParticles*", false);
man->Run(-1);
```

On the example data, reading takes 510 µs per event with every branch, 233 without `SimParticles`, 290 with `ImplicitMT(4)` and 137 with both. Turn off only branches that none of your tasks read, `EventTagTask` included: a task that reads a turned-off branch silently sees stale values. Multithreading only pays off for big events: with just the event headers it makes reading about 6× slower.

# Integration

This chapter shows how to use EventTagger in your own code, step by step. First choose your case:

| Your code | What you need |
|---|---|
| Only a ROOT macro, nothing to compile | [ROOT macro](#root-macro) |
| Your own task in a project with a `CMakeLists.txt` | [Your own CMake project](#your-own-cmake-project) |

In both cases the input files must be tagged already, see [Tagging an event](#tagging-an-event).

## ROOT macro

1. Tell ROOT where EventTagger is. Do it once in every new terminal:

   ```bash
   source path_to_EventTagger/EventTagger/build/evtag_env.sh
   ```

2. Add these lines at the top of your macro:

   ```cpp
   #include "EventTagSelection.hpp"

   R__LOAD_LIBRARY(libEventTagTask)
   ```

Now `TagFilter`, `TagSelection`, `AddTagFriend` and `EventTagTask` work in the macro. A full example is in [Filtering](#filtering).

## Your own CMake project

The example project has a task `MyTask` that counts the events near the tag `040203`:

```
my_project/
├── CMakeLists.txt
├── MyTask.hpp
├── MyTask.cpp
└── run.C
```

### 1. Install EventTagger

Do this once, in the EventTagger folder, after [building](#2-building) it:

```bash
cmake --install build --prefix $HOME/opt/eventtagger
```

Run it again whenever you update and rebuild EventTagger.

### 2. Add EventTagger to your `CMakeLists.txt`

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

### 3. Use the selection in your task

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

### 4. Build your project

```bash
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=$HOME/opt/eventtagger \
  -DAnalysisTree_DIR=/path/to/AT/install/lib/cmake/AnalysisTree
cmake --build build -j
```

Use `$HOME`, not `~`: in `-DNAME=~/...` the `~` is not replaced by your home folder. If you already pass a `CMAKE_PREFIX_PATH`, add the new folder after a semicolon, in quotes: `"-DCMAKE_PREFIX_PATH=/first/path;$HOME/opt/eventtagger"`.

### 5. Run it from a macro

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

## Common errors

| Error | Cause and fix |
|---|---|
| `No rule to make target '.../libEventTagTask'` | The library is given as a path without its `.so` or `.dylib` ending, so `make` can't find the file and tries to build it. Remove the path and link `EventTagger::Task`. |
| `Could not find a package configuration file provided by "EventTagger"` | EventTagger isn't installed, or CMake doesn't know where. Do steps 1 and 4. |
| `'EventTagSelection.hpp' file not found` while compiling | `EventTagger::Task` isn't linked to the library your task is in. Do step 2. |
| `'EventTagSelection.hpp' file not found` (or `'AnalysisTree/TaskManager.hpp'`) while running a macro | ROOT doesn't know where EventTagger is. `source evtag_env.sh` in this terminal. |
| `TagSelection: no friend tree 'evTree'` | `AddTagFriend` is missing. Call it after `Init`. |
| `AddTagFriend: no tag file ...` | This input isn't tagged yet, or the folder is wrong. |
| `no norm in ..., encode it again` | The tag file was made by an older EventTagger. Encode it again. |
