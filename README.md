# EventTagger

Three command-line tools for tagging events in [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree) files:

| Executable       | What it does                                                                      |
|------------------|-----------------------------------------------------------------------------------|
| `EventTagCodec`  | `encode`: bins chosen event-header fields into a tag per event and writes one `evtag.*` tag file per input; `decode`: turns tags given on the command line back into value intervals |
| `EventTagViz`    | Plots each tagged field with the bin edges and tag numbers drawn on top           |
| `EventTagFilter` | Lists the events whose tag is within a distance of a given tag                    |

All three are thin front ends of the **EventTag library** (`libEventTag`, CMake target `EventTagger::EventTag`). It holds the config parser, the tag format and the encode/decode logic, and other projects can use it too. See [Using the library from another project](#using-the-library-from-another-project).

The encoder is also available as an AnalysisTree task, `EventTagTask` (library `libEventTagTask`, target `EventTagger::Task`). The AnalysisTree `TaskManager` runs it, the same way dileptonanalysis runs `DileptonTask`. Building it is optional. See [EventTagTask](#eventtagtask-taskmanager).

### Source layout

```text
EventTagger/
  src/lib/    libEventTag (EventTagger::EventTag)
              tag/EventTagLayout.hpp      kDigitsPerAxis, kAxisBase, kMaxAxes, AppendBin, BinOf, Bins (the ULong64_t digit layout)
              config/EventTagConfig.hpp   TagAxis, Config, ReadConfig (yaml-cpp)
              format/EventTagFormat.hpp   FormatTag, ParseTag ("070401")
              codec/EventTagCodec.hpp     Encode (values -> one ULong64_t tag), AxisCoverage; DecodedBin, DecodeBin, Describe (bin index -> interval)
              distance/EventTagDistance.hpp   TagDistance, NearEvents (events of a tag file near a tag)
              input/EventTagInput.hpp     ReadFileList, FindTree, TreeBranchName, ReadField, ReadValues, ResolveFields, TreeHeaders
              output/EventTagOutput.hpp   TagFilePath, TagFileWriter, EncodeFile (the tag file, shared by encoder and task)
  src/task/   libEventTagTask (EventTagger::Task): EventTagTask.hpp/.cpp, EventTagLinkDef.h -> ROOT dictionary
  src/apps/   EventTagCodec.cpp, EventTagViz.cpp, EventTagFilter.cpp (argv parsing + printing),
              EventTagDraw.hpp/.cpp (EventTagViz's plots)
  macro/      run_evtag.C: EventTagTask through the TaskManager
  cmake/      EventTaggerConfig.cmake.in (find_package), evtag_env.sh.in
  tests/      ctest suite, see Running the tests
```

Each feature of the library has its own folder under `src/lib/`; the headers sit next to their sources and are installed to `<prefix>/include/EventTagger/<feature>/`. Include them by their path relative to `src/lib/`, e.g. `#include "config/EventTagConfig.hpp"`; `EventTagTask.hpp` is included by file name. The library needs ROOT, AnalysisTreeBase and yaml-cpp (yaml-cpp only privately). Only the task needs AnalysisTreeInfra (`TaskManager`) and rootcling.

---

## Building

### Requirements

- C++17 compiler, CMake ≥ 3.16
- ROOT 6, with the components Core, RIO, Tree, Hist, Gpad and Graf. It was tested with ROOT 6.40 from Homebrew.
- yaml-cpp, for the config file (`brew install yaml-cpp` on macOS). dileptonanalysis uses the same library.
- AnalysisTree, installed to `../AT/install`. That's the default; other locations are covered below.

### 1. Install AnalysisTree (once)

```bash
cd /path/to/eventTagger/AT
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=$PWD/install
cmake --build build -j
cmake --install build
```

### 2. Build EventTagger

```bash
cd /path/to/eventTagger/EventTagger
cmake -S . -B build                       # Release by default
cmake --build build -j
```

The executables and libraries end up directly in `build/`: `build/EventTagCodec`, `build/EventTagViz`, `build/EventTagFilter`, `build/libEventTag.dylib` and, with the task, `build/libEventTagTask.dylib` plus its dictionary files and `build/evtag_env.sh`.

If AnalysisTree is installed somewhere else, point CMake at its config directory:

```bash
cmake -S . -B build -DAnalysisTree_DIR=/my/at/install/lib/cmake/AnalysisTree
```

Other options:

| Option                            | Default   | Meaning                                                                 |
|-----------------------------------|-----------|-------------------------------------------------------------------------|
| `-DCMAKE_BUILD_TYPE=Debug`        | `Release` | build type                                                              |
| `-DEVENTTAGGER_BUILD_TASK=OFF`    | `ON`      | skip `EventTagTask`: no AnalysisTreeInfra/TaskManager, no rootcling dictionary, no `libEventTagTask`, no `evtag_env.sh`; the task tests are skipped |
| `-DEVENTTAGGER_BUILD_APPS=OFF`    | `ON`      | skip the three executables (library only)                               |
| `-DEVENTTAGGER_TESTS=OFF`         | `ON` if top-level | skip building the tests. They are never built when EventTagger is added with `add_subdirectory` |

Without the task, AnalysisTree is still needed, but only `AnalysisTreeBase`:

```bash
cmake -S . -B build-notask -DEVENTTAGGER_BUILD_TASK=OFF
cmake --build build-notask -j
```

### 3. Install (optional)

```bash
cmake --install build --prefix /my/prefix
```

This installs `bin/EventTag{Codec,Viz,Filter}`, `lib/libEventTag*` (with the task's `_rdict.pcm` and `.rootmap`), the headers in `include/EventTagger/` (library headers in `include/EventTagger/<feature>/`), the CMake package in `lib/cmake/EventTagger/`, and, with the task, `share/EventTagger/macro/run_evtag.C` and `share/EventTagger/evtag_env.sh`.

### 4. Run the tests (optional)

```bash
cmake --build build && (cd build && ctest --output-on-failure)
```

The tests need no external data: `tests/common/` writes small AnalysisTree files with known values (`WriteTree`, `SampleSpec`) and YAML configs from strings (`WriteYaml`). Each folder in `tests/` is one ctest label:

| Label    | What it checks |
|----------|----------------|
| `common` | the test fixtures themselves |
| `config` | `ReadConfig`: comments, required and unknown keys, empty values, duplicate keys, `range`+`width` and `edges` binning, edge rules, 9-axis and 98-bin limits, error messages |
| `input`  | branch and field lookup, field types, reading values, missing branches/fields/trees, file lists |
| `tag`    | digit layout, `AppendBin`, `Bins`, `BinOf` |
| `format` | `FormatTag` / `ParseTag` and their errors |
| `codec`  | exact tags from `Encode` and `EncodeFile`, a random round trip `Encode` → `FormatTag` → `ParseTag` → `DecodeBin`, decode errors |
| `distance` | `TagDistance`, `NearEvents` on written tag files, missing file/tree/branch |
| `output` | `TagFileWriter`, `TagFilePath`, the tag file layout, alignment as a friend tree, read and write errors |
| `task`   | `EventTagTask` in the `TaskManager`: alone, before and after another task, several files, files with different Configurations, empty files, skipped events, and `macro/run_evtag.C`. Only with `EVENTTAGGER_BUILD_TASK=ON` |
| `build`  | `build.task_off`: configures, builds and tests a copy with `EVENTTAGGER_BUILD_TASK=OFF` |
| `todo`   | `<label>.todo`: test cases named `todo: ...` for features that don't exist yet; they are expected to fail |

```bash
cd build
ctest -LE todo              # everything that should pass
ctest -L config             # one label
ctest -L todo               # what is still to be implemented
```

---

## The config file (YAML)

All three tools take `-i config.yaml`. The config is parsed with [yaml-cpp](https://github.com/jbeder/yaml-cpp). Here's an example (`config.yaml`):

```yaml
input:
  filelist: files.txt   # list of AnalysisTree files, one per line; -f overrides
  tree: rTree           # required: name of the TTree in each input file

output:
  dir: evtag_out        # output folder; -o overrides; created if missing

tags:
  # uniform bins: range + width -> 8 bins: [0,2) [2,4) ... [14,16)
  - {name: b,   branch: SimEventHeader, field: b,      range: [0.0, 16.0], width: 2.0}
  # explicit edges
  - {name: psi, branch: SimEventHeader, field: psi_RP, edges: [0.0, 1.5708, 3.1416, 4.7124, 6.2832]}
  - {name: M,   branch: RecEventHeader, field: M,      edges: [0, 50, 100, 200, 400, 1000]}
```

A tag entry can also be written in block style:

```yaml
tags:
  - name: b
    branch: SimEventHeader
    field: b
    range: [0.0, 16.0]
    width: 2.0
```

- Each entry of `tags` becomes one axis (`TagAxis`) of the tag, in the order the entries appear in the file.
- `branch` must be an event-header branch, and `field` must be one of its fields. Fields can be float, double, int or bool. To list the available branches and fields, print the file's `Configuration`.
- `name` is optional and defaults to the field name.
- Give the binning either as `range: [lo, hi]` plus `width: w`, or as strictly increasing, finite `edges: [e0, ..., eN]`. If both are given, `edges` wins. `width` must divide `hi - lo` evenly (up to a relative 1e-9); `range: [0, 1], width: 0.3` is an error. The edges built from `range`+`width` are rounded to the decimals of `lo`, `hi` and `width`, so `range: [-0.3, 0.3], width: 0.1` gives exactly the same edges as `edges: [-0.3, -0.2, -0.1, 0, 0.1, 0.2, 0.3]`.
- Axis names (`name`, or `field` when `name` is missing) must be unique.
- At most 9 axes (`kMaxAxes`). Other keys in an entry (a typo like `edge:`) are an error.
- A value of the wrong type (for example a non-number in `edges`) is an error naming the tag and the key, with its line and column.
- `input.tree` is required. Allowed keys are `input`, `output`, `tags` at the top, `tree` and `filelist` in `input`, `dir` in `output`; anything else is an error. So are duplicate keys and keys with an empty value (`dir:`, `branch: ~`, `name: ""`).
- A leading `~` in `input.filelist` and `output.dir` means the home folder.

The edges are also checked against each input file, by both the encoder and the task:

- On an int or bool field, every edge must be a whole number (`50` or `50.0`). A fractional edge like `49.5` is an error that names the tag and the whole number that bins the same (`50`). This also applies to edges built from `range`+`width`.
- If no value of a tag in a file falls inside its edges (every value is underflow, overflow or NaN), the file is an error: the message names the file and the tag and gives the smallest and largest value seen, and no tag file is kept for it. One value inside the edges is enough; files with no events are not checked.

### Tag numbering

Each tag element is a bin index, following the ROOT convention:

| Index   | Meaning                                         |
|---------|-------------------------------------------------|
| `0`     | underflow: value < e0                           |
| `1..N`  | bin i: e(i-1) ≤ value < e(i)                    |
| `N+1`   | overflow: value ≥ eN, and also NaN              |

No event is ever dropped. An event's tag is one `ULong64_t`, two decimal digits per tag with the first tag in the most significant digits: tag = bin_1·100^(n-1) + … + bin_n. Bins 7, 4, 1 give `70401`. Written as text it is zero-padded to two digits per tag, in config order (`XXYYZZ...`): `070401` means b in bin 7, psi in bin 4 and M in bin 1. A float field is compared with the edges rounded to float, so a float `0.7` lands in the bin that starts at the edge `0.7`. Each tag can have at most 98 bins (the overflow index N+1 must fit in two digits), and 9 tags (18 digits) fit in a `ULong64_t`; the config is rejected otherwise.

### File list

The file list has one AnalysisTree file path per line. Blank lines are skipped, and anything after `#` is ignored.

```text
# my files
/data/run1/00001.analysistree.root
/data/run1/00002.analysistree.root
```

---

## EventTagCodec encode

This mode tags every event in every input file.

```text
EventTagCodec encode -i config.yaml [-f files.txt] [-o output_dir]
```

| Flag | Meaning                                                          |
|------|------------------------------------------------------------------|
| `-i` | YAML config (required)                                           |
| `-f` | file list; overrides `input.filelist`                          |
| `-o` | output folder; overrides `output.dir`; created if missing      |

You need a file list and an output folder, either from these flags or from the config.

### Output

For each input `X.root`, the encoder writes the tag file `<output_dir>/evtag.X.root`. Only the file name is used, so two inputs with the same file name in one job (e.g. `run1/X.root` and `run2/X.root`) would write the same tag file: the encoder and the task stop with an error naming both inputs before anything is written. Run such inputs as separate jobs with different output dirs. The tag file holds nothing but the tags:

- one `TTree`, named like the input tree (`input.tree`, e.g. `rTree`)
- one branch in it, `evtag` (leaf `evtag/l`, a `ULong64_t`): the event's tag, e.g. `70401` for bins 7, 4, 1
- one entry per input event, in the input's order

No input branches, no `Configuration` and no other objects are copied. Read the tags next to the input with `AddFriend`:

```cpp
TFile f("00001.analysistree.root");
auto* t = f.Get<TTree>("rTree");
t->AddFriend("rTree", "evtag_out/evtag.00001.analysistree.root");
t->Draw("evtag % 100");          // bin of the last tag
t->Draw("evtag / 100 % 100");    // bin of the tag before it
```

`EventTagTask` writes the same files (see below). In code, `BinOf(tag, cfg.axes.size(), k)` gives the bin of tag `k`, and `DecodeBin` its interval.

### Example

```bash
./build/EventTagCodec encode -i config.yaml -f files.txt -o evtag_out
# Tagging ../example_data/00001/00001.analysistree.root
#   1000 events -> evtag_out/evtag.00001.analysistree.root
```

If `input.filelist` and `output.dir` are both set in the config, `./build/EventTagCodec encode -i config.yaml` is enough.

> ROOT may print `TStreamerInfo` checksum warnings for the example data. They come from
> the AnalysisTree version that wrote the file. The tagged event-header fields are read correctly,
> and the task round-trip tests (`codec.task.*`) check that.

---

## EventTagCodec decode

This mode maps tags back to the value ranges they stand for. Use the same config that `encode` used.

```text
EventTagCodec decode -i config.yaml TAG [TAG ...]
```

| Flag | Meaning                                                          |
|------|------------------------------------------------------------------|
| `-i` | YAML config (required)                                           |
| `-h` | help                                                             |

A TAG has exactly two digits per entry of `tags`, in config order, with a leading `0` for indices 0–9 (`XXYYZZ...`), for example `070401` for bins 7, 4, 1. No separators.

### Decoding tags on the command line

```bash
./build/EventTagCodec decode -i config.yaml 070401 000106
```
```text
tag 070401
  SimEventHeader.b       12 <= b < 14  (bin 7 of 8)
  SimEventHeader.psi_RP  4.7124 <= psi < 6.2832  (bin 4 of 4)
  RecEventHeader.M       0 <= M < 50  (bin 1 of 5)
tag 000106
  SimEventHeader.b       b < 0  (underflow)
  SimEventHeader.psi_RP  0 <= psi < 1.5708  (bin 1 of 4)
  RecEventHeader.M       M >= 1000  (overflow or NaN)
```

`decode` stops with an error if a tag has non-digits, is not exactly two digits per config tag long, or has an index above that tag's overflow index N+1.

---

## EventTagViz

This tool shows how a config's binning splits the actual data. Use it to check or tune bin edges before encoding.

```text
EventTagViz -i config.yaml [-f files.txt] [-o output_dir]
```

The flags are the same as for `EventTagCodec encode`.

For each entry of `tags`, it draws one pad containing:
- a 200-bin histogram of the raw field values from all input files
- a dashed line at every bin edge
- the tag number written in each section: `0` to the left, `1..N` between the edges, `N+1` to the right

The plot's x axis extends 10% beyond the outermost edges, so the underflow and overflow regions are visible. All pads go on one canvas, saved as `<output_dir>/evtag_viz.pdf` and `<output_dir>/evtag_viz.png`.

```bash
./build/EventTagViz -i config.yaml -f files.txt -o evtag_out
# Reading ../example_data/00001/00001.analysistree.root
#   1000 events
# ... evtag_viz.pdf has been created
# ... evtag_viz.png has been created
```

---

## EventTagFilter

```text
EventTagFilter -i config.yaml -t TAG -d DISTANCE
```

Reads the tag file of each input in `input.filelist` (`<output.dir>/evtag.<input file name>`, as the encoder writes them) and prints every event whose tag is at most `DISTANCE` from `TAG`. The distance is Euclidean in bin indices: `070401` and `070302` are `sqrt(2)` apart. It is compared and printed squared (no square root is taken), so that pair prints `2`. `TAG` is checked against the config (two digits per axis, no bin above its axis's overflow bin), and `DISTANCE` must be a number >= 0. The tags in the files are not checked: giving tag files made with this config is up to you.

One line per passing event on stdout (tag file, entry, tag, squared distance); the count goes to stderr:

```bash
./build/EventTagFilter -i config.yaml -t 070401 -d 1
# evtag_out/evtag.00001.analysistree.root  0  070401  0
# evtag_out/evtag.00001.analysistree.root  6  070301  1
# ...
# 438 events within distance 1 of 070401
```

## EventTagTask (TaskManager)

`EventTagTask` (`src/task/EventTagTask.hpp/.cpp`) is an `AnalysisTree::Task` that does the encoder's job inside the AnalysisTree `TaskManager`. It reads the same config and writes the same tag files: one `<output_dir>/evtag.<input file name>` per input file, with the one-branch `evtag` tree described in [Output](#output). For the same input, the task's and the encoder's tag files hold the same tree, branch and values (the `task` tests compare them). Use the task when the tagging should run in the same event loop as other tasks.

It is built when `EVENTTAGGER_BUILD_TASK` is `ON` (the default). Run it with the macro `macro/run_evtag.C`:

```bash
source build/evtag_env.sh     # library and header paths for ROOT (like dileptonanalysis' config.sh)
root -l -b -q 'macro/run_evtag.C("config.yaml")'                               # file list / dir from the config
root -l -b -q 'macro/run_evtag.C("config.yaml", "files.txt", "evtag_out")'       # explicit file list and output folder
```

`root -q` exits with the macro's return value: 0 on success, 1 for a bad config (e.g. 10 tags) or an error thrown by the `TaskManager` or the task (e.g. no output folder). For a bad config nothing is written.

After `cmake --install`, use `source <prefix>/share/EventTagger/evtag_env.sh` and `<prefix>/share/EventTagger/macro/run_evtag.C` instead.

The macro hands the file list to `TaskManager::Init` as it is, so AnalysisTree's rules apply to it: one file path per line, no `#` comments or blank lines (those are only skipped by `EventTagCodec`). A missing or unreadable file is reported by AnalysisTree, not by the macro. The `TaskManager` itself writes no output file: the macro doesn't call `SetOutputName`. The task writes the tag files itself.

How the macro uses it (the same steps as `run_dilepton.C`):

```cpp
auto* task = new EventTagTask("config.yaml"); // loads the config NOW: the tag branches become the task's input branches
                                             // (a bad config throws std::runtime_error here); nothing else is needed before Init
task->SetOutputDir("evtag_out");             // optional, default output.dir from the config

auto* man = AnalysisTree::TaskManager::GetInstance();
man->AddTask(task);                          // the TaskManager owns the task
man->Init({"files.txt"}, {"rTree"});         // -> EventTagTask::Init(): resolve fields, find the header branches
man->Run(-1);                                // -> EventTagTask::Exec() per event: tag it, write it to the tag file
                                             //    of the chain's current input file (a new file when the chain moves on)
man->Finish();                               // -> EventTagTask::Finish(): closes the last tag file
```

For every new input file the task looks the fields up again in that file's `Configuration`, so files whose branches list the fields in a different order are tagged correctly; a file without a field is an error naming the file and the tag. An input file with no events gets a tag file with 0 entries.

`EventTagTask` must see every event, so that each tag file lines up entry by entry with its input. Event cuts on `EventTagTask` (put them on the other tasks) and partial runs (`Run(n)` that stops inside a file, `Run(from, n)`) are errors: the incomplete tag file is deleted. `run_evtag.C`'s last argument `n_events` must therefore stay `-1` (all events) or end exactly at the end of a file.

If another task sets an output file with `SetOutputName`, the `TaskManager` writes that file as usual; the tag files are separate from it.

### Using EventTagTask with other tasks

Add `EventTagTask` first, then the tasks that use the tag, all before `man->Init(...)`. The `TaskManager` calls `Exec()` in the order the tasks were added, so a later task reads the current event's tag with `GetTag()` in its own `Exec()`:

```cpp
class MyTask : public AnalysisTree::Task {
 public:
  explicit MyTask(const EventTagTask& tagger) : fTagger(tagger) { AddInputBranch("VtxTracks"); }
  void Exec() override { const ULong64_t tag = fTagger.GetTag(); /* ... */ }
  // Init(), Finish() ...
 private:
  const EventTagTask& fTagger;
};

auto* tagger = new EventTagTask("config.yaml");
man->AddTask(tagger);                // first
man->AddTask(new MyTask(*tagger));   // then the readers
```

Each task's input branches are loaded, so the readers can use branches the tag config doesn't mention. A task added before `EventTagTask` sees the previous event's tag (0 for the first event). The `task.cross.after` and `task.cross.before` tests check both orders.

Event filters: the `TaskManager` skips a task's `Exec()` for events its `SetEventCuts` rejects. Event cuts on `EventTagTask` therefore give a shorter tag file whose entries no longer line up with the input entry numbers, and for a skipped event `GetTag()` still returns the last tagged event's tag.

Setup allocates once (config, header pointers, the open tag file); the per-event work in `Exec()` doesn't allocate.

---

## Typical workflow

```bash
./build/EventTagViz          -i config.yaml -f files.txt -o evtag_out   # 1. check the binning, adjust config.yaml
./build/EventTagCodec encode -i config.yaml -f files.txt -o evtag_out   # 2. tag the events
./build/EventTagCodec decode -i config.yaml 070401                       # 3. decode a tag
```

## Using the library from another project

The library and the task are CMake targets, `EventTagger::EventTag` and `EventTagger::Task`. You can get them in two ways.

**Installed, with `find_package`:**

```cmake
# cmake -S . -B build -DCMAKE_PREFIX_PATH=/my/prefix   (where EventTagger was installed)
find_package(EventTagger 0.2 REQUIRED)                 # or: REQUIRED COMPONENTS Task
target_link_libraries(myapp PRIVATE EventTagger::EventTag)
target_link_libraries(mytask PRIVATE EventTagger::Task) # only if EventTagger was built with the task
```

`EventTaggerConfig.cmake` finds ROOT and AnalysisTree again. By default it uses the AnalysisTree that EventTagger was built against, and `-DAnalysisTree_DIR=...` overrides that. `COMPONENTS Task` fails if the install has no task. `EVENTTAGGER_BUILD_TASK` tells you whether it has one.

**As a subproject, with `add_subdirectory`:**

```cmake
set(EVENTTAGGER_BUILD_TASK OFF CACHE BOOL "")   # optional: library + tools without TaskManager
add_subdirectory(EventTagger)
target_link_libraries(myapp PRIVATE EventTagger::EventTag)
```

EventTagger's tests aren't built in this mode.

A minimal program:

```cpp
#include "codec/EventTagCodec.hpp"     // Encode, DecodeBin, Describe
#include "config/EventTagConfig.hpp"   // TagAxis, Config, ReadConfig
#include "format/EventTagFormat.hpp"   // FormatTag, ParseTag
#include "tag/EventTagLayout.hpp"      // AppendBin, BinOf, Bins

const Config cfg = ReadConfig("config.yaml");
const std::array<double, kMaxAxes> values{13.0, 5.0, 42.0};           // one value per axis, config order
const ULong64_t tag = Encode(cfg, values);                            // 70401
const std::string text = FormatTag(cfg, tag);                         // "070401"
for (std::size_t k = 0; k < cfg.axes.size(); ++k)
  std::cout << Describe(DecodeBin(cfg.axes[k], BinOf(ParseTag(cfg, text), cfg.axes.size(), k))) << "\n";
```

The library API:
- `ReadConfig`: reads and checks the config
- `tag/EventTagLayout.hpp` (no config needed): `kDigitsPerAxis` (2), `kAxisBase` (100), `kMaxAxes` (9); `config/` adds `kMaxBin` (99)
- `TagAxis::Bin(x)`: value → bin index on one axis
- `Encode(cfg, values)`: a whole event → one `ULong64_t` tag; `values` is a `std::array<double, kMaxAxes>` with the value of axis `k` at index `k`. `ReadValues(headers, cfg)` (`input/`) reads that array from the event headers of the current entry. `AppendBin(tag, bin)` (`tag/`) is the step (`tag * 100 + bin`)
- `BinOf(tag, n_axes, k)`: bin index of axis `k` of an `n_axes`-axis tag; `Bins(tag, n_axes)`: all indices as a `std::array<int, kMaxAxes>` (unused slots 0). Pass `cfg.axes.size()` as `n_axes`
- `FormatTag(cfg, tag)` and `ParseTag(cfg, text)`: convert between a tag and its `"070401"` text form (exactly 2 digits per axis; `ParseTag` throws `std::runtime_error` on anything else)
- `DecodeBin`, `Describe`: index → interval, and its text
- `TagDistance(a, b)` (`distance/EventTagDistance.hpp`): Euclidean distance between two tags, in bin units, over their 2-digit groups (no config needed)

Encoding, decoding and `TagDistance` don't allocate; only the config and the text functions (`FormatTag`, `ParseTag`, `Describe`) use heap memory.
- the AnalysisTree input helpers (`ReadFileList`, `FindTree`, `ResolveFields`, `ReadField`, `TreeHeaders`, …)
- the tag file: `TagFilePath(out_dir, in_path)`, `TagFileWriter` (`Open`, `Fill`, `Close`), `EncodeFile(in_path, cfg, out_dir)`

The names are in the global namespace, as before the split into a library.
