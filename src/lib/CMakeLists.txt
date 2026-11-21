# libEventTag: everything the tools share (EventTagger::EventTag): config, tag format, encode/decode,
# input helpers. Needs ROOT, AnalysisTreeBase and yaml-cpp, but not AnalysisTreeInfra/TaskManager.
set(ET_LIB_HEADERS
  EventTagConfig.hpp   # Tag, Config, ReadConfig
  EventTagFormat.hpp   # FormatTag, ParseTag, TagDistance
  EventTagDecode.hpp   # DecodedTag, DecodeBin, Decode, Describe
  EventTagInput.hpp    # ReadFileList, FindTree, TreeBranchName, ReadField, ResolveFields, AttachHeaders
  EventTagEncode.hpp)  # EncodeValues, EncodeFile

add_library(EventTag SHARED
  EventTagConfig.cpp
  EventTagFormat.cpp
  EventTagDecode.cpp
  EventTagInput.cpp
  EventTagEncode.cpp)
add_library(EventTagger::EventTag ALIAS EventTag)
target_compile_features(EventTag PUBLIC cxx_std_17)
target_include_directories(EventTag PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
  $<INSTALL_INTERFACE:${EVENTTAGGER_INSTALL_INCLUDEDIR}>)
target_link_directories(EventTag PUBLIC ${ROOT_LIBRARY_DIR})  # AnalysisTree exports bare "EG"
target_link_libraries(EventTag
  PUBLIC AnalysisTreeBase ROOT::Core ROOT::RIO ROOT::Tree
  PRIVATE ${EVENTTAGGER_YAML_TARGET})  # yaml-cpp only in EventTagConfig.cpp
set_target_properties(EventTag PROPERTIES
  BUILD_RPATH "${AnalysisTree_LIBRARY_DIR}"
  INSTALL_RPATH "${AnalysisTree_LIBRARY_DIR};${EVENTTAGGER_ORIGIN}"
  LIBRARY_OUTPUT_DIRECTORY "${EVENTTAGGER_OUTPUT_DIR}"
  EXPORT_NAME EventTag)

install(TARGETS EventTag EXPORT EventTaggerTargets
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${ET_LIB_HEADERS} DESTINATION ${EVENTTAGGER_INSTALL_INCLUDEDIR})
