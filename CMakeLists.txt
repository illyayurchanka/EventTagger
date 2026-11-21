cmake_minimum_required(VERSION 3.16)
project(EventTagger VERSION 0.1.0 LANGUAGES CXX)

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
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
  if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
  endif()
endif()

include(GNUInstallDirs)
set(EVENTTAGGER_INSTALL_INCLUDEDIR "${CMAKE_INSTALL_INCLUDEDIR}/EventTagger")
set(EVENTTAGGER_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/EventTagger")
set(EVENTTAGGER_OUTPUT_DIR "${PROJECT_BINARY_DIR}")
if(APPLE)
  set(EVENTTAGGER_ORIGIN "@loader_path")
else()
  set(EVENTTAGGER_ORIGIN "$ORIGIN")
endif()
file(RELATIVE_PATH EVENTTAGGER_BIN_TO_LIB "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")

set(AnalysisTree_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../AT/install/lib/cmake/AnalysisTree" CACHE PATH "AnalysisTree cmake dir")

find_package(ROOT REQUIRED COMPONENTS Core RIO Tree Hist Gpad Graf)
find_package(AnalysisTree REQUIRED)
find_package(yaml-cpp REQUIRED)
if(TARGET yaml-cpp::yaml-cpp)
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

include(CMakePackageConfigHelpers)
install(EXPORT EventTaggerTargets NAMESPACE EventTagger:: DESTINATION ${EVENTTAGGER_INSTALL_CMAKEDIR})
configure_package_config_file(cmake/EventTaggerConfig.cmake.in
  ${PROJECT_BINARY_DIR}/EventTaggerConfig.cmake
  INSTALL_DESTINATION ${EVENTTAGGER_INSTALL_CMAKEDIR})
write_basic_package_version_file(${PROJECT_BINARY_DIR}/EventTaggerConfigVersion.cmake
  COMPATIBILITY SameMajorVersion)
install(FILES ${PROJECT_BINARY_DIR}/EventTaggerConfig.cmake ${PROJECT_BINARY_DIR}/EventTaggerConfigVersion.cmake
  DESTINATION ${EVENTTAGGER_INSTALL_CMAKEDIR})

if(EVENTTAGGER_TESTS AND EVENTTAGGER_TOP_LEVEL)
  enable_testing()
  add_subdirectory(tests)
endif()
