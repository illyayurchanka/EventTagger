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
