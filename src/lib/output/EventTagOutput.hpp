/*
 * The tag file: for input <run>.analysistree.root, <output dir>/<run>.evtag.root holds tree evTree
 * (kTagTree) with branch evtag (kTagBranch), one tag per input event in the input's order, ready to friend,
 * and TMacro ReadMe (kReadMe): the full path of the input (a URL as given), the tag layout and an aligned table,
 * one row per TagAxis (branch.field, range, bins, how to cut out its bin, edges), then the norm of every axis,
 * so ReadMe->Print() in root -l <run>.evtag.root explains the tags (ReadMeLines, WriteReadMe).
 * The norms are also stored as the std::vector<double> norm (kNorm), one per axis in config order, which the
 * filter reads by default (Norms, WriteNorms, ReadNorms).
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
constexpr const char* kNorm = "norm";

std::string RunName(const std::string& in_path);
std::string TagFilePath(const std::string& out_dir, const std::string& in_path);

std::vector<std::string> ReadMeLines(const Config& cfg, const std::string& in_path);
void WriteReadMe(TDirectory& dir, const Config& cfg, const std::string& in_path);

std::vector<double> Norms(const Config& cfg);
void WriteNorms(TDirectory& dir, const Config& cfg);
std::vector<double> ReadNorms(TDirectory& tag_file);

Long64_t EncodeFile(const std::string& in_path, const Config& cfg, const std::string& out_dir);

#endif
