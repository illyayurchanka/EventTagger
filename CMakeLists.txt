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

find_package(ROOT REQUIRED COMPONENTS Core RIO Tree Hist Gpad Graf)
find_package(AnalysisTree REQUIRED)

add_executable(EventTagEncoder EventTagEncoder.cpp)
target_link_directories(EventTagEncoder PRIVATE ${ROOT_LIBRARY_DIR})  # AnalysisTree exports bare "EG"
target_link_libraries(EventTagEncoder PRIVATE AnalysisTreeBase ROOT::Core ROOT::RIO ROOT::Tree)
set_target_properties(EventTagEncoder PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")

# decoder: tag -> event properties, shares config/format logic with the encoder (EventTagCommon.hpp)
add_executable(EventTagDecoder EventTagDecoder.cpp)
target_link_directories(EventTagDecoder PRIVATE ${ROOT_LIBRARY_DIR})
target_link_libraries(EventTagDecoder PRIVATE AnalysisTreeBase ROOT::Core)  # only for the AnalysisTree headers
set_target_properties(EventTagDecoder PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")

# visualizer: histogram of each tag field with the bin edges and tag numbers drawn on top
add_executable(EventTagViz EventTagViz.cpp)
target_link_directories(EventTagViz PRIVATE ${ROOT_LIBRARY_DIR})
target_link_libraries(EventTagViz PRIVATE AnalysisTreeBase ROOT::Core ROOT::RIO ROOT::Tree ROOT::Hist ROOT::Gpad ROOT::Graf)
set_target_properties(EventTagViz PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")

# tests: cmake --build build && (cd build && ctest --output-on-failure)
option(EVENTTAGGER_TESTS "Build the EventTagger tests" ON)
if(EVENTTAGGER_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
