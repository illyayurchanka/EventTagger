et_add_tests(task SOURCES test_task.cpp LIBS EventTagger::Task)

find_program(ET_ROOT_EXE root HINTS ${ROOT_BINDIR})
if(NOT ET_ROOT_EXE)
  message(WARNING "EventTagger tests: no root executable, run_evtag.C tests skipped")
  return()
endif()

set(ET_MACRO_DIR ${ET_WORK_DIR}/macro)
set(ET_MACRO ${PROJECT_SOURCE_DIR}/macro/run_evtag.C)

add_test(NAME task.macro.setup COMMAND test_task --test-case=macro:setup --no-skip)
set_tests_properties(task.macro.setup PROPERTIES LABELS task FIXTURES_SETUP macro_input)

function(et_macro_test name expr rc regex)
  add_test(NAME task.macro.${name} COMMAND ${CMAKE_COMMAND} -DROOT_EXE=${ET_ROOT_EXE} "-DEXPR=${expr}" -DEXPECT_RC=${rc}
           "-DEXPECT_OUT=${regex}" ${ARGN} -P ${CMAKE_CURRENT_SOURCE_DIR}/run_root.cmake)
  set_tests_properties(task.macro.${name} PROPERTIES LABELS task ENVIRONMENT "${ET_TASK_ENV}"
                       FIXTURES_REQUIRED macro_input FIXTURES_SETUP macro_${name})
endfunction()

et_macro_test(ok "${ET_MACRO}(\"${ET_MACRO_DIR}/x.yaml\",\"${ET_MACRO_DIR}/a.txt\",\"${ET_MACRO_DIR}/out_ok\")" 0
              "EventTagTask: tagged 3 events into 1 files")
et_macro_test(ten "${ET_MACRO}(\"${ET_MACRO_DIR}/ten.yaml\",\"${ET_MACRO_DIR}/a.txt\",\"${ET_MACRO_DIR}/out_ten\")" 1
              "run_evtag: .*no more than 9 tags" -DABSENT=${ET_MACRO_DIR}/out_ten)
et_macro_test(distance "${PROJECT_SOURCE_DIR}/macro/run_evdistance.C(\"${ET_MACRO_DIR}/x.yaml\",\"01\",1.,\"${ET_MACRO_DIR}/a.txt\",\"${ET_MACRO_DIR}/out_distance\")" 0
              "EventDistanceTask: 2 of 3 events within distance 1 of 01, masks in 1 files")
et_macro_test(distance_bad "${PROJECT_SOURCE_DIR}/macro/run_evdistance.C(\"${ET_MACRO_DIR}/x.yaml\",\"1\",1.,\"${ET_MACRO_DIR}/a.txt\",\"${ET_MACRO_DIR}/out_distance_bad\")" 1
              "run_evdistance: EventDistanceTask: " -DABSENT=${ET_MACRO_DIR}/out_distance_bad)
et_macro_test(twice "${CMAKE_CURRENT_SOURCE_DIR}/twice.C(\"${ET_MACRO_DIR}\")" 0 "twice: rc 0 0, tasks left 0")

foreach(name ok twice distance)
  add_test(NAME task.macro.${name}.check COMMAND test_task --test-case=macro:check_${name} --no-skip)
  set_tests_properties(task.macro.${name}.check PROPERTIES LABELS task FIXTURES_REQUIRED macro_${name})
endforeach()
