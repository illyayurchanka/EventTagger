// EventTagEncode.hpp — event values -> tag.
//
// EncodeValues: in memory, no ROOT file. values[k] is the value of cfg.tags[k]'s field; each one
// becomes its bin index (Tag::Bin: 0 underflow, 1..N, N+1 overflow incl. NaN).
//
// EncodeFile: the per-file encoder behind EventTagEncoder. For every event of an AnalysisTree file
// it does the same for the event-header fields named by cfg.tags, and writes
// <out_dir>/evtag.<input file name>: a tree with the input tree's name holding only
//   EventTag.  AnalysisTree::EventHeader with int fields evtag_<name> (in the new Configuration)
//   evtag      std::vector<int>, the bin indices in config order
// plus every other top-level object of the input file.
#ifndef EVENTTAGGER_EVENTTAGENCODE_HPP  // include guard, not #pragma once: ROOT macros may reach this file by two paths
#define EVENTTAGGER_EVENTTAGENCODE_HPP

#include <string>
#include <vector>

#include "EventTagConfig.hpp"

// {value of tag 0, value of tag 1, ...} -> {bin 0, bin 1, ...}; values must have one entry per
// tag (std::invalid_argument otherwise)
std::vector<int> EncodeValues(const Config& cfg, const std::vector<double>& values);

struct EncodeResult {
  long long events{0};  // entries tagged
  std::string output;   // path of the file written
};

// tags one input file; cfg's field ids are resolved from the file. Throws std::runtime_error.
EncodeResult EncodeFile(const std::string& in_path, Config& cfg, const std::string& out_dir);

#endif  // EVENTTAGGER_EVENTTAGENCODE_HPP
