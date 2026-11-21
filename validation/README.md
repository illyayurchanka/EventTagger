# EventTagger consistency validation

Checks that `EventTagEncoder` output is consistent with its AnalysisTree (AT) input. It also checks that adding a second tag leaves the first one unchanged.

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
| `validate_evtag.C`    | ROOT macro: AddFriend ET↔AT, comparison, plots |
| `out/`                | output (git-ignored): `first.eventtag.root`, `second.eventtag.root`, `nsts_vs_category.{pdf,png}`, `phirp_vs_category.{pdf,png}`, logs |

## Fields used

| Tag     | AT branch.field             | Meaning |
|---------|-----------------------------|---------|
| `nSTS`  | `RecEventHeader.M`          | "total multiplicity in STS(+MVD)". In the example data it equals the number of `VtxTracks` (reconstructed STS tracks) in all 1000 events, and the macro re-checks this. |
| `phiRP` | `SimEventHeader.psi_RP`     | MC reaction-plane angle, in [0, 2π). It is simulation information, so it is only available for MC input. |

The encoder can only tag event-header fields, so `M` is used rather than counting `VtxTracks` directly.

## Tag order and the `% 100` arithmetic

`FormatTag` writes **2 zero-padded digits per tag element, in config order, with the first element in the most significant digits** (`"070401"` means bins 7, 4, 1). Read as an integer, element k of an n-element tag is `(T / 100^(n-1-k)) % 100`.

The spec extracts the categories as `second % 100` (nSTS) and `second % 1e4 / 1e2` (phi). Those formulas only hold if **nSTS is the last tag and phi the first**. That is why `second.yaml` lists `phiRP` first and `nSTS` last:

```
second = phiRP * 100 + nSTS        e.g. phiRP bin 4, nSTS bin 7 -> "0407" -> 407
second % 100         = 7 = nSTS  = first
second % 1e4 / 1e2   = 4 = phiRP
```

If the tags were listed the other way round (nSTS first, which is the natural reading of "add a phi tag"), the spec formulas would swap the two categories. The correct extraction would then be `nSTS = second / 100` and `phiRP = second % 100`.

The ET trees store the tag as the `evtag` vector and the `EventTag.evtag_<name>` fields. There is no integer branch, so the macro builds the integer as `std::stoll(FormatTag(evtag))`.

## What the macro checks (per event, all must be 0)

1. AT, first and second have the same number of entries.
2. `first == second % 100` (spec step 5).
3. phiRP element of second `== second % 1e4 / 1e2` (spec step 7).
4. `first ==` the nSTS element of second, located from the config order rather than assumed.
5. nSTS category `== Tag::Bin(RecEventHeader.M)`, and phiRP category `== Tag::Bin(SimEventHeader.psi_RP)`. Each bin is recomputed independently from the AT value read through the friend.
6. `EventTag.evtag_<name>` equals the matching element of the `evtag` vector.
7. `ParseTag(FormatTag(v)) == v`, and the integer form decomposes back into `v`.
8. `RecEventHeader.M ==` the number of `VtxTracks`.

The number of events in underflow or overflow categories is reported for information.

Plots (both should be a straight line):
- `nsts_vs_category`: N_STS (`RecEventHeader.M`) vs the first category
- `phirp_vs_category`: Ψ_RP vs `second % 1e4 / 1e2`

The dashed line goes through the bin centres.

## Result on example_data/00001 (1000 events)

All checks report 0 mismatches, and no events fall in underflow or overflow (M ∈ [0, 481], ψ_RP ∈ [0.001, 6.282]).

As a negative test, the macro was run against the same files with the order in `second.yaml` swapped. It reported 960 mismatches for checks 3, 4 and 5 (phi), so the checks do catch a wrong layout. In the other 40 events, both bins happen to be equal.

ROOT prints `TStreamerInfo` checksum warnings for the example data (an older AnalysisTree version wrote the file). The driver hides them; they don't affect the values that are read.
