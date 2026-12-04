# EventTagger: how it works

## Idea

The config lists up to 9 event-header fields (axes), each with bin edges. For every event, each field's value is turned into a bin index, and the indices are packed into one `ULong64_t`, the **tag**. The tags of an input file go into a separate tag file, entry by entry, so they can be read next to the input with `AddFriend`.

**Tag format.** Two decimal digits per axis, first axis in the most significant digits: bins 7, 4, 1 give `70401`, written as text `070401`. For an axis with N bins (N+1 edges `e0..eN`), index 0 is underflow (`value < e0`), `1..N` are the bins (`e(i-1) ≤ value < e(i)`), and N+1 is overflow (`value ≥ eN`, and NaN). At most 98 bins per axis (so N+1 fits in two digits) and 9 axes (18 digits fit in a `ULong64_t`).

**Tag file.** For input `X.root`, `<output.dir>/evtag.X.root` holds one tree `evTree` with one branch `evtag` (`ULong64_t`) and one entry per input event, in the input's order. Two inputs with the same file name in one job are an error.

**Mask file.** `EventDistanceTask` writes `<output.dir>/evmask.X.root` next to the tag file: one tree `filtTree` with the same entries and one branch `evmask` (`Bool_t`), true when the event's tag is within the given distance of the given tag.

## Data flow

```
config.yaml ──ReadConfig──► Config (axes with edges)
                               │
input.analysistree.root ──ResolveFields (field type + id from the file's Configuration)
                               │
             per event: ReadValues ──► Encode ──► TagFileWriter::Fill ──► evtag.<input>.root
                               │
   EventTagCodec encode (EncodeFile per file)   or   EventTagTask inside the TaskManager
                                                            │
                       EventDistanceTask after it: WithinDistance ──► MaskFileWriter::Fill ──► evmask.<input>.root
```

Reading back: `ParseTag` / `Bins` / `DecodeBin` turn a tag into value intervals; `NearEvents` lists the events of a tag file close to a given tag.

## Folders

| Folder | What it is |
|---|---|
| `src/lib/` | `libEventTag`: everything below except the task and the apps; needs ROOT, AnalysisTreeBase, yaml-cpp |
| `src/task/` | `libEventTagTask`: `EventTagTask` and `EventDistanceTask`, `AnalysisTree::Task`s, and their shared `ChainFiles` helper (optional, `EVENTTAGGER_BUILD_TASK`) |
| `src/apps/` | the executables `EventTagCodec`, `EventTagFilter`, `EventTagViz`, and their shared `EventTagArgs` command-line helper |
| `macro/` | `run_evtag.C` runs `EventTagTask`, `run_evdistance.C` runs `EventTagTask` + `EventDistanceTask` through the `TaskManager` |
| `tests/` | pytest suites, one `test_<feature>.py` per feature; `support.py` loads the library through PyROOT and writes small AnalysisTree files |
| `validation/` | end-to-end check of encoder output against the AnalysisTree input on the example data |
| `cmake/` | the installed CMake package and `evtag_env.sh` |

## Library (`src/lib/`)

### `tag/EventTagLayout` — the digit layout

- `kDigitsPerAxis`, `kAxisBase`, `kMaxAxes`: 2 digits per axis, base 100, at most 9 axes.
- `AppendBin(tag, bin)` shifts the tag left by one axis and puts `bin` in the lowest two digits.
- `BinOf(tag, n_axes, k)` returns the bin of axis `k` of an `n_axes`-axis tag.
- `Bins(tag, n_axes)` returns the bins of all axes, first axis first.
- `CheckFits` (internal) throws if the tag has more digits than `n_axes` axes allow.

### `config/EventTagConfig` — the YAML config

- `TagAxis` holds one axis: name, branch, field, edges, and the field's type and id once resolved.
- `TagAxis::Bin(x)` returns the bin index of `x` (0 underflow, N+1 overflow or NaN), comparing the value with the edges as `double` for every field type.
- `Config` holds the tree name, file list, output dir and the axes.
- `ReadConfig(path)` parses and validates the YAML file; an error names the file, the path down to the bad value, and its line.
- `Field` (internal) is a YAML node plus its path in the file (`tag 'mult'.edges[2]`); every error goes through `Field::Fail`, so it reads `<path>: <problem> (line L, column C)`.
- `Field::Get(key)`, `Need(key)` return a child field; `Need` throws "needs 'key'" when it is missing.
- `Field::Value` (internal) rejects an empty value or the wrong YAML kind.
- `Field::Map(allowed)` checks a map's keys: unknown and duplicate keys are errors.
- `Field::List`, `Text`, `Number`, `Numbers` read a list, a string, one number or a list of numbers.
- `Show(v, fixed)` prints a number the way the error messages want it: 15 significant digits, or no decimals when `fixed`.
- `Section` (internal) returns the `input:` or `output:` map, or an empty one when absent.
- `Home` (internal) replaces a leading `~` with `$HOME`.
- `TooManyBins` (internal) throws the "more than 98 bins" error.
- `DropRoundingNoise` (internal) rounds an edge to 15 significant digits of the range, so `range` edges equal the same values written as `edges:`.
- `RangeEdges` (internal) builds the edges of `range: [lo, hi]` + `width`.
- `CheckEdges` (internal) names the first edge that is not finite or not above the previous one, and checks the bin count.
- `ReadAxis` (internal) reads one `tags:` entry, named by its `name`, its `field` or its position, into a `TagAxis`.

### `input/EventTagInput` — reading AnalysisTree files

- `ReadFileList(path)` reads a file list, skipping blank lines and `#` comments.
- `FindTree(file, name)` returns the named tree from a file or throws.
- `TreeBranchName(tree, branch)` returns the branch's name in the tree, with or without the trailing dot.
- `ResolveFields(cfg, conf)` looks up each axis's branch and field in the file's `Configuration`, stores their type and id, and rejects fractional edges on int/bool fields.
- `CheckWholeEdges` (internal) throws, naming `tag 'x'.edges`, if an int or bool field has an edge that isn't a whole number.
- `ReadField(header, axis)` reads one field value from an event header as a `double`.
- `ReadValues(headers, cfg)` reads the values of all axes for the current event.
- `TreeHeaders(tree, cfg)` connects one `EventHeader` per needed branch to a tree, enables only those branches, and gives the header of each axis (`ByAxis`); it owns the headers in a map keyed by branch name and releases them on destruction.
- `EnableSubBranches` (internal) turns on every branch below a branch, so nested fields are read too.

### `codec/EventTagCodec` — values ⇄ tag

- `Encode(cfg, values)` turns the axis values of one event into its tag.
- `AxisCoverage::Reset()` forgets everything seen so far.
- `AxisCoverage::Add(cfg, values)` records for each axis whether a value fell inside the edges, and the smallest and largest finite value.
- `AxisCoverage::Check(cfg)` throws, naming `tag 'x'.edges`, if any axis had no value inside its edges, giving the values' span.
- `DecodedBin` holds one decoded bin: the axis, the index, its interval, and whether it is underflow or overflow.
- `DecodeBin(axis, bin)` turns a bin index into its value interval.
- `Describe(decoded)` writes a decoded bin as text, e.g. `6 <= b < 8  (bin 4 of 8)`.

### `format/EventTagFormat` — tag ⇄ text

- `FormatTag(cfg, tag)` writes a tag as zero-padded text with two digits per axis.
- `ParseTag(cfg, text)` reads such text into a tag, checking the digit count and that no bin is above its axis's overflow bin.

### `output/EventTagOutput` — the tag file

- `kTagBranch` is the branch name `evtag`, `kTagTree` the tree name `evTree`.
- `TagFilePath(out_dir, input)` returns `<out_dir>/evtag.<input file name>`.
- `CheckTagFilePaths(out_dir, inputs)` throws if two inputs would write the same tag file.
- `FileWriter<Spec>` writes one ROOT file with one tree and one branch, named and typed by `Spec`; `TagFileSpec` and `MaskFileSpec` are the two uses.
- `FileWriter::Open(path)` creates `<path>.tmp` and its tree and branch, keeping the file it had open before.
- `FileWriter::Fill(value)` writes one entry.
- `FileWriter::Close()` writes the tree, closes the file, checks that the closed file reads back with the entries it wrote, and renames `<path>.tmp` to `<path>`; a write that does not check out throws `cannot write <path>` and leaves no file.
- `FileWriter::Discard()` closes the file and deletes `<path>.tmp`; the destructor does the same, so only a `Close()`d file is ever visible under its final name.
- `FileWriter::IsOpen`, `Entries`, `Path` report whether a file is open, how many entries it has and where it is.
- `TagFileWriter` is `FileWriter<TagFileSpec>`: `evTree` with branch `evtag` (`ULong64_t`).
- `TagFileEncoder::Open(cfg, path)` starts a tag file for `cfg` and forgets the coverage of the previous one.
- `TagFileEncoder::Add(headers)` reads the axes' values of the current event, records their coverage, encodes the tag and writes it.
- `TagFileEncoder::Finish()` throws if any axis had no value inside its edges, and otherwise closes the tag file.
- `TagFileEncoder::Discard()`, `IsOpen`, `Entries`, `Path` discard the file or report on it.
- `EncodeFile(input, cfg, out_dir)` tags every event of one input file through a `TagFileEncoder`, so a coverage error leaves no tag file, and returns the event count and output path.

### `distance/EventTagDistance` — tags near a tag

- `TagDistance2(a, b)` returns the squared Euclidean distance between two tags in bin indices.
- `WithinDistance(tag, center, max_distance)` is true when the squared distance is at most `max_distance²`.
- `CheckDistance(max_distance)` rejects a negative or non-finite distance, printing the number as the config reader does.
- `NearEvent` holds one found event: entry number, tag and squared distance.
- `NearEvents(tag_file, center, max_distance)` returns the events of a tag file within `max_distance` of `center`, in file order.
- `MaskFilePath(out_dir, input)` returns `<out_dir>/evmask.<input file name>`.
- `MaskFileSpec` names and types the mask file: `filtTree` with branch `evmask` (`Bool_t`).
- `MaskFileWriter` is `FileWriter<MaskFileSpec>`, with `evmask`/`O` as its leaflist; see the writer above.

## Task helper (`src/task/ChainFiles`)

`ChainFiles` is the per-file bookkeeping both tasks share: which files the chain has, how many events each holds, which one is being written and whether it got them all.

- `ChainFiles(chain)` takes the `TaskManager`'s chain; `Count()` returns its number of files.
- `Name(tree)` returns the path of the chain's `tree`-th file.
- `Entries(tree)` returns the number of events in the chain's `tree`-th file.
- `Moved()` is true when the chain has moved to a file that was not started yet.
- `Started()` returns that file, `Start()` marks the current one as started.
- `Complete(written)` is true when a file got as many entries as the input has.
- `WriteEmpty<Writer>(path)` writes a 0-entry file through `Writer` for every input without events, and returns how many it wrote.

## Task (`src/task/EventTagTask`)

`EventTagTask` does `EncodeFile`'s job inside an AnalysisTree `TaskManager` job, so tagging can run in the same event loop as other tasks; it writes the same tag files.

- `EventTagTask(yaml_cfg)` reads the config and registers the axes' branches as input branches.
- `Init()` checks the output dir, creates it, gets the chain from the `TaskManager` into `ChainFiles`, checks that no two inputs write the same tag file, and connects the axes' event headers.
- `Exec()` starts a new tag file when the chain moves to the next input, checks that no event was skipped, and writes the current event's tag.
- `Finish()` closes the last tag file, writes 0-entry tag files for empty inputs, and prints a summary.
- `SetOutputDir(path)` overrides `output.dir`.
- `GetConfig()`, `GetOutputDir()` return the config and output dir.
- `GetTag()` returns the current event's tag, for tasks that run after it.
- `StartFile()` (private) closes the previous tag file, re-resolves the fields from the new file's `Configuration`, and opens its tag file with a `TagFileEncoder`.
- `CloseFile()` (private) checks that the tag file got every event of its input, then finishes the encoder, which checks the axes' coverage; either error deletes the file.
- `WriteEmptyFiles()` (private) writes a 0-entry tag file for every input without events.
- `Skipped` (internal) builds the "EventTagTask must see every event" error.

## Task (`src/task/EventDistanceTask`)

`EventDistanceTask` runs right after an `EventTagTask` in the same `TaskManager` job and writes, per input, a mask of the events whose tag is within a distance of a given tag.

- `EventDistanceTask(tagger, center_tag, max_distance)` parses the center tag with the tagger's config and checks the distance.
- `Init()` checks that the tagger is in the `TaskManager` before it and that it has no event cuts, then takes the tagger's output dir and the chain into `ChainFiles`.
- `Exec()` starts a new mask file when the chain moves to the next input and writes whether the tagger's current tag is within the distance.
- `Finish()` closes the last mask, writes 0-entry masks for empty inputs, and prints how many events are within the distance.
- `GetCenter()`, `GetMaxDistance()` return the center tag and the distance.
- `IsNear()` returns the current event's mask value, for tasks that run after it.
- `CheckOrder()` (private) throws unless the tagger comes before it and it has no event cuts.
- `StartFile()` (private) closes the previous mask and opens the new input's mask file.
- `CloseFile()` (private) keeps the mask only if it got every event and the tagger kept that input's tag file, otherwise deletes it.
- `WriteEmptyFiles()` (private) writes a 0-entry mask for every input without events.

## Apps (`src/apps/`)

- `Args(argc, argv, first, flags)` (`EventTagArgs`, shared by the apps) reads `-x value` options from `flags`, positional arguments and `-h`/`--help`; an unknown, repeated or value-less option is a `UsageError`.
- `Args::Get(flag)`, `Need(flag)` return an option's value; `Need` throws "missing -x" when it is absent.
- `Args::Positional()`, `NoPositional()` return the positional arguments, or reject any.
- `Either(option, config, what)` returns the command-line value, else the config's, else throws "no <what>".
- `ParseNumber(text, what)` reads a whole string as a number.
- `RunApp(name, usage, body)` runs an app's body and turns errors into `name: message` (plus the usage for a `UsageError`) and exit code 1.
- `EventTagCodec encode` (`RunEncode`) reads the config and file list (`-f`/`-o` override them), checks for clashing tag file names, and runs `EncodeFile` on each input.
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
- `run_evdistance(yaml_cfg, center_tag, max_distance, file_list, output_dir, n_events)` does the same with an `EventDistanceTask` added after the `EventTagTask`, so one run writes both the tag files and the masks.

## Rules worth knowing

- Config: `input.tree` is required; unknown keys, duplicate keys and empty values are errors; tag names must be unique; a tag gives either `edges`, sorted and finite, or `range` + `width` with `width` dividing the range evenly, and giving both is an error.
- Edges are checked against each input: whole numbers on int/bool fields, and at least one value of each axis inside its edges per file.
- `EventTagTask` must see every event: event cuts on it and partial runs are errors, and the incomplete tag file is deleted.
- A tag or mask file is kept only when it was `Close()`d: a writer that is destroyed while open deletes its temporary file, and the final name only appears at `Close()`, so an error in the middle of a file leaves no output behind.
- A mask exists only next to a kept tag file: when the tagger rejects or cuts short a file, its mask is deleted too.
- `run_evtag.C` hands the file list to the `TaskManager` as it is, so it follows AnalysisTree's rules (no comments or blank lines).
- `NearEvents` doesn't check the file's tags against the config; only the tag given by the user is checked (`ParseTag`).
