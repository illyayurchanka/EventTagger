// EventTagInput.hpp — reading the tag fields from AnalysisTree files, the same way in the encoder,
// EventTagViz and the tests:
//   ReadFileList, FindTree, TreeBranchName, ReadField, ResolveFields, AttachHeaders
#ifndef EVENTTAGGER_EVENTTAGINPUT_HPP  // include guard, not #pragma once: ROOT macros may reach this file by two paths
#define EVENTTAGGER_EVENTTAGINPUT_HPP

#include <map>
#include <string>
#include <vector>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "EventTagConfig.hpp"

// one path per line, '#' comments and blank lines skipped
std::vector<std::string> ReadFileList(const std::string& path);

// the tree named by input.tree; never returns nullptr
TTree* FindTree(TFile& f, const std::string& name);

// AT writes branches as "<name>." but older files may lack the dot
std::string TreeBranchName(TTree& t, const std::string& b);

// the tag's field of an event header, as double (float, double, int and bool fields)
double ReadField(const AnalysisTree::EventHeader& h, const Tag& tag);

// fill Tag::type / Tag::field_id from the file's Configuration; unknown branch/field throws
void ResolveFields(Config& cfg, const AnalysisTree::Configuration& conf);

// switch every branch off, then on (and attached) only the header branches the tags need.
// headers[branch] is filled by tree.GetEntry(); call tree.ResetBranchAddresses() when done.
void AttachHeaders(TTree& tree, const Config& cfg, std::map<std::string, AnalysisTree::EventHeader*>& headers);

#endif  // EVENTTAGGER_EVENTTAGINPUT_HPP
