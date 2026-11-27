# EventTagger consistency validation

Checks that `EventTagCodec encode` output is consistent with its AnalysisTree (AT) input. It also checks that adding a second tag leaves the first one unchanged.

```bash
EventTagger/validation/run_validation.sh                 # default input: example_data/00001 (1000 events)
EventTagger/validation/run_validation.sh AT.root OUTDIR  # another input / output folder
```

The script exits with 0 only if every check reports 0 mismatches. The report is printed at the end, and the full ROOT log is in `out/validate.log`.

## Files

| File                  | Purpose |
|-----------------------|---------|
| `first.yaml`          | config 1: one tag, `nSTS`, 20 bins over [0, 500] |
| `second.yaml`         | config 2: `phiRP` (30 bins over [0, 2π]), then `nSTS` (same binning as config 1) |
| `run_validation.sh`   | driver: build → encode twice → ROOT macro |
| `validate_evtag.C`    | ROOT macro: AddFriend tag files ↔ AT, comparison, plots |
| `out/`                | output (git-ignored): `first.eventtag.root`, `second.eventtag.root` (the encoder's tag files, renamed), `nsts_vs_category.{pdf,png}`, `phirp_vs_category.{pdf,png}`, logs |

## Fields used

| Axis    | AT branch.field             | Meaning |
|---------|-----------------------------|---------|
| `nSTS`  | `RecEventHeader.M`          | "total multiplicity in STS(+MVD)". In the example data it equals the number of `VtxTracks` (reconstructed STS tracks) in all 1000 events, and the macro re-checks this. |
| `phiRP` | `SimEventHeader.psi_RP`     | MC reaction-plane angle, in [0, 2π). It is simulation information, so it is only available for MC input. |

The encoder can only tag event-header fields, so `M` is used rather than counting `VtxTracks` directly.

## Axis order and the `% 100` arithmetic

Each tag file holds one tree, named like the AT tree (`rTree`), with one branch `evtag` (`ULong64_t`) and one entry per AT event. The tag puts **2 decimal digits per tag, in config order, with the first tag in the most significant digits** (bins 7, 4, 1 → `70401`). Bin k of an n-tag config is `(evtag / 100^(n-1-k)) % 100` (`BinOf(evtag, cfg.axes.size(), k)`).

The spec extracts the categories as `second % 100` (nSTS) and `second % 1e4 / 1e2` (phi). Those formulas only hold if **nSTS is the last tag and phi the first**. That is why `second.yaml` lists `phiRP` first and `nSTS` last:

```
second = phiRP * 100 + nSTS        e.g. phiRP bin 4, nSTS bin 7 -> 407
second % 100         = 7 = nSTS  = first
second % 1e4 / 1e2   = 4 = phiRP
```

If the tags were listed the other way round (nSTS first, which is the natural reading of "add a phi tag"), the spec formulas would swap the two categories. The correct extraction would then be `nSTS = second / 100` and `phiRP = second % 100`.

The macro evaluates these formulas in C++ on the `ULong64_t` values. In a `TTree::Draw` / `Scan` expression, `%` binds more loosely than `/`, so `evtag % 10000 / 100` means `evtag % 100` there. Write the phi category as `evtag / 100 % 100` instead:

```cpp
at->AddFriend("rTree", "out/second.eventtag.root");
at->Draw("evtag / 100 % 100");
```

## What the macro checks (per event, all must be 0)

1. AT, first and second have the same number of entries.
2. `first == second % 100` (spec step 5).
3. phiRP element of second `== second % 1e4 / 1e2` (spec step 7).
4. `first ==` the nSTS bin of second (`BinOf`), located from the config order rather than assumed.
5. nSTS category `== TagAxis::Bin(RecEventHeader.M)`, and phiRP category `== TagAxis::Bin(SimEventHeader.psi_RP)`. Each bin is recomputed independently from the AT value read through the friend.
6. Each tag file holds exactly one key, the tree, and that tree exactly one branch, `evtag`.
7. `ParseTag(cfg, FormatTag(cfg, evtag)) == evtag`.
8. `RecEventHeader.M ==` the number of `VtxTracks`.

The number of events in underflow or overflow categories is reported for information.

Plots (both should be a straight line):
- `nsts_vs_category`: N_STS (`RecEventHeader.M`) vs the first category
- `phirp_vs_category`: Ψ_RP vs `second % 1e4 / 1e2`

The dashed line goes through the bin centres.

## Result on example_data/00001 (1000 events)

All checks report 0 mismatches, and no events fall in underflow or overflow (M ∈ [0, 481], ψ_RP ∈ [0.001, 6.282]).

As a negative test, the macro was run against `first` and a `second` tag file encoded with `nSTS` and `phiRP` swapped. It reported 960 mismatches for checks 2 and 3 (the spec formulas), so the checks do catch a wrong layout; checks 4 and 5 locate the bins from the config order and stay at 0. In the other 40 events, both bins happen to be equal.

ROOT prints `TStreamerInfo` checksum warnings for the example data (an older AnalysisTree version wrote the file). The driver hides them; they don't affect the values that are read.
