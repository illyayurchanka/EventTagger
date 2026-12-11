/*
 * The tag file: for input <run>.analysistree.root, <output dir>/<run>.evtag.root holds tree evTree
 * (kTagTree) with branch evtag (kTagBranch), one tag per input event in the input's order, ready to friend.
 * EncodeFile runs the whole pipeline for one input (input/ to read values, codec/ to encode) and
 * returns the event count; RunName and TagFilePath give the file names that filter/ and the task use too.
 */
#ifndef EVENTTAGGER_EVENTTAGOUTPUT_HPP
#define EVENTTAGGER_EVENTTAGOUTPUT_HPP

#include <string>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"

constexpr const char* kTagBranch = "evtag";
constexpr const char* kTagTree = "evTree";

std::string RunName(const std::string& in_path);
std::string TagFilePath(const std::string& out_dir, const std::string& in_path);

Long64_t EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir);

#endif
