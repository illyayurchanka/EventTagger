# EventTagger

Three command-line tools for tagging events in [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree) files:

| Executable        | What it does                                                                      |
|-------------------|-----------------------------------------------------------------------------------|
| `EventTagEncoder` | Bins chosen event-header fields into a tag per event; writes `evtag.*.root` copies and a CSV database |
| `EventTagDecoder` | Turns tags given on the command line back into value intervals                    |
| `EventTagViz`     | Plots each tagged field with the bin edges and tag numbers drawn on top           |

All three read the same YAML config, parsed by the shared header `EventTagCommon.hpp`.

The encoder is also available as an AnalysisTree task, `EventTagTask` (library `libEventTagTask`). The AnalysisTree `TaskManager` runs it, the same way dileptonanalysis runs `DileptonTask`. See [EventTagTask](#eventtagtask-taskmanager).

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

The executables end up in `build/`: `build/EventTagEncoder`, `build/EventTagDecoder` and `build/EventTagViz`.

If AnalysisTree is installed somewhere else, point CMake at its config directory:

```bash
cmake -S . -B build -DAnalysisTree_DIR=/my/at/install/lib/cmake/AnalysisTree
```

Other options:

| Option                         | Default   | Meaning                       |
|--------------------------------|-----------|-------------------------------|
| `-DCMAKE_BUILD_TYPE=Debug`     | `Release` | build type                    |
| `-DEVENTTAGGER_TESTS=OFF`      | `ON`      | skip building the tests       |

### 3. Run the tests (optional)

```bash
cmake --build build && (cd build && ctest --output-on-failure)
```

The end-to-end tests use `../example_data/00001/00001.analysistree.root`. If that file is missing, they are skipped with a warning.

---

## The config file (YAML)

All three tools take `-i config.yaml`. The config is parsed with [yaml-cpp](https://github.com/jbeder/yaml-cpp). Here's an example (`config.yaml`):

```yaml
input:
  filelist: files.txt   # list of AnalysisTree files, one per line; -f overrides
  tree: rTree           # required: name of the TTree in each input file

output:
  dir: evtag_out        # output folder; -o overrides; created if missing
  csv: evtag.db.csv     # name of the CSV database inside the output folder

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

- Each entry of `tags` becomes one element of the tag, in the order the entries appear in the file.
- `branch` must be an event-header branch, and `field` must be one of its fields. Fields can be float, double, int or bool. To list the available branches and fields, print the file's `Configuration`.
- `name` is optional and defaults to the field name.
- Give the binning either as `range: [lo, hi]` plus `width: w`, or as sorted `edges: [e0, ..., eN]`. If both are given, `edges` wins.
- A value of the wrong type (for example a non-number in `edges`) is an error, reported with its line and column.

### Tag numbering

Each tag element is a bin index, following the ROOT convention:

| Index   | Meaning                                         |
|---------|-------------------------------------------------|
| `0`     | underflow: value < e0                           |
| `1..N`  | bin i: e(i-1) ≤ value < e(i)                    |
| `N+1`   | overflow: value ≥ eN, and also NaN              |

No event is ever dropped. A full tag is written as two digits per tag, zero-padded, in config order (`XXYYZZ...`): `070401` means b in bin 7, psi in bin 4 and M in bin 1. So each tag can have at most 98 bins (the overflow index N+1 must fit in two digits); the config is rejected otherwise.

### File list

The file list has one AnalysisTree file path per line. Blank lines are skipped, and anything after `#` is ignored.

```text
# my files
/data/run1/00001.analysistree.root
/data/run1/00002.analysistree.root
```

---

## EventTagEncoder

This tool tags every event in every input file.

```text
EventTagEncoder -i config.yaml [-f files.txt] [-o output_dir]
```

| Flag | Meaning                                                          |
|------|------------------------------------------------------------------|
| `-i` | YAML config (required)                                           |
| `-f` | file list; overrides `input.filelist`                          |
| `-o` | output folder; overrides `output.dir`; created if missing      |

You need a file list and an output folder, either from these flags or from the config.

### Output

For each input `X.root`, the encoder writes `<output_dir>/evtag.X.root`. This is a full copy of the input, with two extra branches and an updated `Configuration`:

- `EventTag.`: an `AnalysisTree::EventHeader` holding one int field per tag, named `evtag_<name>`.
- `evtag`: a `std::vector<int>` with all bin indices in config order.

It also writes one CSV database for all input files, `<output_dir>/<csv>`:

```text
file,entry,evtag,evtag_b,evtag_psi,evtag_M
evtag.00001.analysistree.root,0,070401,7,4,1
evtag.00001.analysistree.root,1,070401,7,4,1
```

### Example

```bash
./build/EventTagEncoder -i config.yaml -f files.txt -o evtag_out
# Tagging ../example_data/00001/00001.analysistree.root
#   1000 events -> evtag_out/evtag.00001.analysistree.root
```

If `input.filelist` and `output.dir` are both set in the config, `./build/EventTagEncoder -i config.yaml` is enough.

> ROOT may print `TStreamerInfo` checksum warnings for the example data. They come from
> the AnalysisTree version that wrote the file. The tagged event-header fields are read correctly,
> and the round-trip test (`decode.e2e_roundtrip`) checks that.

---

## EventTagDecoder

This tool maps tags back to the value ranges they stand for. Use the same config that the encoder used.

```text
EventTagDecoder -i config.yaml TAG [TAG ...]
```

| Flag | Meaning                                                          |
|------|------------------------------------------------------------------|
| `-i` | YAML config (required)                                           |
| `-h` | help                                                             |

A TAG has exactly two digits per entry of `tags`, in config order, with a leading `0` for indices 0–9 (`XXYYZZ...`), for example `070401` for bins 7, 4, 1. No separators. You can copy a tag straight from the `evtag` column of the encoder's CSV database.

### Decoding tags on the command line

```bash
./build/EventTagDecoder -i config.yaml 070401 000106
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

The decoder stops with an error if a tag has non-digits, an odd length, the wrong number of indices or an index is out of range.

---

## EventTagViz

This tool shows how a config's binning splits the actual data. Use it to check or tune bin edges before encoding.

```text
EventTagViz -i config.yaml [-f files.txt] [-o output_dir]
```

The flags are the same as for `EventTagEncoder`.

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

## EventTagTask (TaskManager)

`EventTagTask` (`EventTagTask.hpp/.cpp`) is an `AnalysisTree::Task` that does the encoder's job inside the AnalysisTree `TaskManager`. It reads the same config and uses the same bin convention. Use it when the tagging should run in the same event loop as other tasks, or when you want one merged output file that later tasks read.

Run it with the macro `macro/run_evtag.C`:

```bash
source build/evtag_env.sh     # library and header paths for ROOT (like dileptonanalysis' config.sh)
root -l -b -q 'macro/run_evtag.C("config.yaml")'                               # file list / dir from the config
root -l -b -q 'macro/run_evtag.C("config.yaml", "files.txt", "evtag_out", 1000)' # explicit, first 1000 events
```

It writes these files into the output folder:

| File                       | Content |
|----------------------------|---------|
| `evtag.analysistree.root`  | one tree for **all** input files, named like `input.tree`, holding every input branch plus `EventTag.` (int fields `evtag_<name>`) and the updated `Configuration` |
| `<output.csv>`             | CSV database `file,entry,evtag,evtag_<name>...`, where `entry` is the entry in the merged tree |
| `evtag.filelist.txt`       | the input list as passed to the `TaskManager`; the macro removes `#` comments and blank lines, because AnalysisTree's `Chain` can't skip them |

The task's output differs from `EventTagEncoder`'s in three ways:
- one merged file instead of one `evtag.<input>` copy per input file
- no `evtag` `std::vector<int>` branch, because the `TaskManager` only creates AnalysisTree branches. The tag is in the `EventTag.` fields.
- the top-level objects of the input files other than `Configuration`/`DataHeader` are not copied

How the macro uses it (the same steps as `run_dilepton.C`):

```cpp
auto* task = new EventTagTask();
task->SetYamlCfg("config.yaml");             // loads the config NOW: the tag branches become the task's input branches
task->SetOutputFileName(out_file);           // only for the CSV 'file' column
task->SetCsvFileName("evtag_out/evtag.db.csv"); // optional, empty = no CSV

auto* man = AnalysisTree::TaskManager::GetInstance();
man->SetOutputName(out_file, "rTree");
man->SetWriteMode(AnalysisTree::eBranchWriteMode::kCopyTree); // copy every input branch
man->AddTask(task);                          // the TaskManager owns the task
man->Init({"files.txt"}, {"rTree"});         // -> EventTagTask::Init(): resolve fields, AddBranch(EventTag)
man->Run(-1);                                // -> EventTagTask::Exec() per event; TaskManager fills the tree
man->Finish();                               // -> EventTagTask::Finish(), then the file is written
```

To combine it with other tasks, add them with `AddTask` before `man->Init(...)`. They run in the order they were added, so a task added after `EventTagTask` can read the current tag with `GetTag()`. A later job can read the tags from the output file by field name, e.g. `GetBranchConfig("EventTag").GetFieldId("evtag_b")`.

**Input that is already tagged** (e.g. the task's own output) has an `EventTag` branch already. `run_evtag.C` detects this and calls `man->SetBranchesExclude({"EventTag"})` before `Init()`, so the old tags are replaced. In your own macro, do the same, or `EventTagTask::Init()` stops with an error instead of writing two `EventTag.` branches.

---

## Typical workflow

```bash
./build/EventTagViz     -i config.yaml -f files.txt -o evtag_out   # 1. check the binning, adjust config.yaml
./build/EventTagEncoder -i config.yaml -f files.txt -o evtag_out   # 2. tag the events
./build/EventTagDecoder -i config.yaml 7,4,1                        # 3. decode a tag
```

## Using the shared code

If you write your own code, `EventTagCommon.hpp` gives you the logic all three tools use:
- `ReadConfig`: reads the config
- `Tag::Bin`: value → index
- `FormatTag` and `ParseTag`: convert between a tag and its `"070401"` text form (2 digits per element)
- `CsvHeader`: the CSV database header line
- `TagDistance(a, b)`: Euclidean distance between two tags, in bin units
- the AnalysisTree input helpers (`ReadFileList`, `FindTree`, …)
