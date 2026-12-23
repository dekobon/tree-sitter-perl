cmake_minimum_required(VERSION 3.13)

project(tree-sitter-perl
        VERSION "1.1.2"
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

if(TREE_SITTER_CLI)
  add_custom_target(ts-generate COMMAND "${TREE_SITTER_CLI}" generate
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
  add_custom_target(ts-test COMMAND "${TREE_SITTER_CLI}" test
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()

add_library(tree-sitter-perl "${PARSER_DIR}/parser.c" src/scanner.c)
target_include_directories(tree-sitter-perl
                           PRIVATE "${PARSER_DIR}"
                           INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/bindings/c>
                                     $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

target_compile_definitions(tree-sitter-perl PRIVATE
                           $<$<BOOL:${TREE_SITTER_REUSE_ALLOCATOR}>:TREE_SITTER_REUSE_ALLOCATOR>
                           $<$<CONFIG:Debug>:TREE_SITTER_DEBUG>)

set_target_properties(tree-sitter-perl
                      PROPERTIES
                      C_STANDARD 11
                      POSITION_INDEPENDENT_CODE ON
                      SOVERSION "${TREE_SITTER_ABI_VERSION}.${PROJECT_VERSION_MAJOR}"
                      DEFINE_SYMBOL "")

configure_file(bindings/c/tree-sitter-perl.pc.in
               "${CMAKE_CURRENT_BINARY_DIR}/tree-sitter-perl.pc" @ONLY)

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bindings/c/tree_sitter"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/tree-sitter-perl.pc"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
install(TARGETS tree-sitter-perl
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}")

file(GLOB QUERIES queries/*.scm)
install(FILES ${QUERIES}
        DESTINATION "${CMAKE_INSTALL_DATADIR}/tree-sitter/queries/perl")
