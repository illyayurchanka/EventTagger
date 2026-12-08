#ifndef EVENTTAGGER_EVENTTAGDISTANCE_HPP
#define EVENTTAGGER_EVENTTAGDISTANCE_HPP

#include <string>
#include <vector>

#include <RtypesCore.h>

constexpr const char* kMaskBranch = "evmask";
constexpr const char* kMaskTree = "filtTree";

int TagDistance2(ULong64_t a, ULong64_t b);
bool WithinDistance(ULong64_t tag, ULong64_t center, double max_distance);
void CheckDistance(double max_distance);

struct NearEvent {
  Long64_t entry{0};
  ULong64_t tag{0};
  int distance2{0};
};

std::vector<NearEvent> NearEvents(const std::string& tag_file, ULong64_t center, double max_distance);

std::string MaskFilePath(const std::string& out_dir, const std::string& in_path);

#endif
