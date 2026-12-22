# Harness of the device tests: one executable per test class translated by j2c into ${GEN_ROOT}/<name>.
# Driven by run-device-tests.ps1. Optional: -DCMAKE_PREFIX_PATH=<SDL2> makes the engine play through SDL2.
# A test that imports javax.microedition.lcdui needs the MIDP layer (j2me_midp), which the engine builds only with
# SDL2: without it the test is not built and its name goes to skipped.txt in the build folder.
cmake_minimum_required(VERSION 3.16)
project(j2me_device_tests C)

include(${ENGINE_PORT}/cmake/release.cmake)
add_subdirectory(${ENGINE_PORT} engine)

file(WRITE "${CMAKE_BINARY_DIR}/skipped.txt" "")
foreach(test ${TESTS})
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/${test}.java" lcdui REGEX "^import javax\\.microedition\\.lcdui\\.")
    if(lcdui AND NOT TARGET j2me_midp)
        message(STATUS "device test ${test} skipped: lcdui needs SDL2")
        file(APPEND "${CMAKE_BINARY_DIR}/skipped.txt" "${test}\n")
        continue()
    endif()
    j2me_add_game(test_${test} "${GEN_ROOT}/${test}")
endforeach()
