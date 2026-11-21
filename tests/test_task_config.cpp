// EventTagTask::SetYamlCfg on the tests/configs/tags_N.yaml configs (ctest label "task"), linked
// against EventTagger::Task: 1..9 tags load, 10 tags throw and leave the task unchanged.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <string>

#include "EventTagTask.hpp"

namespace {
std::string ConfigPath(int n) { return std::string(ET_CONFIG_DIR) + "/tags_" + std::to_string(n) + ".yaml"; }
}// namespace

TEST_CASE("task config: 1, 2, 7, 8, 9 tags load") {
  for (int n : {1, 2, 7, 8, 9}) {
    CAPTURE(n);
    EventTagTask task;
    task.SetYamlCfg(ConfigPath(n));
    CHECK(task.GetConfig().tags.size() == size_t(n));
  }
}

TEST_CASE("task config: 10 tags throw in SetYamlCfg, the task keeps its old config") {
  EventTagTask task;
  CHECK_THROWS_WITH_AS(task.SetYamlCfg(ConfigPath(10)), doctest::Contains("no more than 9 tags are supported"),
                       std::runtime_error);
  CHECK(task.GetConfig().tags.empty());

  task.SetYamlCfg(ConfigPath(2));
  CHECK_THROWS_AS(task.SetYamlCfg(ConfigPath(10)), std::runtime_error);
  CHECK(task.GetConfig().tags.size() == 2);
}
