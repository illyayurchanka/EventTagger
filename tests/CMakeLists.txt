set(ET_WORK_DIR ${CMAKE_CURRENT_BINARY_DIR}/work)
file(MAKE_DIRECTORY ${ET_WORK_DIR})

add_library(et_test_common STATIC common/TestMain.cpp common/TestFiles.cpp common/TestTree.cpp)
target_include_directories(et_test_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/common)
target_compile_definitions(et_test_common PUBLIC ET_WORK_DIR="${ET_WORK_DIR}")
target_link_directories(et_test_common PUBLIC ${ROOT_LIBRARY_DIR})
target_link_libraries(et_test_common PUBLIC EventTagger::EventTag)

function(et_add_tests category)
  cmake_parse_arguments(ET "" "" "SOURCES;LIBS" ${ARGN})
  set(exe test_${category})
  add_executable(${exe} ${ET_SOURCES})
  target_link_libraries(${exe} PRIVATE et_test_common ${ET_LIBS})
  set_target_properties(${exe} PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR};${EVENTTAGGER_OUTPUT_DIR}")
  add_test(NAME ${category} COMMAND ${exe} "--test-case-exclude=todo:*" --no-skipped-summary)
  add_test(NAME ${category}.todo COMMAND ${exe} "--test-case=todo:*")
  set_tests_properties(${category} PROPERTIES LABELS ${category} ENVIRONMENT "${ET_TASK_ENV}")
  set_tests_properties(${category}.todo PROPERTIES LABELS "${category};todo" ENVIRONMENT "${ET_TASK_ENV}"
                       SKIP_REGULAR_EXPRESSION "test cases:[ ]+0 \\|")
endfunction()

et_add_tests(common SOURCES common/test_common.cpp)

foreach(category config input tag format codec distance output)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${category}/CMakeLists.txt)
    add_subdirectory(${category})
  endif()
endforeach()

if(EVENTTAGGER_BUILD_APPS)
  add_subdirectory(apps)
endif()

if(NOT EVENTTAGGER_BUILD_TASK)
  message(STATUS "EventTagger tests: EVENTTAGGER_BUILD_TASK=OFF, task tests skipped")
  return()
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/task/CMakeLists.txt)
  add_subdirectory(task)
endif()

add_test(NAME build.task_off COMMAND ${CMAKE_COMMAND}
         -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -DBINARY_DIR=${ET_WORK_DIR}/build_task_off
         -DCACHE_ARGS=-DAnalysisTree_DIR=${AnalysisTree_DIR}|-DROOT_DIR=${ROOT_DIR}|-Dyaml-cpp_DIR=${yaml-cpp_DIR}
         -P ${CMAKE_CURRENT_SOURCE_DIR}/build_task_off.cmake)
set_tests_properties(build.task_off PROPERTIES LABELS build TIMEOUT 900)
