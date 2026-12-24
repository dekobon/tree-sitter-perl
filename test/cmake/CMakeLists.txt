cmake_minimum_required(VERSION 3.13)
project(PerlConsumer LANGUAGES C)

# Simulate a sibling grammar that already owns these global helper targets.
add_custom_target(ts-generate)
add_custom_target(ts-test)
set(BUILD_SHARED_LIBS OFF)
add_subdirectory(../.. perl)

add_executable(coexist ../coexist.c ../../src/parser.c ../../src/scanner.c)
target_include_directories(coexist PRIVATE ../../src)
target_link_libraries(coexist PRIVATE dekobon::tree-sitter-perl)
