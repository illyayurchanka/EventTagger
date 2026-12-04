#ifndef EVENTTAGGER_TESTS_COMMON_TESTTREE_HPP
#define EVENTTAGGER_TESTS_COMMON_TESTTREE_HPP

#include <string>
#include <vector>

#include <RtypesCore.h>

#include <AnalysisTree/Constants.hpp>

struct FieldSpec {
  std::string name;
  AnalysisTree::Types type{AnalysisTree::Types::kFloat};
  std::vector<double> values;
};

struct BranchSpec {
  std::string name;
  AnalysisTree::DetType type{AnalysisTree::DetType::kEventHeader};
  std::vector<FieldSpec> fields;
};

struct TreeSpec {
  std::string tree{"rTree"};
  std::vector<BranchSpec> branches;
  bool with_configuration{true};
};

TreeSpec SampleSpec();
const FieldSpec& FieldOf(const TreeSpec& spec, const std::string& branch, const std::string& field);
Long64_t WriteTree(const std::string& path, const TreeSpec& spec);
std::vector<ULong64_t> ReadTags(const std::string& path, const std::string& tree);
std::vector<bool> ReadMask(const std::string& path, const std::string& tree);

#endif
