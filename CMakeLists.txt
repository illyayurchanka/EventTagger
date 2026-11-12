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
find_package(yaml-cpp REQUIRED)  # config parser, same as dileptonanalysis (brew install yaml-cpp)

add_executable(EventTagEncoder EventTagEncoder.cpp)
target_link_directories(EventTagEncoder PRIVATE ${ROOT_LIBRARY_DIR})  # AnalysisTree exports bare "EG"
target_link_libraries(EventTagEncoder PRIVATE AnalysisTreeBase ROOT::Core ROOT::RIO ROOT::Tree yaml-cpp)
set_target_properties(EventTagEncoder PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")

# decoder: tag -> event properties, shares config/format logic with the encoder (EventTagCommon.hpp)
add_executable(EventTagDecoder EventTagDecoder.cpp)
target_link_directories(EventTagDecoder PRIVATE ${ROOT_LIBRARY_DIR})
target_link_libraries(EventTagDecoder PRIVATE AnalysisTreeBase ROOT::Core yaml-cpp)  # AnalysisTree only for its headers
set_target_properties(EventTagDecoder PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")

# visualizer: histogram of each tag field with the bin edges and tag numbers drawn on top
add_executable(EventTagViz EventTagViz.cpp)
target_link_directories(EventTagViz PRIVATE ${ROOT_LIBRARY_DIR})
target_link_libraries(EventTagViz PRIVATE AnalysisTreeBase ROOT::Core ROOT::RIO ROOT::Tree ROOT::Hist ROOT::Gpad ROOT::Graf yaml-cpp)
set_target_properties(EventTagViz PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")

# EventTagTask: the encoder as an AnalysisTree::Task for the TaskManager (like dileptonanalysis);
# the dictionary lets the ROOT macro macro/run_evtag.C use it
include(${ROOT_USE_FILE})  # ROOT_GENERATE_DICTIONARY
set(ET_YAML_INC "${YAML_CPP_INCLUDE_DIR}")  # from yaml-cpp-config; the plain `yaml-cpp` target is an alias without include dirs
get_filename_component(AnalysisTree_INSTALL_DIR "${AnalysisTree_DIR}/../../.." ABSOLUTE)
ROOT_GENERATE_DICTIONARY(G__EventTagTask EventTagTask.hpp LINKDEF EventTagLinkDef.h
  OPTIONS -I${CMAKE_CURRENT_SOURCE_DIR} -I${AnalysisTree_INSTALL_DIR}/include -I${ET_YAML_INC})
add_library(EventTagTask SHARED EventTagTask.cpp G__EventTagTask.cxx)
target_include_directories(EventTagTask PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${AnalysisTree_INSTALL_DIR}/include)
target_link_directories(EventTagTask PUBLIC ${ROOT_LIBRARY_DIR})
target_link_libraries(EventTagTask PUBLIC AnalysisTreeBase AnalysisTreeInfra ROOT::Core ROOT::RIO ROOT::Tree yaml-cpp)
set_target_properties(EventTagTask PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")

# environment for ROOT macros (like dileptonanalysis' config.sh):  source build/evtag_env.sh
set(ET_LIB_PATH "${CMAKE_CURRENT_BINARY_DIR}:${AnalysisTree_LIBRARY_DIR}")
set(ET_INC_PATH "${CMAKE_CURRENT_SOURCE_DIR}:${AnalysisTree_INSTALL_DIR}/include:${ET_YAML_INC}")
configure_file(cmake/evtag_env.sh.in ${CMAKE_CURRENT_BINARY_DIR}/evtag_env.sh @ONLY)
set(ET_TASK_ENV "DYLD_LIBRARY_PATH=${ET_LIB_PATH};LD_LIBRARY_PATH=${ET_LIB_PATH};ROOT_INCLUDE_PATH=${ET_INC_PATH}")  # for the tests

# tests: cmake --build build && (cd build && ctest --output-on-failure)
option(EVENTTAGGER_TESTS "Build the EventTagger tests" ON)
if(EVENTTAGGER_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
