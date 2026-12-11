if(NOT TARGET AnalysisTreeInfra)
  message(FATAL_ERROR "EVENTTAGGER_BUILD_TASK=ON needs AnalysisTreeInfra (TaskManager) from AnalysisTree; "
                      "configure with -DEVENTTAGGER_BUILD_TASK=OFF to build the library and tools without it")
endif()

include(${ROOT_USE_FILE})
set(ET_YAML_INC "${YAML_CPP_INCLUDE_DIR}")
set(ET_LIB_SRC "${PROJECT_SOURCE_DIR}/src/lib")

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${EVENTTAGGER_OUTPUT_DIR}")
ROOT_GENERATE_DICTIONARY(G__EventTagTask EventTagTask.hpp LINKDEF EventTagLinkDef.h NOINSTALL
  OPTIONS -I${CMAKE_CURRENT_SOURCE_DIR} -I${ET_LIB_SRC} -I${AnalysisTree_INSTALL_DIR}/include -I${ET_YAML_INC})

add_library(EventTagTask SHARED EventTagTask.cpp EventTagSelection.cpp G__EventTagTask.cxx)
add_library(EventTagger::Task ALIAS EventTagTask)
target_include_directories(EventTagTask PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
  $<BUILD_INTERFACE:${AnalysisTree_INSTALL_DIR}/include>
  $<INSTALL_INTERFACE:${EVENTTAGGER_INSTALL_INCLUDEDIR}>)
target_link_directories(EventTagTask PUBLIC ${ROOT_LIBRARY_DIR})
target_link_libraries(EventTagTask PUBLIC EventTag AnalysisTreeBase AnalysisTreeInfra ROOT::Core ROOT::RIO ROOT::Tree)
set_target_properties(EventTagTask PROPERTIES
  BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}"
  INSTALL_RPATH "${AnalysisTree_LIBRARY_DIR};${EVENTTAGGER_ORIGIN}"
  LIBRARY_OUTPUT_DIRECTORY "${EVENTTAGGER_OUTPUT_DIR}"
  EXPORT_NAME Task)

install(TARGETS EventTagTask EXPORT EventTaggerTargets
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES EventTagTask.hpp EventTagSelection.hpp DESTINATION ${EVENTTAGGER_INSTALL_INCLUDEDIR})
install(FILES ${EVENTTAGGER_OUTPUT_DIR}/libEventTagTask_rdict.pcm ${EVENTTAGGER_OUTPUT_DIR}/libEventTagTask.rootmap
        DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES ${PROJECT_SOURCE_DIR}/macro/run_evtag.C DESTINATION ${CMAKE_INSTALL_DATADIR}/EventTagger/macro)

set(ET_LIB_PATH "${EVENTTAGGER_OUTPUT_DIR}:${AnalysisTree_LIBRARY_DIR}")
set(ET_INC_PATH "${ET_LIB_SRC}:${CMAKE_CURRENT_SOURCE_DIR}:${AnalysisTree_INSTALL_DIR}/include:${AnalysisTree_INSTALL_DIR}/include/AnalysisTree:${ET_YAML_INC}")
configure_file(${PROJECT_SOURCE_DIR}/cmake/evtag_env.sh.in ${EVENTTAGGER_OUTPUT_DIR}/evtag_env.sh @ONLY)
install(CODE "
  set(ET_LIB_PATH \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}:${AnalysisTree_LIBRARY_DIR}\")
  set(ET_INC_PATH \"\${CMAKE_INSTALL_PREFIX}/${EVENTTAGGER_INSTALL_INCLUDEDIR}:${AnalysisTree_INSTALL_DIR}/include:${AnalysisTree_INSTALL_DIR}/include/AnalysisTree:${ET_YAML_INC}\")
  set(ET_ENV_FILE \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/EventTagger/evtag_env.sh\")
  message(STATUS \"Installing: \${ET_ENV_FILE}\")
  configure_file(\"${PROJECT_SOURCE_DIR}/cmake/evtag_env.sh.in\" \"\${ET_ENV_FILE}\" @ONLY)
")

set(ET_LIB_PATH "${EVENTTAGGER_OUTPUT_DIR}:${AnalysisTree_LIBRARY_DIR}")
set(ET_INC_PATH "${ET_LIB_SRC}:${CMAKE_CURRENT_SOURCE_DIR}:${AnalysisTree_INSTALL_DIR}/include:${AnalysisTree_INSTALL_DIR}/include/AnalysisTree:${ET_YAML_INC}")
set(ET_TASK_ENV "DYLD_LIBRARY_PATH=${ET_LIB_PATH};LD_LIBRARY_PATH=${ET_LIB_PATH};ROOT_INCLUDE_PATH=${ET_INC_PATH}" PARENT_SCOPE)
