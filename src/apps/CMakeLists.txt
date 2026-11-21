# Command-line front ends of libEventTag: argv parsing and printing only.
# et_app(<name> [extra sources...] [LIBS libs...])
function(et_app name)
  cmake_parse_arguments(ARG "" "" "LIBS" ${ARGN})
  add_executable(${name} ${name}.cpp ${ARG_UNPARSED_ARGUMENTS})
  target_link_directories(${name} PRIVATE ${ROOT_LIBRARY_DIR})  # AnalysisTree exports bare "EG"
  target_link_libraries(${name} PRIVATE EventTagger::EventTag ${ARG_LIBS})
  set_target_properties(${name} PROPERTIES
    BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}"
    INSTALL_RPATH "${AnalysisTree_LIBRARY_DIR};${EVENTTAGGER_ORIGIN}/${EVENTTAGGER_BIN_TO_LIB}"
    RUNTIME_OUTPUT_DIRECTORY "${EVENTTAGGER_OUTPUT_DIR}")
  install(TARGETS ${name} EXPORT EventTaggerTargets RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endfunction()

et_app(EventTagEncoder)                     # tag -> evtag.<input> files
et_app(EventTagDecoder)                     # tag text -> value intervals
et_app(EventTagViz EventTagDraw.cpp LIBS ROOT::Hist ROOT::Gpad ROOT::Graf)  # binning drawn over the data; plots in EventTagDraw.*
