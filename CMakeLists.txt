cmake_minimum_required(VERSION 3.16)
project(EventTagger CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # for clangd
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# AnalysisTree install prefix (default: ../AT/install next to this folder)
set(AnalysisTree_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../AT/install/lib/cmake/AnalysisTree" CACHE PATH "AnalysisTree cmake dir")

find_package(ROOT REQUIRED COMPONENTS Core RIO Tree)
find_package(AnalysisTree REQUIRED)

add_executable(EventTagger EventTagger.cpp)
target_link_directories(EventTagger PRIVATE ${ROOT_LIBRARY_DIR})  # AnalysisTree exports bare "EG"
target_include_directories(EventTagger PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)  # toml.hpp
target_link_libraries(EventTagger PRIVATE AnalysisTreeBase ROOT::Core ROOT::RIO ROOT::Tree)
set_target_properties(EventTagger PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")

# tests: cmake --build build && (cd build && ctest --output-on-failure)
option(EVENTTAGGER_TESTS "Build the EventTagger tests" ON)
if(EVENTTAGGER_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
