# Runs macro/run_evtag.C on a config that must be rejected, and checks that it fails cleanly:
# exit code 1, the expected message, and nothing written to the output folder.
#   cmake -DROOT_EXE=... -DMACRO=... -DCONFIG=... -DLIST=... -DOUT=... -DEXPECT_OUT=<regex> -P expect_task_fail.cmake
file(REMOVE_RECURSE "${OUT}")
execute_process(COMMAND "${ROOT_EXE}" -l -b -q "${MACRO}(\"${CONFIG}\",\"${LIST}\",\"${OUT}\")"
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
set(all "${out}${err}")
if(NOT rc STREQUAL "1")
  message(FATAL_ERROR "exit code ${rc}, expected 1\n${all}")
endif()
if(NOT all MATCHES "${EXPECT_OUT}")
  message(FATAL_ERROR "output does not match '${EXPECT_OUT}':\n${all}")
endif()
if(EXISTS "${OUT}")
  message(FATAL_ERROR "${OUT} was created, expected no output")
endif()
message(STATUS "failed cleanly: ${EXPECT_OUT}")
