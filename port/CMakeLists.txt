# j2me-engine: the bytecode-to-C translator (j2c) and the Java/J2ME runtime library.
# A game build adds its translated sources with j2me_add_game() (cmake/j2me.cmake).
cmake_minimum_required(VERSION 3.16)
project(j2me_engine C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include(cmake/warnings.cmake)

add_executable(j2c
    tools/j2c/main.c
    tools/j2c/classfile.c
    tools/j2c/util.c
    tools/j2c/program.c
    tools/j2c/optable.c
    tools/j2c/flow.c
    tools/j2c/emit_method.c
    tools/j2c/emit_ops.c
    tools/j2c/emit_obj.c
    tools/j2c/emit_class.c
    tools/j2c/emit_header.c
    src/jar/zip.c
    src/jar/inflate.c
)
j2me_warnings(j2c)

# The Java / J2ME runtime: core (rt), java.lang / java.util / java.io (java), MIDP and stubs (midp).
add_library(j2me_rt STATIC
    src/rt/rt_gc.c
    src/rt/rt_class.c
    src/rt/rt_exc.c
    src/rt/rt_string.c
    src/rt/rt_platform.c
    src/rt/rt_main.c
    src/java/jl_object.c
    src/java/jl_number.c
    src/java/jl_string.c
    src/java/jl_string2.c
    src/java/jl_buffer.c
    src/java/jl_throwable.c
    src/java/jl_system.c
    src/java/ju_vector.c
    src/java/ju_hashtable.c
    src/java/jio_input.c
    src/java/jio_data_in.c
    src/java/jio_output.c
    src/midp/midlet.c
    src/midp/stub_lcdui.c
    src/midp/stub_graphics.c
    src/midp/stub_device.c
    src/midp/stub_m3g.c
    src/jar/zip.c
    src/jar/inflate.c
)
target_include_directories(j2me_rt PUBLIC src/rt src/java src/midp)
j2me_warnings(j2me_rt)

# MMAPI, RMS and DeviceControl (src/media, src/rms, src/device), with optional SDL2 audio and TinySoundFont.
include(cmake/media.cmake)
j2me_add_media(j2me_rt)

include(cmake/j2me.cmake)
