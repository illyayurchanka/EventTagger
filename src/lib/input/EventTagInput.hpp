#ifndef EVENTTAGGER_EVENTTAGINPUT_HPP
#define EVENTTAGGER_EVENTTAGINPUT_HPP

#include <map>
#include <string>
#include <vector>

#include <TFile.h>
#include <TTree.h>

#include <AnalysisTree/Configuration.hpp>
#include <AnalysisTree/EventHeader.hpp>

#include "config/EventTagConfig.hpp"

std::vector<std::string> ReadFileList(const std::string& path);

TTree* FindTree(TFile& f, const std::string& name);

std::string TreeBranchName(TTree& t, const std::string& b);

double ReadField(const AnalysisTree::EventHeader& h, const Tag& tag);

void ResolveFields(Config& cfg, const AnalysisTree::Configuration& conf);

void AttachHeaders(TTree& tree, const Config& cfg, std::map<std::string, AnalysisTree::EventHeader*>& headers);

#endif
