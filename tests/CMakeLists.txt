# EventTagger tests. Run from the build folder:  ctest --output-on-failure
#   unit    doctest unit tests of Tag::Bin, ReadConfig, ReadFileList (no ROOT file needed)
#           and TagDistance (test_distance)
#   cli     command-line handling
#   e2e     full runs on example_data/00001, checked entry by entry by check_output
#   errors  error paths on bad configs and tiny generated files (make_fixtures)
#   decode  EventTagDecoder: unit tests (test_decoder), CLI, and a real-data round trip (check_decode)
#   viz     EventTagViz: CLI, and a run on example data that must write evtag_viz.pdf/.png
#   task    EventTagTask via macro/run_evtag.C in ROOT (TaskManager), output checked by check_task;
#           retag re-runs it on its own output

set(ET_TEST_DIR ${CMAKE_CURRENT_BINARY_DIR}/work)
file(MAKE_DIRECTORY ${ET_TEST_DIR})
set(ET_EXAMPLE_FILE "${CMAKE_CURRENT_SOURCE_DIR}/../../example_data/00001/00001.analysistree.root"
    CACHE FILEPATH "AnalysisTree file for the end-to-end tests")
set(CFG ${CMAKE_CURRENT_SOURCE_DIR}/configs)
set(RUN ${CMAKE_CURRENT_SOURCE_DIR}/run_expect.cmake)

function(et_test_exe name)
  add_executable(${name} ${name}.cpp)
  target_link_directories(${name} PRIVATE ${ROOT_LIBRARY_DIR})
  target_link_libraries(${name} PRIVATE AnalysisTreeBase ROOT::Core ROOT::RIO ROOT::Tree yaml-cpp)
  set_target_properties(${name} PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")
endfunction()
et_test_exe(test_unit)
et_test_exe(check_output)
et_test_exe(make_fixtures)
et_test_exe(test_decoder)
et_test_exe(check_decode)
et_test_exe(check_task)

# et_expect(<test> <exit code> <regex or ""> <args...>): run EventTagEncoder with args
function(et_expect name rc regex)
  string(REPLACE ";" "$<SEMICOLON>" joined "${ARGN}")  # keep the command one -D argument
  set(args "-DCMD=$<TARGET_FILE:EventTagEncoder>$<SEMICOLON>${joined}" -DEXPECT_RC=${rc} -DWORKDIR=${ET_TEST_DIR})
  if(regex)
    list(APPEND args "-DEXPECT_OUT=${regex}")
  endif()
  add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} ${args} -P ${RUN})
endfunction()

# ed_expect(<test> <exit code> <regex or ""> <args...>): same for EventTagDecoder
function(ed_expect name rc regex)
  string(REPLACE ";" "$<SEMICOLON>" joined "${ARGN}")
  set(args "-DCMD=$<TARGET_FILE:EventTagDecoder>$<SEMICOLON>${joined}" -DEXPECT_RC=${rc} -DWORKDIR=${ET_TEST_DIR})
  if(regex)
    list(APPEND args "-DEXPECT_OUT=${regex}")
  endif()
  add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} ${args} -P ${RUN})
endfunction()

# vz_expect(<test> <exit code> <regex or ""> <args...>): same for EventTagViz
function(vz_expect name rc regex)
  string(REPLACE ";" "$<SEMICOLON>" joined "${ARGN}")
  set(args "-DCMD=$<TARGET_FILE:EventTagViz>$<SEMICOLON>${joined}" -DEXPECT_RC=${rc} -DWORKDIR=${ET_TEST_DIR})
  if(regex)
    list(APPEND args "-DEXPECT_OUT=${regex}")
  endif()
  add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} ${args} -P ${RUN})
endfunction()

# ---------------------------------------------------------------- unit
add_test(NAME unit COMMAND test_unit)

# TagDistance (EventTagCommon.hpp): no ROOT file needed, AnalysisTree headers only
et_test_exe(test_distance)
add_test(NAME unit.distance COMMAND test_distance)

# ---------------------------------------------------------------- cli
add_test(NAME cli.no_args COMMAND ${CMAKE_COMMAND} -DCMD=$<TARGET_FILE:EventTagEncoder> -DEXPECT_RC=1 -DEXPECT_OUT=Usage: -P ${RUN})
et_expect(cli.unknown_flag 1 "unknown option -x" -x)
et_expect(cli.missing_value 1 "missing value for -i" -i)
et_expect(cli.no_list_no_dir 1 "no file list.*and output dir" -i ${CFG}/example.yaml)
et_expect(cli.no_dir 1 "no output dir" -i ${CFG}/example.yaml -f ${ET_TEST_DIR}/example.list)
et_expect(cli.no_list 1 "no file list" -i ${CFG}/example.yaml -o ${ET_TEST_DIR}/out_x)
et_expect(cli.missing_config 1 "EventTagEncoder:" -i ${ET_TEST_DIR}/does_not_exist.yaml -f x -o y)
et_expect(cli.missing_list 1 "cannot open file list" -i ${CFG}/example.yaml -f ${ET_TEST_DIR}/no_such.list -o ${ET_TEST_DIR}/out_x)

# ---------------------------------------------------------------- decoder
add_test(NAME decode.unit COMMAND test_decoder)
add_test(NAME decode.no_args COMMAND ${CMAKE_COMMAND} -DCMD=$<TARGET_FILE:EventTagDecoder> -DEXPECT_RC=1 -DEXPECT_OUT=Usage: -P ${RUN})
ed_expect(decode.tag 0 "12 <= b < 14.*4.7124 <= psi < 6.2832.*0 <= M < 50" -i ${CFG}/example.yaml 070401)
ed_expect(decode.tag_flow 0 "b < 0  .underflow.*M >= 1000  .overflow" -i ${CFG}/example.yaml 000106)
ed_expect(decode.bad_index 1 "bin index 9 outside 0..5" -i ${CFG}/example.yaml 010901)
ed_expect(decode.wrong_length 1 "tag has 2 indices, config defines 3" -i ${CFG}/example.yaml 0101)
ed_expect(decode.no_tags 1 "Usage:" -i ${CFG}/example.yaml)
ed_expect(decode.unknown_flag 1 "unknown option -c" -i ${CFG}/example.yaml -c x.csv)
ed_expect(decode.old_format 1 "only digits allowed" -i ${CFG}/example.yaml 7,4,1)
ed_expect(decode.odd_length 1 "not a multiple of 2" -i ${CFG}/example.yaml 07041)

# ---------------------------------------------------------------- viz
add_test(NAME viz.no_args COMMAND ${CMAKE_COMMAND} -DCMD=$<TARGET_FILE:EventTagViz> -DEXPECT_RC=1 -DEXPECT_OUT=Usage: -P ${RUN})
vz_expect(viz.no_list 1 "no file list" -i ${CFG}/example.yaml -o ${ET_TEST_DIR}/out_viz)
vz_expect(viz.no_dir 1 "no output dir" -i ${CFG}/example.yaml -f x.list)

# ---------------------------------------------------------------- e2e on example data
if(EXISTS ${ET_EXAMPLE_FILE})
  file(WRITE ${ET_TEST_DIR}/example.list "# example data\n${ET_EXAMPLE_FILE}\n")
  configure_file(${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/copy2.analysistree.root COPYONLY)
  file(WRITE ${ET_TEST_DIR}/two.list "${ET_EXAMPLE_FILE}\n${ET_TEST_DIR}/copy2.analysistree.root\n")
  configure_file(${CFG}/fromconfig.yaml.in ${ET_TEST_DIR}/fromconfig.yaml @ONLY)

  # flags; output folder is nested and does not exist yet
  et_expect(e2e.run_flags 0 "events ->" -i ${CFG}/example.yaml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_flags/a/b)
  add_test(NAME e2e.check_flags COMMAND check_output ${CFG}/example.yaml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_flags/a/b)
  set_tests_properties(e2e.run_flags PROPERTIES FIXTURES_SETUP run_flags)
  set_tests_properties(e2e.check_flags PROPERTIES FIXTURES_REQUIRED run_flags)

  # decoder round trip on the same output: every original value lies in the interval decoded from evtag
  add_test(NAME decode.e2e_roundtrip COMMAND check_decode ${CFG}/example.yaml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_flags/a/b)
  set_tests_properties(decode.e2e_roundtrip PROPERTIES FIXTURES_REQUIRED run_flags)

  # filelist and dir from the config
  et_expect(e2e.run_config 0 "events ->" -i ${ET_TEST_DIR}/fromconfig.yaml)
  add_test(NAME e2e.check_config COMMAND check_output ${ET_TEST_DIR}/fromconfig.yaml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_fromconfig)
  set_tests_properties(e2e.run_config PROPERTIES FIXTURES_SETUP run_config)
  set_tests_properties(e2e.check_config PROPERTIES FIXTURES_REQUIRED run_config)

  # -o overrides [output] dir
  et_expect(e2e.run_override 0 "out_override" -i ${ET_TEST_DIR}/fromconfig.yaml -o ${ET_TEST_DIR}/out_override)
  add_test(NAME e2e.check_override COMMAND check_output ${ET_TEST_DIR}/fromconfig.yaml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_override)
  set_tests_properties(e2e.run_override PROPERTIES FIXTURES_SETUP run_override)
  set_tests_properties(e2e.check_override PROPERTIES FIXTURES_REQUIRED run_override)

  # two inputs -> two outputs, one CSV
  et_expect(e2e.run_two 0 "copy2" -i ${CFG}/example.yaml -f ${ET_TEST_DIR}/two.list -o ${ET_TEST_DIR}/out_two)
  add_test(NAME e2e.check_two_first COMMAND check_output ${CFG}/example.yaml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_two)
  add_test(NAME e2e.check_two_second COMMAND check_output ${CFG}/example.yaml ${ET_TEST_DIR}/copy2.analysistree.root ${ET_TEST_DIR}/out_two)
  set_tests_properties(e2e.run_two PROPERTIES FIXTURES_SETUP run_two)
  set_tests_properties(e2e.check_two_first e2e.check_two_second PROPERTIES FIXTURES_REQUIRED run_two)

  # visualizer on the real file: both images written
  vz_expect(viz.e2e_run 0 "evtag_viz.png" -i ${CFG}/example.yaml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_viz)
  add_test(NAME viz.e2e_files COMMAND ${CMAKE_COMMAND} -E cat ${ET_TEST_DIR}/out_viz/evtag_viz.pdf ${ET_TEST_DIR}/out_viz/evtag_viz.png)
  set_tests_properties(viz.e2e_run PROPERTIES FIXTURES_SETUP run_viz)
  set_tests_properties(viz.e2e_files PROPERTIES FIXTURES_REQUIRED run_viz)
  vz_expect(viz.unknown_field 1 "no field no_such_field" -i ${CFG}/bad_field.yaml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_err)

  # EventTagTask through the TaskManager: run macro/run_evtag.C in ROOT, then check its output
  find_program(ET_ROOT_EXE root HINTS ${ROOT_BINDIR})
  if(ET_ROOT_EXE)
    set(ET_TASK_OUT ${ET_TEST_DIR}/out_task)
    add_test(NAME task.run COMMAND ${ET_ROOT_EXE} -l -b -q
             "${CMAKE_SOURCE_DIR}/macro/run_evtag.C(\"${CFG}/example.yaml\",\"${ET_TEST_DIR}/example.list\",\"${ET_TASK_OUT}\")")
    set_tests_properties(task.run PROPERTIES ENVIRONMENT "${ET_TASK_ENV}" PASS_REGULAR_EXPRESSION "EventTagTask: tagged [0-9]+ events"
                         FIXTURES_SETUP run_task)
    add_test(NAME task.check COMMAND check_task ${CFG}/example.yaml ${ET_EXAMPLE_FILE} ${ET_TASK_OUT})
    set_tests_properties(task.check PROPERTIES FIXTURES_REQUIRED run_task)
    # retag the task's own output: the old EventTag branch is replaced, not duplicated
    file(WRITE ${ET_TEST_DIR}/task_out.list "${ET_TASK_OUT}/evtag.analysistree.root\n")
    add_test(NAME task.retag COMMAND ${ET_ROOT_EXE} -l -b -q
             "${CMAKE_SOURCE_DIR}/macro/run_evtag.C(\"${CFG}/example.yaml\",\"${ET_TEST_DIR}/task_out.list\",\"${ET_TEST_DIR}/out_retag\")")
    set_tests_properties(task.retag PROPERTIES ENVIRONMENT "${ET_TASK_ENV}" FIXTURES_REQUIRED run_task FIXTURES_SETUP run_retag
                         PASS_REGULAR_EXPRESSION "replacing it.*EventTagTask: tagged [0-9]+ events")
    add_test(NAME task.check_retag COMMAND check_task ${CFG}/example.yaml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_retag)
    set_tests_properties(task.check_retag PROPERTIES FIXTURES_REQUIRED "run_task;run_retag")
  endif()

  # bad tag definitions against the real file
  et_expect(errors.unknown_branch 1 "EventTagEncoder:" -i ${CFG}/bad_branch.yaml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_err)
  et_expect(errors.unknown_field 1 "no field no_such_field" -i ${CFG}/bad_field.yaml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_err)
  et_expect(errors.not_event_header 1 "not an event header" -i ${CFG}/not_header.yaml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_err)
else()
  message(WARNING "EventTagger tests: ${ET_EXAMPLE_FILE} not found, end-to-end tests skipped")
endif()

file(WRITE ${ET_TEST_DIR}/missing_input.list "${ET_TEST_DIR}/no_such_file.root\n")
et_expect(errors.missing_input 1 "cannot open" -i ${CFG}/hdr.yaml -f ${ET_TEST_DIR}/missing_input.list -o ${ET_TEST_DIR}/out_err)

# ---------------------------------------------------------------- generated fixtures
set(FIX ${ET_TEST_DIR}/fixtures)
add_test(NAME fixtures.make COMMAND make_fixtures ${FIX})
set_tests_properties(fixtures.make PROPERTIES FIXTURES_SETUP generated)
foreach(f nodot noconf twotrees)
  file(WRITE ${ET_TEST_DIR}/${f}.list "${FIX}/${f}.root\n")
endforeach()

et_expect(errors.no_configuration 1 "no Configuration" -i ${CFG}/hdr.yaml -f ${ET_TEST_DIR}/noconf.list -o ${ET_TEST_DIR}/out_err)
et_expect(errors.no_tree 1 "tree is required" -i ${CFG}/no_tree.yaml -f ${ET_TEST_DIR}/twotrees.list -o ${ET_TEST_DIR}/out_err)
et_expect(errors.wrong_tree 1 "tree 'NoSuchTree' not found in" -i ${CFG}/wrong_tree.yaml -f ${ET_TEST_DIR}/twotrees.list -o ${ET_TEST_DIR}/out_err)
et_expect(fixtures.two_trees_named 0 "5 events" -i ${CFG}/hdr_named_tree.yaml -f ${ET_TEST_DIR}/twotrees.list -o ${ET_TEST_DIR}/out_named)
et_expect(fixtures.run_nodot 0 "5 events" -i ${CFG}/nodot.yaml -f ${ET_TEST_DIR}/nodot.list -o ${ET_TEST_DIR}/out_nodot)
add_test(NAME fixtures.check_nodot COMMAND check_output ${CFG}/nodot.yaml ${FIX}/nodot.root ${ET_TEST_DIR}/out_nodot)
set_tests_properties(errors.no_configuration errors.no_tree errors.wrong_tree fixtures.two_trees_named fixtures.run_nodot
                     PROPERTIES FIXTURES_REQUIRED generated)
set_tests_properties(fixtures.run_nodot PROPERTIES FIXTURES_SETUP run_nodot)
set_tests_properties(fixtures.check_nodot PROPERTIES FIXTURES_REQUIRED "generated;run_nodot")
