# EventTagger: how it works

## Idea

The config lists up to 9 event-header fields (axes), each with bin edges. For every event, each field's value is turned into a bin index, and the indices are packed into one `ULong64_t`, the **tag**. The tags of an input file go into a separate tag file, entry by entry, so they can be read next to the input with `AddFriend`.

**Tag format.** Two decimal digits per axis, first axis in the most significant digits: bins 7, 4, 1 give `70401`, written as text `070401`. For an axis with N bins (N+1 edges `e0..eN`), index 0 is underflow (`value < e0`), `1..N` are the bins (`e(i-1) ≤ value < e(i)`), and N+1 is overflow (`value ≥ eN`, and NaN). At most 98 bins per axis (so N+1 fits in two digits) and 9 axes (18 digits fit in a `ULong64_t`).

**Tag file.** For input `<run>.analysistree.root`, `<output.dir>/<run>.evtag.root` holds one tree `evTree` with one branch `evtag` (`ULong64_t`) and one entry per input event, in the input's order. Next to it, the `TMacro` `ReadMe` gives the full path of the input file, explains the tag layout, lists the axes and their norms, and the `std::vector<double>` `norm` holds the norms for the filter.

## Data flow

```
config.yaml ──ReadConfig──► Config (axes with edges)
                               │
input.analysistree.root ──ResolveFields (field type + id from the file's Configuration)
                               │
             per event: ReadValues ──► Encode ──► TTree::Fill ──► <run>.evtag.root
                               │
   EventTagCodec encode (EncodeFile per file)   or   EventTagTask inside the TaskManager
```

Reading back: `ParseTag` / `Bins` / `DecodeBin` turn a tag into value intervals; `NearEvents` lists the events of a tag file close to a given tag.

## Folders

| Folder | What it is |
|---|---|
| `src/lib/` | `libEventTag`: everything below except the task and the apps; needs ROOT, AnalysisTreeBase, yaml-cpp |
| `src/task/` | `libEventTagTask`: `EventTagTask`, an `AnalysisTree::Task` (optional, `EVENTTAGGER_BUILD_TASK`) |
| `src/apps/` | the executables `EventTagCodec`, `EventTagFilter`, `EventTagViz`, and their shared `EventTagArgs` command-line helper |
| `macro/` | `run_evtag.C` runs `EventTagTask` through the `TaskManager` |
| `tests/` | pytest suites, one `test_<feature>.py` per feature; `support.py` loads the library through PyROOT and writes small AnalysisTree files |
| `example/` | tutorial on CBM day-1 simulation: tag, check and select events with the built-in tools (`example/README.md`, plots in `example/results/`) |
| `cmake/` | the installed CMake package and `evtag_env.sh` |

## Library (`src/lib/`)

### `tag/EventTagLayout` — the digit layout

- `kDigitsPerAxis`, `kAxisBase`, `kMaxAxes`: 2 digits per axis, base 100, at most 9 axes.
- `AppendBin(tag, bin)` shifts the tag left by one axis and puts `bin` in the lowest two digits.
- `BinOf(tag, n_axes, k)` returns the bin of axis `k` of an `n_axes`-axis tag.
- `Bins(tag, n_axes)` returns the bins of all axes, first axis first.
- `CheckFits` (internal) throws if the tag has more digits than `n_axes` axes allow.

### `config/EventTagConfig` — the YAML config

- `TagAxis` holds one axis: name, branch, field, edges, norm (what the filter divides the axis's bin difference by; 1 by default), and the field's type and id once resolved.
- `TagAxis::Bin(x)` returns the bin index of `x` (0 underflow, N+1 overflow or NaN), comparing the value with the edges as `double` for every field type.
- `Config` holds the tree name, file list, output dir and the axes.
- `ReadConfig(path)` parses and validates the YAML file; an error names the file and the path down to the bad value (`tags[1].edges`), and yaml-cpp's conversion errors add the line.
- `Show(v)` prints a number the way the error messages want it: 15 significant digits.
- `OnlyKeys` (internal) checks a node is a map with only the allowed keys, so a typo like `bins:` is an error.
- `Need` (internal) returns a required child or throws "needs 'key'".
- `As<T>` (internal) converts a value with yaml-cpp, naming the path; a blank value is an error, not the text "null".
- `Home` (internal) replaces a leading `~/` with `$HOME/`.
- `CheckBinCount` (internal) throws the "at most 98 bins" error.
- `DropRoundingNoise` (internal) rounds an edge to 15 significant digits of the range, so `range` edges equal the same values written as `edges:`.
- `EvenEdges` (internal) builds evenly spaced edges, the last one exactly the end of the range.
- `RangeEdges` (internal) reads `range: [lo, hi]` with `width` or `n_bins`, and checks the bin count before building the edges.
- `CheckEdges` (internal) names the first edge that is not above the previous one, and checks the bin count.
- `ReadAxis` (internal) reads one `tags:` entry into a `TagAxis`.

### `input/EventTagInput` — reading AnalysisTree files

- `ReadFileList(path)` reads a file list, skipping blank lines and `#` comments.
- `ResolveFields(cfg, conf)` looks up each axis's branch and field in the file's `Configuration`, stores their type and id, and rejects fractional edges on int/bool fields.
- `CheckWholeEdges` (internal) throws, naming `tag 'x'.edges`, if an int or bool field has an edge that isn't a whole number.
- `ReadField(header, axis)` reads one field value from an event header as a `double`.
- `ReadValues(headers, cfg)` reads the values of all axes for the current event.
- `InputFile(path, cfg)` opens one AnalysisTree file, checks its `Configuration` and tree, resolves a copy of the config against it (`Resolved`), and connects one `EventHeader` per needed branch (`Headers`, one per axis); only those branches are read. The headers outlive the file, so the tree lets go of them first.
- `FindBranch` (internal) finds a branch in the tree, with or without the trailing dot.
- `Enable` (internal) turns on a branch and every branch below it, so nested fields are read and same-named sub-branches of other branches stay off.

### `codec/EventTagCodec` — values ⇄ tag

- `Encode(cfg, values)` turns the axis values of one event into its tag.
- `DecodedBin` holds one decoded bin: the axis, the index, its interval, and whether it is underflow or overflow.
- `DecodeBin(axis, bin)` turns a bin index into its value interval.
- `Describe(decoded)` writes a decoded bin as text, e.g. `6 <= b < 8  (bin 4 of 8)`.

### `format/EventTagFormat` — tag ⇄ text

- `FormatTag(cfg, tag)` writes a tag as zero-padded text with two digits per axis.
- `ParseTag(cfg, text)` reads such text into a tag, checking the digit count and that no bin is above its axis's overflow bin.
- `ParseTag(text)` reads it without a config: digits only, two per axis, at most 9 axes.

### `output/EventTagOutput` — the tag file

- `kTagBranch` is the branch name `evtag`, `kTagTree` the tree name `evTree`.
- `kReadMe` is the name `ReadMe` of the `TMacro`, `kNorm` the name `norm` of the stored norms.
- `RunName(input)` returns the input file name up to its first dot (`00001` for `00001.analysistree.root`).
- `TagFilePath(out_dir, input)` returns `<out_dir>/<run name>.evtag.root`.
- `ReadMeLines(cfg, input)` returns the ReadMe text: the full path of the input (a URL as given), the tag layout, a table with one row per axis, and the norms; `WriteReadMe(dir, cfg, input)` stores it.
- `Norms(cfg)` returns the norms, one per axis in config order; `WriteNorms(dir, cfg)` stores them and `ReadNorms(tag_file)` reads them back, throwing if the file has none.
- `EncodeFile(input, cfg, out_dir)` writes `<run>.evtag.root` with one tag per event of the input, and returns the event count.

### `filter/EventTagFilter` — tags near a tag

- `TagFilter(center, max_distance)` holds one cut without a config, the center given as text; `TagFilter(center, n_axes, max_distance)` takes it as a number, e.g. from `ParseTag(cfg, text)`. Both reject a negative or non-finite distance, printing the number as the config reader does, and both take an optional last argument `norm`, one finite value > 0 per axis.
- `SetDefaultNorm(norm)` sets the norm of a distance cut that wasn't given its own; before the first call it is all ones. `NearEvents` calls it with the tag file's norm, `TagSelection` with that of each tag file it reaches, or of the `EventTagTask` it was given.
- The constructor splits the center into its bins and squares the distance, so each call only sums over the axes and never allocates.
- `Distance2(tag)` returns the squared Euclidean distance to the center in bin indices, each axis's difference divided by its norm; `Pass(tag)` is true when it is at most `max_distance²`. Both throw for a tag with more axes than the center.
- `NearEvent` holds one found event: entry number, tag and squared distance (a `double`, fractional with a norm).
- `NearEvents(tag_file, filter)` walks a tag file; each `Next(event)` fills the next event that passes the filter, in file order, and returns false at the end. Nothing is collected, so a scan doesn't allocate per event.

## Task (`src/task/EventTagTask`)

`EventTagTask` does `EncodeFile`'s job inside an AnalysisTree `TaskManager` job, so tagging can run in the same event loop as other tasks; it writes the same tag files.

- `EventTagTask(yaml_cfg)` reads the config and registers the axes' branches as input branches.
- `Init()` rejects event cuts, checks and creates the output dir, gets the chain from the `TaskManager`, and connects the axes' event headers.
- `Exec()` opens a new tag file when the chain moves to the next input, checks that no event was skipped, and fills the current event's tag.
- `Finish()` closes the last tag file and prints a summary.
- `SetOutputDir(path)` overrides `output.dir`.
- `GetConfig()`, `GetOutputDir()` return the config and output dir.
- `GetTag()` returns the current event's tag, for tasks that run after it.
- `OpenFile()` (private) closes the previous tag file, re-resolves the fields from the new file's `Configuration`, and creates its tag file with the `evTree` tree.
- `CloseFile()` (private) writes the tree and closes the file.

## Apps (`src/apps/`)

- `Args(argc, argv, first, flags)` (`EventTagArgs`, shared by the apps) reads `-x value` options from `flags`, positional arguments and `-h`/`--help`; an unknown, repeated or value-less option is a `UsageError`.
- `Args::Get(flag)`, `Need(flag)` return an option's value; `Need` throws "missing -x" when it is absent.
- `Args::Positional()`, `NoPositional()` return the positional arguments, or reject any.
- `Either(option, config, what)` returns the command-line value, else the config's, else throws "no <what>".
- `ParseNumber(text, what)` reads a whole string as a number.
- `RunApp(name, usage, body)` runs an app's body and turns errors into `name: message` (plus the usage for a `UsageError`) and exit code 1.
- `EventTagCodec encode` (`RunEncode`) reads the config and file list (`-f`/`-o` override them), and runs `EncodeFile` on each input.
- `EventTagCodec decode` (`RunDecode`) parses each tag given on the command line and prints every axis's interval.
- `Usage` (`EventTagCodec`) returns the help text; `main` dispatches on the `encode`/`decode` mode.
- `EventTagFilter` (`main`) parses the tag and distance, then prints every event within the distance from the tag files of the inputs in `input.filelist`.
- `EventTagViz` (`main`) fills one histogram per axis from all inputs and draws them with the bin edges and indices.
- `MakeVizHists(cfg)` creates one fine-binned histogram per axis, a bit wider than its edges.
- `FillVizHists(input, cfg, hists)` fills the histograms with the field values of one input file.
- `DrawVizAxis(axis, hist)` draws one histogram with dashed edge lines and the bin index over each bin.
- `DrawViz(cfg, hists, out_dir)` puts all axes on one canvas and saves `evtag_viz.pdf` and `.png`.

## Macros (`macro/`)

- `run_evtag(yaml_cfg, file_list, output_dir, n_events)` creates an `EventTagTask`, lets the arguments override the config's file list and output dir, runs `TaskManager::Init`/`Run`/`Finish`, and returns 0 on success or 1 on an error.

## Rules worth knowing

- Config: `input.tree` is required; unknown keys and blank values are errors; tag names must be unique; a tag gives either increasing `edges`, or `range` with exactly one of `width` (dividing the range evenly) and `n_bins` (a whole number from 1 to 98); mixing `edges` with the others is an error.
- `norm` is one finite number > 0 per tag. It never affects bins or tags, but the tag files carry it, so changing it means encoding again.
- Edges are checked against each input: whole numbers on int/bool fields.
- `EventTagTask` must see every event: event cuts on it and runs that skip events are errors.
- Output files are written as they go: an error in the middle of a file, or a run stopped after N events, leaves that file with the events written so far. Inputs without events get no tag file.
- Input file names must be unique run names: two inputs with the same run name write the same tag file.
- `run_evtag.C` hands the file list to the `TaskManager` as it is, so it follows AnalysisTree's rules (no comments or blank lines).
- `NearEvents` checks only that the file's tags have no more axes than the center; a bin above an axis's overflow bin is caught only when `EventTagFilter` prints the tag (`FormatTag`).
