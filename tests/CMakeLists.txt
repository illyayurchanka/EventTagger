set(ET_DEFAULT_PYTHON "${PROJECT_SOURCE_DIR}/.venv/bin/python")
if(NOT EXISTS "${ET_DEFAULT_PYTHON}")
  find_program(ET_DEFAULT_PYTHON NAMES python3 python)
endif()
set(EVENTTAGGER_PYTHON "${ET_DEFAULT_PYTHON}" CACHE FILEPATH "Python with pytest and PyROOT for the tests")
execute_process(COMMAND "${EVENTTAGGER_PYTHON}" -c "import ROOT, pytest"
                RESULT_VARIABLE ET_PYTHON_RC OUTPUT_QUIET ERROR_VARIABLE ET_PYTHON_ERR)
if(NOT ET_PYTHON_RC EQUAL 0)
  message(FATAL_ERROR "EventTagger tests need a Python that can import ROOT and pytest; "
                      "${EVENTTAGGER_PYTHON} cannot:\n${ET_PYTHON_ERR}\n"
                      "Install pytest for ROOT's Python, e.g. in the source folder:\n"
                      "  uv venv --system-site-packages --python $(which python3) .venv && uv pip install pytest\n"
                      "or pass -DEVENTTAGGER_PYTHON=/path/to/python, or -DEVENTTAGGER_TESTS=OFF to build without tests.")
endif()

find_program(ET_ROOT_EXE root HINTS ${ROOT_BINDIR})
set(ET_TASK_LIB "")
if(TARGET EventTagTask)
  set(ET_TASK_LIB "$<TARGET_FILE:EventTagTask>")
endif()
set(ET_APPS_DIR "")
if(EVENTTAGGER_BUILD_APPS)
  set(ET_APPS_DIR "${EVENTTAGGER_OUTPUT_DIR}")
endif()

file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/paths.json CONTENT "{
  \"lib\": \"$<TARGET_FILE:EventTag>\",
  \"task_lib\": \"${ET_TASK_LIB}\",
  \"apps_dir\": \"${ET_APPS_DIR}\",
  \"root\": \"${ET_ROOT_EXE}\",
  \"source_dir\": \"${PROJECT_SOURCE_DIR}\",
  \"lib_dirs\": [\"${EVENTTAGGER_OUTPUT_DIR}\", \"${AnalysisTree_LIBRARY_DIR}\"],
  \"include_dirs\": [\"${PROJECT_SOURCE_DIR}/src/lib\", \"${PROJECT_SOURCE_DIR}/src/task\", \"${AnalysisTree_INSTALL_DIR}/include\", \"${AnalysisTree_INSTALL_DIR}/include/AnalysisTree\", \"${YAML_CPP_INCLUDE_DIR}\"]
}
")

file(GLOB ET_TEST_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.py)
foreach(file ${ET_TEST_FILES})
  string(REGEX REPLACE "^test_(.*)\\.py$" "\\1" name ${file})
  add_test(NAME ${name} COMMAND ${EVENTTAGGER_PYTHON} -m pytest -q -p no:cacheprovider ${file}
           WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  set_tests_properties(${name} PROPERTIES LABELS ${name} ENVIRONMENT "EVENTTAGGER_BUILD=${PROJECT_BINARY_DIR}")
endforeach()

if(EVENTTAGGER_BUILD_TASK)
  add_test(NAME build.task_off COMMAND ${CMAKE_COMMAND}
           -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -DBINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}/build_task_off
           -DCACHE_ARGS=-DAnalysisTree_DIR=${AnalysisTree_DIR}|-DROOT_DIR=${ROOT_DIR}|-Dyaml-cpp_DIR=${yaml-cpp_DIR}|-DEVENTTAGGER_PYTHON=${EVENTTAGGER_PYTHON}
           -P ${CMAKE_CURRENT_SOURCE_DIR}/build_task_off.cmake)
  set_tests_properties(build.task_off PROPERTIES LABELS build TIMEOUT 900)
endif()
