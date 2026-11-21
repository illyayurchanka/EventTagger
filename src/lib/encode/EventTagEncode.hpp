#ifndef EVENTTAGGER_EVENTTAGENCODE_HPP
#define EVENTTAGGER_EVENTTAGENCODE_HPP

#include <string>
#include <vector>

#include "config/EventTagConfig.hpp"

std::vector<int> EncodeValues(const Config& cfg, const std::vector<double>& values);

struct EncodeResult {
  long long events{0};
  std::string output;
};

EncodeResult EncodeFile(const std::string& in_path, Config& cfg, const std::string& out_dir);

#endif
