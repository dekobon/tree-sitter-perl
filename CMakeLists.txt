cmake_minimum_required(VERSION 3.13)

project(dekobon-tree-sitter-perl
        VERSION "2.0.0"
        DESCRIPTION "Perl grammar for Tree-sitter"
        HOMEPAGE_URL "https://github.com/dekobon/tree-sitter-perl"
        LANGUAGES C)

option(BUILD_SHARED_LIBS "Build using shared libraries" ON)
option(TREE_SITTER_REUSE_ALLOCATOR "Reuse the library allocator" OFF)

file(STRINGS "src/parser.c" ABI_DEFINE REGEX "^#define LANGUAGE_VERSION [0-9]+$" LIMIT_COUNT 1)
string(REGEX MATCH "[0-9]+$" BUNDLED_ABI "${ABI_DEFINE}")
set(TREE_SITTER_ABI_VERSION "${BUNDLED_ABI}" CACHE STRING "Tree-sitter ABI version")
if(NOT TREE_SITTER_ABI_VERSION MATCHES "^[0-9]+$")
  message(FATAL_ERROR "TREE_SITTER_ABI_VERSION must be an integer")
endif()

include(GNUInstallDirs)

find_program(TREE_SITTER_CLI tree-sitter DOC "Tree-sitter CLI")

set(PARSER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
if(NOT TREE_SITTER_ABI_VERSION STREQUAL BUNDLED_ABI)
  if(NOT TREE_SITTER_CLI)
    message(FATAL_ERROR "Changing the bundled ABI (${BUNDLED_ABI}) requires the Tree-sitter CLI")
  endif()
  # Keep alternate ABIs out of the sources shared by the other bindings.
  set(PARSER_DIR "${CMAKE_CURRENT_BINARY_DIR}/abi-${TREE_SITTER_ABI_VERSION}")
  add_custom_command(OUTPUT "${PARSER_DIR}/parser.c"
                     COMMAND "${TREE_SITTER_CLI}" generate --abi=${TREE_SITTER_ABI_VERSION}
                             --output "${PARSER_DIR}" src/grammar.json
                     DEPENDS src/grammar.json
                     WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
endif()

# Other grammars in a parent project may also define these developer targets.
if(TREE_SITTER_CLI AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  add_custom_target(ts-generate COMMAND "${TREE_SITTER_CLI}" generate
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
  add_custom_target(ts-test COMMAND "${TREE_SITTER_CLI}" test
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

add_library(dekobon-tree-sitter-perl bindings/c/native/language.c bindings/c/native/external.c)
add_library(dekobon::tree-sitter-perl ALIAS dekobon-tree-sitter-perl)
if(NOT TREE_SITTER_ABI_VERSION STREQUAL BUNDLED_ABI)
  add_custom_target(${PROJECT_NAME}-parser DEPENDS "${PARSER_DIR}/parser.c")
  add_dependencies(dekobon-tree-sitter-perl ${PROJECT_NAME}-parser)
endif()
target_include_directories(dekobon-tree-sitter-perl
                           PRIVATE "${PARSER_DIR}"
                           INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/bindings/c>
                                     $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

target_compile_definitions(dekobon-tree-sitter-perl PRIVATE
                           $<$<BOOL:${TREE_SITTER_REUSE_ALLOCATOR}>:TREE_SITTER_REUSE_ALLOCATOR>
                           $<$<CONFIG:Debug>:TREE_SITTER_DEBUG>)

set_target_properties(dekobon-tree-sitter-perl
                      PROPERTIES
                      C_STANDARD 11
                      EXPORT_NAME tree-sitter-perl
                      POSITION_INDEPENDENT_CODE ON
                      SOVERSION "${TREE_SITTER_ABI_VERSION}.${PROJECT_VERSION_MAJOR}"
                      DEFINE_SYMBOL "")

foreach(dir LIBDIR INCLUDEDIR)
  if(IS_ABSOLUTE "${CMAKE_INSTALL_${dir}}")
    set(PC_${dir} "${CMAKE_INSTALL_${dir}}")
  else()
    set(PC_${dir} "\${prefix}/${CMAKE_INSTALL_${dir}}")
  endif()
endforeach()
configure_file(bindings/c/dekobon-tree-sitter-perl.pc.in
               "${CMAKE_CURRENT_BINARY_DIR}/dekobon-tree-sitter-perl.pc" @ONLY)

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bindings/c/dekobon"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/dekobon-tree-sitter-perl.pc"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
install(TARGETS dekobon-tree-sitter-perl EXPORT dekobon-perl
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(EXPORT dekobon-perl NAMESPACE dekobon:: FILE dekobon-tree-sitter-perl-config.cmake
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/dekobon-tree-sitter-perl")

file(GLOB QUERIES queries/*.scm)
install(FILES ${QUERIES}
        DESTINATION "${CMAKE_INSTALL_DATADIR}/dekobon-tree-sitter-perl/queries/perl")
