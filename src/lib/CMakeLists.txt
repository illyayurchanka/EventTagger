set(ET_LIB_HEADERS
  EventTagConfig.hpp
  EventTagFormat.hpp
  EventTagDecode.hpp
  EventTagInput.hpp
  EventTagEncode.hpp)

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
target_link_directories(EventTag PUBLIC ${ROOT_LIBRARY_DIR})
target_link_libraries(EventTag
  PUBLIC AnalysisTreeBase ROOT::Core ROOT::RIO ROOT::Tree
  PRIVATE ${EVENTTAGGER_YAML_TARGET})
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
