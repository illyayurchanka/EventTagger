/*
 * Digit layout of a tag, the per-event ULong64_t: 2 decimal digits per axis, first axis in the
 * most significant digits (bins 7, 4, 1 give 70401, written "070401"), at most kMaxAxes = 9 axes.
 * AppendBin builds a tag one axis at a time; BinOf and Bins read the bins back.
 * The base of the library: config/, codec/, format/ and filter/ all build on these constants.
 */
#ifndef EVENTTAGGER_EVENTTAGLAYOUT_HPP
#define EVENTTAGGER_EVENTTAGLAYOUT_HPP

#include <array>
#include <cstddef>

#include <RtypesCore.h>

constexpr int kDigitsPerAxis = 2;
constexpr ULong64_t kAxisBase = 100;
constexpr ULong64_t Pow10(int n) { return n == 0 ? 1 : 10 * Pow10(n - 1); }
static_assert(kAxisBase == Pow10(kDigitsPerAxis), "kAxisBase must be 10^kDigitsPerAxis");
constexpr int kMaxAxes = 9;

inline ULong64_t AppendBin(ULong64_t tag, int bin) { return tag * kAxisBase + static_cast<ULong64_t>(bin); }

int BinOf(ULong64_t tag, std::size_t n_axes, std::size_t k);

std::array<int, kMaxAxes> Bins(ULong64_t tag, std::size_t n_axes);

#endif
