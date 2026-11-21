# EventTagger tests. Run from the build folder:  ctest --output-on-failure
# Groups (ctest labels, e.g. ctest -L config):
#   config  ReadConfig on valid and invalid YAML                                   test_config
#   codec   encode/decode round trip for 1, 2, 7, 8, 9 tags (10 must be rejected):
#             codec.lib.*   library API, known values, no ROOT file                 test_codec
#             codec.task.*  EventTagTask through the TaskManager on example_data   (also labelled task)
#   task    the codec.task.* tests; only with EVENTTAGGER_BUILD_TASK=ON
# The N-tag configs are tests/configs/tags_N.yaml.

set(ET_CONFIG_DIR ${CMAKE_CURRENT_SOURCE_DIR}/configs)
set(ET_WORK_DIR ${CMAKE_CURRENT_BINARY_DIR}/work)
file(MAKE_DIRECTORY ${ET_WORK_DIR})
set(ET_TAG_COUNTS 1 2 7 8 9)

# et_test_exe(<name> <library target>): a test program from <name>.cpp
function(et_test_exe name lib)
  add_executable(${name} ${name}.cpp)
  target_compile_definitions(${name} PRIVATE ET_CONFIG_DIR="${ET_CONFIG_DIR}")
  target_link_directories(${name} PRIVATE ${ROOT_LIBRARY_DIR})  # AnalysisTree exports bare "EG"
  target_link_libraries(${name} PRIVATE ${lib})
  set_target_properties(${name} PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")
endfunction()

# ---------------------------------------------------------------- config
et_test_exe(test_config EventTagger::EventTag)
add_test(NAME config COMMAND test_config)
set_tests_properties(config PROPERTIES LABELS config)

# ---------------------------------------------------------------- codec: library API
et_test_exe(test_codec EventTagger::EventTag)
foreach(n ${ET_TAG_COUNTS})
  add_test(NAME codec.lib.tags_${n} COMMAND test_codec "--test-case=codec tags_${n}")
endforeach()
add_test(NAME codec.lib.tags_10_rejected COMMAND test_codec "--test-case=codec tags_10 is rejected")
add_test(NAME codec.lib.errors COMMAND test_codec "--test-case=codec errors")
get_property(ET_LIB_TESTS DIRECTORY PROPERTY TESTS)
list(FILTER ET_LIB_TESTS INCLUDE REGEX "^codec\\.lib\\.")
set_tests_properties(${ET_LIB_TESTS} PROPERTIES LABELS codec)

# ---------------------------------------------------------------- codec: EventTagTask on real data
if(NOT EVENTTAGGER_BUILD_TASK)
  message(STATUS "EventTagger tests: EVENTTAGGER_BUILD_TASK=OFF, task tests skipped")
  return()
endif()

et_test_exe(test_task_config EventTagger::Task)
add_test(NAME codec.task.config COMMAND test_task_config)
set_tests_properties(codec.task.config PROPERTIES LABELS "codec;task")

set(ET_EXAMPLE_DIR "${PROJECT_SOURCE_DIR}/../example_data" CACHE PATH "folder with the AnalysisTree files for the task tests")
file(GLOB ET_EXAMPLE_FILES "${ET_EXAMPLE_DIR}/*/*.analysistree.root")
find_program(ET_ROOT_EXE root HINTS ${ROOT_BINDIR})
if(NOT ET_EXAMPLE_FILES OR NOT ET_ROOT_EXE)
  message(WARNING "EventTagger tests: no *.analysistree.root under ${ET_EXAMPLE_DIR} or no root executable, "
                  "task round-trip tests skipped")
  return()
endif()
list(SORT ET_EXAMPLE_FILES)
string(REPLACE ";" "\n" ET_LIST_TEXT "${ET_EXAMPLE_FILES}")
file(WRITE ${ET_WORK_DIR}/example.list "${ET_LIST_TEXT}\n")
set(ET_MACRO ${PROJECT_SOURCE_DIR}/macro/run_evtag.C)

et_test_exe(check_task EventTagger::EventTag)
foreach(n ${ET_TAG_COUNTS})
  set(out ${ET_WORK_DIR}/task_tags_${n})
  # run: TaskManager + EventTagTask through the macro, as a user would
  add_test(NAME codec.task.tags_${n}.run COMMAND ${ET_ROOT_EXE} -l -b -q
           "${ET_MACRO}(\"${ET_CONFIG_DIR}/tags_${n}.yaml\",\"${ET_WORK_DIR}/example.list\",\"${out}\")")
  set_tests_properties(codec.task.tags_${n}.run PROPERTIES ENVIRONMENT "${ET_TASK_ENV}" LABELS "codec;task"
                       PASS_REGULAR_EXPRESSION "EventTagTask: tagged [0-9]+ events" FIXTURES_SETUP task_tags_${n})
  # check: EventTag fields == bins recomputed from the inputs, and they decode back
  add_test(NAME codec.task.tags_${n}.check COMMAND check_task ${ET_CONFIG_DIR}/tags_${n}.yaml ${ET_WORK_DIR}/example.list ${out})
  set_tests_properties(codec.task.tags_${n}.check PROPERTIES LABELS "codec;task" FIXTURES_REQUIRED task_tags_${n})
endforeach()

# 10 tags: the macro stops at SetYamlCfg with exit code 1 and writes nothing
add_test(NAME codec.task.tags_10_rejected COMMAND ${CMAKE_COMMAND}
         -DROOT_EXE=${ET_ROOT_EXE} -DMACRO=${ET_MACRO} -DCONFIG=${ET_CONFIG_DIR}/tags_10.yaml
         -DLIST=${ET_WORK_DIR}/example.list -DOUT=${ET_WORK_DIR}/task_tags_10
         "-DEXPECT_OUT=run_evtag: config .*tags_10.yaml: no more than 9 tags are supported"
         -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_task_fail.cmake)
set_tests_properties(codec.task.tags_10_rejected PROPERTIES ENVIRONMENT "${ET_TASK_ENV}" LABELS "codec;task")
