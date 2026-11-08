# EventTagger tests. Run from the build folder:  ctest --output-on-failure
#   unit    doctest unit tests of Tag::Bin, ReadConfig, ReadFileList (no ROOT file needed)
#   cli     command-line handling
#   e2e     full runs on example_data/00001, checked entry by entry by check_output
#   errors  error paths on bad configs and tiny generated files (make_fixtures)

set(ET_TEST_DIR ${CMAKE_CURRENT_BINARY_DIR}/work)
file(MAKE_DIRECTORY ${ET_TEST_DIR})
set(ET_EXAMPLE_FILE "${CMAKE_CURRENT_SOURCE_DIR}/../../example_data/00001/00001.analysistree.root"
    CACHE FILEPATH "AnalysisTree file for the end-to-end tests")
set(CFG ${CMAKE_CURRENT_SOURCE_DIR}/configs)
set(RUN ${CMAKE_CURRENT_SOURCE_DIR}/run_expect.cmake)

function(et_test_exe name)
  add_executable(${name} ${name}.cpp)
  target_link_directories(${name} PRIVATE ${ROOT_LIBRARY_DIR})
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)  # toml.hpp
  target_link_libraries(${name} PRIVATE AnalysisTreeBase ROOT::Core ROOT::RIO ROOT::Tree)
  set_target_properties(${name} PROPERTIES BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}")
endfunction()
et_test_exe(test_unit)
et_test_exe(check_output)
et_test_exe(make_fixtures)

# et_expect(<test> <exit code> <regex or ""> <args...>): run EventTagger with args
function(et_expect name rc regex)
  string(REPLACE ";" "$<SEMICOLON>" joined "${ARGN}")  # keep the command one -D argument
  set(args "-DCMD=$<TARGET_FILE:EventTagger>$<SEMICOLON>${joined}" -DEXPECT_RC=${rc} -DWORKDIR=${ET_TEST_DIR})
  if(regex)
    list(APPEND args "-DEXPECT_OUT=${regex}")
  endif()
  add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} ${args} -P ${RUN})
endfunction()

# ---------------------------------------------------------------- unit
add_test(NAME unit COMMAND test_unit)

# ---------------------------------------------------------------- cli
add_test(NAME cli.no_args COMMAND ${CMAKE_COMMAND} -DCMD=$<TARGET_FILE:EventTagger> -DEXPECT_RC=1 -DEXPECT_OUT=Usage: -P ${RUN})
et_expect(cli.unknown_flag 1 "unknown option -x" -x)
et_expect(cli.missing_value 1 "missing value for -i" -i)
et_expect(cli.no_list_no_dir 1 "no file list.*and output dir" -i ${CFG}/example.toml)
et_expect(cli.no_dir 1 "no output dir" -i ${CFG}/example.toml -f ${ET_TEST_DIR}/example.list)
et_expect(cli.no_list 1 "no file list" -i ${CFG}/example.toml -o ${ET_TEST_DIR}/out_x)
et_expect(cli.missing_config 1 "EventTagger:" -i ${ET_TEST_DIR}/does_not_exist.toml -f x -o y)
et_expect(cli.missing_list 1 "cannot open file list" -i ${CFG}/example.toml -f ${ET_TEST_DIR}/no_such.list -o ${ET_TEST_DIR}/out_x)

# ---------------------------------------------------------------- e2e on example data
if(EXISTS ${ET_EXAMPLE_FILE})
  file(WRITE ${ET_TEST_DIR}/example.list "# example data\n${ET_EXAMPLE_FILE}\n")
  configure_file(${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/copy2.analysistree.root COPYONLY)
  file(WRITE ${ET_TEST_DIR}/two.list "${ET_EXAMPLE_FILE}\n${ET_TEST_DIR}/copy2.analysistree.root\n")
  configure_file(${CFG}/fromconfig.toml.in ${ET_TEST_DIR}/fromconfig.toml @ONLY)

  # flags; output folder is nested and does not exist yet
  et_expect(e2e.run_flags 0 "events ->" -i ${CFG}/example.toml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_flags/a/b)
  add_test(NAME e2e.check_flags COMMAND check_output ${CFG}/example.toml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_flags/a/b)
  set_tests_properties(e2e.run_flags PROPERTIES FIXTURES_SETUP run_flags)
  set_tests_properties(e2e.check_flags PROPERTIES FIXTURES_REQUIRED run_flags)

  # filelist and dir from the config
  et_expect(e2e.run_config 0 "events ->" -i ${ET_TEST_DIR}/fromconfig.toml)
  add_test(NAME e2e.check_config COMMAND check_output ${ET_TEST_DIR}/fromconfig.toml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_fromconfig)
  set_tests_properties(e2e.run_config PROPERTIES FIXTURES_SETUP run_config)
  set_tests_properties(e2e.check_config PROPERTIES FIXTURES_REQUIRED run_config)

  # -o overrides [output] dir
  et_expect(e2e.run_override 0 "out_override" -i ${ET_TEST_DIR}/fromconfig.toml -o ${ET_TEST_DIR}/out_override)
  add_test(NAME e2e.check_override COMMAND check_output ${ET_TEST_DIR}/fromconfig.toml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_override)
  set_tests_properties(e2e.run_override PROPERTIES FIXTURES_SETUP run_override)
  set_tests_properties(e2e.check_override PROPERTIES FIXTURES_REQUIRED run_override)

  # two inputs -> two outputs, one CSV
  et_expect(e2e.run_two 0 "copy2" -i ${CFG}/example.toml -f ${ET_TEST_DIR}/two.list -o ${ET_TEST_DIR}/out_two)
  add_test(NAME e2e.check_two_first COMMAND check_output ${CFG}/example.toml ${ET_EXAMPLE_FILE} ${ET_TEST_DIR}/out_two)
  add_test(NAME e2e.check_two_second COMMAND check_output ${CFG}/example.toml ${ET_TEST_DIR}/copy2.analysistree.root ${ET_TEST_DIR}/out_two)
  set_tests_properties(e2e.run_two PROPERTIES FIXTURES_SETUP run_two)
  set_tests_properties(e2e.check_two_first e2e.check_two_second PROPERTIES FIXTURES_REQUIRED run_two)

  # bad tag definitions against the real file
  et_expect(errors.unknown_branch 1 "EventTagger:" -i ${CFG}/bad_branch.toml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_err)
  et_expect(errors.unknown_field 1 "no field no_such_field" -i ${CFG}/bad_field.toml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_err)
  et_expect(errors.not_event_header 1 "not an event header" -i ${CFG}/not_header.toml -f ${ET_TEST_DIR}/example.list -o ${ET_TEST_DIR}/out_err)
else()
  message(WARNING "EventTagger tests: ${ET_EXAMPLE_FILE} not found, end-to-end tests skipped")
endif()

file(WRITE ${ET_TEST_DIR}/missing_input.list "${ET_TEST_DIR}/no_such_file.root\n")
et_expect(errors.missing_input 1 "cannot open" -i ${CFG}/hdr.toml -f ${ET_TEST_DIR}/missing_input.list -o ${ET_TEST_DIR}/out_err)

# ---------------------------------------------------------------- generated fixtures
set(FIX ${ET_TEST_DIR}/fixtures)
add_test(NAME fixtures.make COMMAND make_fixtures ${FIX})
set_tests_properties(fixtures.make PROPERTIES FIXTURES_SETUP generated)
foreach(f nodot noconf twotrees)
  file(WRITE ${ET_TEST_DIR}/${f}.list "${FIX}/${f}.root\n")
endforeach()

et_expect(errors.no_configuration 1 "no Configuration" -i ${CFG}/hdr.toml -f ${ET_TEST_DIR}/noconf.list -o ${ET_TEST_DIR}/out_err)
et_expect(errors.two_trees 1 "several trees" -i ${CFG}/hdr.toml -f ${ET_TEST_DIR}/twotrees.list -o ${ET_TEST_DIR}/out_err)
et_expect(fixtures.two_trees_named 0 "5 events" -i ${CFG}/hdr_named_tree.toml -f ${ET_TEST_DIR}/twotrees.list -o ${ET_TEST_DIR}/out_named)
et_expect(fixtures.run_nodot 0 "5 events" -i ${CFG}/nodot.toml -f ${ET_TEST_DIR}/nodot.list -o ${ET_TEST_DIR}/out_nodot)
add_test(NAME fixtures.check_nodot COMMAND check_output ${CFG}/nodot.toml ${FIX}/nodot.root ${ET_TEST_DIR}/out_nodot)
set_tests_properties(errors.no_configuration errors.two_trees fixtures.two_trees_named fixtures.run_nodot
                     PROPERTIES FIXTURES_REQUIRED generated)
set_tests_properties(fixtures.run_nodot PROPERTIES FIXTURES_SETUP run_nodot)
set_tests_properties(fixtures.check_nodot PROPERTIES FIXTURES_REQUIRED "generated;run_nodot")
