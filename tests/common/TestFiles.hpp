#ifndef EVENTTAGGER_TESTS_COMMON_TESTFILES_HPP
#define EVENTTAGGER_TESTS_COMMON_TESTFILES_HPP

#include <string>
#include <vector>

std::string FreshDir(const std::string& name);
std::string WriteText(const std::string& path, const std::string& text);
std::string WriteYaml(const std::string& name, const std::string& text);
std::string WriteFileList(const std::string& path, const std::vector<std::string>& files);

#endif
