#ifndef EVENTTAGGER_EVENTTAGOUTPUT_HPP
#define EVENTTAGGER_EVENTTAGOUTPUT_HPP

#include <string>

#include <RtypesCore.h>
#include <TTree.h>

#include "config/EventTagConfig.hpp"

constexpr const char* kTagBranch = "evtag";
constexpr const char* kTagTree = "evTree";

std::string RunName(const std::string& in_path);
std::string TagFilePath(const std::string& out_dir, const std::string& in_path);
TTree* MakeTagTree(ULong64_t& tag);

Long64_t EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir);

#endif
