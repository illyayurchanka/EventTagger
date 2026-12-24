/*
 * The tag file: for input <run>.analysistree.root, <output dir>/<run>.evtag.root holds tree evTree
 * (kTagTree) with branch evtag (kTagBranch), one tag per input event in the input's order, ready to friend,
 * and TMacro ReadMe (kReadMe): the tag layout and an aligned table, one row per TagAxis (branch.field, range,
 * bins, how to cut out its bin, edges), then as its last line the norm of every axis (kNormLine), so
 * ReadMe->Print() in root -l <run>.evtag.root explains the tags (ReadMeLines, WriteReadMe).
 * ReadNorms reads the norms back from a tag file, one per axis in config order.
 * EncodeFile runs the whole pipeline for one input (input/ to read values, codec/ to encode) and
 * returns the event count; RunName and TagFilePath give the file names that filter/ and the task use too.
 */
#ifndef EVENTTAGGER_EVENTTAGOUTPUT_HPP
#define EVENTTAGGER_EVENTTAGOUTPUT_HPP

#include <string>
#include <vector>

#include <RtypesCore.h>

#include "config/EventTagConfig.hpp"

class TDirectory;

constexpr const char* kTagBranch = "evtag";
constexpr const char* kTagTree = "evTree";
constexpr const char* kReadMe = "ReadMe";
constexpr const char* kNormLine = "norm per axis:";

std::string RunName(const std::string& in_path);
std::string TagFilePath(const std::string& out_dir, const std::string& in_path);

std::vector<std::string> ReadMeLines(const Config& cfg);
void WriteReadMe(TDirectory& dir, const Config& cfg);
std::vector<double> ReadNorms(const std::string& tag_file);

Long64_t EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir);

#endif
