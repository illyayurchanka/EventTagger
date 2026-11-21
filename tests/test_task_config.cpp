#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <string>

#include "EventTagTask.hpp"

namespace {
std::string ConfigPath(int n) { return std::string(ET_CONFIG_DIR) + "/tags_" + std::to_string(n) + ".yaml"; }
}

TEST_CASE("task config: 1, 2, 7, 8, 9 tags construct") {
  for (int n : {1, 2, 7, 8, 9}) {
    CAPTURE(n);
    const EventTagTask task(ConfigPath(n));
    CHECK(task.GetConfig().axes.size() == static_cast<size_t>(n));
  }
}

TEST_CASE("task config: 10 tags throw in the constructor") {
  CHECK_THROWS_WITH_AS(EventTagTask(ConfigPath(10)), doctest::Contains("no more than 9 tags are supported"),
                       std::runtime_error);
}
