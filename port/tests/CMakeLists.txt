# Harness of the translator tests: one executable per test class translated by j2c into ${GEN_ROOT}/<name>.
# Driven by run-tests.ps1, which compiles the Java tests, translates them and compares the output with `java`.
cmake_minimum_required(VERSION 3.16)
project(j2me_tests C)

include(${ENGINE_PORT}/cmake/release.cmake)
add_subdirectory(${ENGINE_PORT} engine)

foreach(test ${TESTS})
    j2me_add_game(test_${test} "${GEN_ROOT}/${test}")
endforeach()
