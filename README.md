# EventTagger

Three command-line tools for tagging events in [AnalysisTree](https://github.com/HeavyIonAnalysis/AnalysisTree) files:

| Executable        | What it does                                                                      |
|-------------------|-----------------------------------------------------------------------------------|
| `EventTagEncoder` | Bins chosen event-header fields into a tag per event; writes `evtag.*.root` copies and a CSV database |
| `EventTagDecoder` | Turns tags given on the command line back into value intervals                    |
| `EventTagViz`     | Plots each tagged field with the bin edges and tag numbers drawn on top           |

All three read the same TOML config, parsed by the shared header `EventTagCommon.hpp`.

---

## Building

### Requirements

- C++17 compiler, CMake ≥ 3.16
- ROOT 6, with the components Core, RIO, Tree, Hist, Gpad and Graf. It was tested with ROOT 6.40 from Homebrew.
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

## The config file (TOML)

All three tools take `-i config.toml`. Here's an example (`config.toml`):

```toml
[input]
filelist = "files.txt"     # list of AnalysisTree files, one per line; -f overrides
tree     = "rTree"         # required: name of the TTree in each input file

[output]
dir = "evtag_out"          # output folder; -o overrides; created if missing
csv = "evtag.db.csv"       # name of the CSV database inside the output folder

[[tag]]                    # uniform bins: range + width
name   = "b"
branch = "SimEventHeader"
field  = "b"
range  = [0.0, 16.0]
width  = 2.0               # -> 8 bins: [0,2) [2,4) ... [14,16)

[[tag]]                    # explicit edges
name   = "psi"
branch = "SimEventHeader"
field  = "psi_RP"
edges  = [0.0, 1.5708, 3.1416, 4.7124, 6.2832]

[[tag]]
name   = "M"
branch = "RecEventHeader"
field  = "M"
edges  = [0, 50, 100, 200, 400, 1000]
```

- Each `[[tag]]` block becomes one element of the tag, in the order the blocks appear in the file.
- `branch` must be an event-header branch, and `field` must be one of its fields. Fields can be float, double, int or bool. To list the available branches and fields, print the file's `Configuration`.
- `name` is optional and defaults to the field name.
- Give the binning either as `range = [lo, hi]` plus `width = w`, or as sorted `edges = [e0, ..., eN]`.

### Tag numbering

Each tag element is a bin index, following the ROOT convention:

| Index   | Meaning                                         |
|---------|-------------------------------------------------|
| `0`     | underflow: value < e0                           |
| `1..N`  | bin i: e(i-1) ≤ value < e(i)                    |
| `N+1`   | overflow: value ≥ eN, and also NaN              |

No event is ever dropped. A full tag is written like `7;4;1`, which means b in bin 7, psi in bin 4 and M in bin 1.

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
EventTagEncoder -i config.toml [-f files.txt] [-o output_dir]
```

| Flag | Meaning                                                          |
|------|------------------------------------------------------------------|
| `-i` | TOML config (required)                                           |
| `-f` | file list; overrides `[input] filelist`                          |
| `-o` | output folder; overrides `[output] dir`; created if missing      |

You need a file list and an output folder, either from these flags or from the config.

### Output

For each input `X.root`, the encoder writes `<output_dir>/evtag.X.root`. This is a full copy of the input, with two extra branches and an updated `Configuration`:

- `EventTag.`: an `AnalysisTree::EventHeader` holding one int field per tag, named `evtag_<name>`.
- `evtag`: a `std::vector<int>` with all bin indices in config order.

It also writes one CSV database for all input files, `<output_dir>/<csv>`:

```text
file,entry,evtag,evtag_b,evtag_psi,evtag_M
evtag.00001.analysistree.root,0,7;4;1,7,4,1
evtag.00001.analysistree.root,1,7;4;1,7,4,1
```

### Example

```bash
./build/EventTagEncoder -i config.toml -f files.txt -o evtag_out
# Tagging ../example_data/00001/00001.analysistree.root
#   1000 events -> evtag_out/evtag.00001.analysistree.root
```

If `[input] filelist` and `[output] dir` are both set in the config, `./build/EventTagEncoder -i config.toml` is enough.

> ROOT may print `TStreamerInfo` checksum warnings for the example data. They come from
> the AnalysisTree version that wrote the file. The tagged event-header fields are read correctly,
> and the round-trip test (`decode.e2e_roundtrip`) checks that.

---

## EventTagDecoder

This tool maps tags back to the value ranges they stand for. Use the same config that the encoder used.

```text
EventTagDecoder -i config.toml TAG [TAG ...]
```

| Flag | Meaning                                                          |
|------|------------------------------------------------------------------|
| `-i` | TOML config (required)                                           |
| `-h` | help                                                             |

A TAG has one index per `[[tag]]` block, separated by `;`, `,` or spaces (put it in quotes if it contains `;` or spaces), for example `7,4,1`, `"7;4;1"` or `"7 4 1"`. You can copy a tag straight from the `evtag` column of the encoder's CSV database.

### Decoding tags on the command line

```bash
./build/EventTagDecoder -i config.toml 7,4,1 "0;1;6"
```
```text
tag 7,4,1
  SimEventHeader.b       12 <= b < 14  (bin 7 of 8)
  SimEventHeader.psi_RP  4.7124 <= psi < 6.2832  (bin 4 of 4)
  RecEventHeader.M       0 <= M < 50  (bin 1 of 5)
tag 0;1;6
  SimEventHeader.b       b < 0  (underflow)
  SimEventHeader.psi_RP  0 <= psi < 1.5708  (bin 1 of 4)
  RecEventHeader.M       M >= 1000  (overflow or NaN)
```

The decoder stops with an error if a tag has the wrong number of indices or an index is out of range.

---

## EventTagViz

This tool shows how a config's binning splits the actual data. Use it to check or tune bin edges before encoding.

```text
EventTagViz -i config.toml [-f files.txt] [-o output_dir]
```

The flags are the same as for `EventTagEncoder`.

For each `[[tag]]`, it draws one pad containing:
- a 200-bin histogram of the raw field values from all input files
- a dashed line at every bin edge
- the tag number written in each section: `0` to the left, `1..N` between the edges, `N+1` to the right

The plot's x axis extends 10% beyond the outermost edges, so the underflow and overflow regions are visible. All pads go on one canvas, saved as `<output_dir>/evtag_viz.pdf` and `<output_dir>/evtag_viz.png`.

```bash
./build/EventTagViz -i config.toml -f files.txt -o evtag_out
# Reading ../example_data/00001/00001.analysistree.root
#   1000 events
# ... evtag_viz.pdf has been created
# ... evtag_viz.png has been created
```

---

## Typical workflow

```bash
./build/EventTagViz     -i config.toml -f files.txt -o evtag_out   # 1. check the binning, adjust config.toml
./build/EventTagEncoder -i config.toml -f files.txt -o evtag_out   # 2. tag the events
./build/EventTagDecoder -i config.toml 7,4,1                        # 3. decode a tag
```

## Using the shared code

If you write your own code, `EventTagCommon.hpp` gives you the logic all three tools use:
- `ReadConfig`: reads the config
- `Tag::Bin`: value → index
- `FormatTag` and `ParseTag`: convert between a tag and its `"7;4;1"` text form
- `CsvHeader`: the CSV database header line
- `TagDistance(a, b)`: Euclidean distance between two tags, in bin units
- the AnalysisTree input helpers (`ReadFileList`, `FindTree`, …)
