cmake_minimum_required(VERSION 3.16)
project(EventTagger VERSION 0.1.0 LANGUAGES CXX)

# Layout:
#   src/lib   libEventTag      EventTagger::EventTag  config, tag format, encode/decode, input helpers, viz plots
#   src/task  libEventTagTask  EventTagger::Task      EventTagTask (AnalysisTree::Task) + ROOT dictionary
#   src/apps  EventTagEncoder, EventTagDecoder, EventTagViz (command-line front ends of libEventTag)
# Usable from another project with find_package(EventTagger) after `cmake --install`, or with
# add_subdirectory(EventTagger); both give the EventTagger::* targets.

# top-level build or add_subdirectory()? (PROJECT_IS_TOP_LEVEL needs CMake 3.21)
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(EVENTTAGGER_TOP_LEVEL ON)
else()
  set(EVENTTAGGER_TOP_LEVEL OFF)
endif()

option(EVENTTAGGER_BUILD_TASK "Build EventTagTask (needs AnalysisTreeInfra/TaskManager and rootcling)" ON)
option(EVENTTAGGER_BUILD_APPS "Build EventTagEncoder, EventTagDecoder and EventTagViz" ON)
option(EVENTTAGGER_TESTS "Build the EventTagger tests (top-level builds only)" ${EVENTTAGGER_TOP_LEVEL})

if(EVENTTAGGER_TOP_LEVEL)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # for clangd
  if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
  endif()
endif()

include(GNUInstallDirs)
set(EVENTTAGGER_INSTALL_INCLUDEDIR "${CMAKE_INSTALL_INCLUDEDIR}/EventTagger")
set(EVENTTAGGER_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/EventTagger")
# executables and libraries land directly in the build folder (build/EventTagEncoder,
# build/libEventTagTask...), as before the split into src/ and apps/
set(EVENTTAGGER_OUTPUT_DIR "${PROJECT_BINARY_DIR}")
# installed binaries find libEventTag* relative to themselves (cmake --install --prefix works),
# AnalysisTree at the absolute path it was found at
if(APPLE)
  set(EVENTTAGGER_ORIGIN "@loader_path")
else()
  set(EVENTTAGGER_ORIGIN "$ORIGIN")
endif()
file(RELATIVE_PATH EVENTTAGGER_BIN_TO_LIB "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")

# AnalysisTree install prefix (default: ../AT/install next to this folder)
set(AnalysisTree_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../AT/install/lib/cmake/AnalysisTree" CACHE PATH "AnalysisTree cmake dir")

find_package(ROOT REQUIRED COMPONENTS Core RIO Tree Hist Gpad Graf)
find_package(AnalysisTree REQUIRED)  # AnalysisTreeBase always; AnalysisTreeInfra only for the task
find_package(yaml-cpp REQUIRED)      # config parser, same as dileptonanalysis (brew install yaml-cpp)
if(TARGET yaml-cpp::yaml-cpp)        # yaml-cpp >= 0.8; the plain `yaml-cpp` target is deprecated there
  set(EVENTTAGGER_YAML_TARGET yaml-cpp::yaml-cpp)
else()
  set(EVENTTAGGER_YAML_TARGET yaml-cpp)
endif()
get_filename_component(AnalysisTree_INSTALL_DIR "${AnalysisTree_DIR}/../../.." ABSOLUTE)

add_subdirectory(src/lib)
if(EVENTTAGGER_BUILD_TASK)
  add_subdirectory(src/task)
endif()
if(EVENTTAGGER_BUILD_APPS)
  add_subdirectory(src/apps)
endif()

# ---------------------------------------------------------------- package (find_package support)
include(CMakePackageConfigHelpers)
install(EXPORT EventTaggerTargets NAMESPACE EventTagger:: DESTINATION ${EVENTTAGGER_INSTALL_CMAKEDIR})
configure_package_config_file(cmake/EventTaggerConfig.cmake.in
  ${PROJECT_BINARY_DIR}/EventTaggerConfig.cmake
  INSTALL_DESTINATION ${EVENTTAGGER_INSTALL_CMAKEDIR})
write_basic_package_version_file(${PROJECT_BINARY_DIR}/EventTaggerConfigVersion.cmake
  COMPATIBILITY SameMajorVersion)
install(FILES ${PROJECT_BINARY_DIR}/EventTaggerConfig.cmake ${PROJECT_BINARY_DIR}/EventTaggerConfigVersion.cmake
  DESTINATION ${EVENTTAGGER_INSTALL_CMAKEDIR})

# ---------------------------------------------------------------- tests
# cmake --build build && (cd build && ctest --output-on-failure)
if(EVENTTAGGER_TESTS AND EVENTTAGGER_TOP_LEVEL)
  enable_testing()
  add_subdirectory(tests)
endif()
