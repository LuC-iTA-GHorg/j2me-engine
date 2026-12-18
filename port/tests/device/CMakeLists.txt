# Harness of the device tests: one executable per test class translated by j2c into ${GEN_ROOT}/<name>.
# Driven by run-device-tests.ps1. Optional: -DCMAKE_PREFIX_PATH=<SDL2> makes the engine play through SDL2.
cmake_minimum_required(VERSION 3.16)
project(j2me_device_tests C)

add_subdirectory(${ENGINE_PORT} engine)

foreach(test ${TESTS})
    j2me_add_game(test_${test} "${GEN_ROOT}/${test}")
endforeach()
