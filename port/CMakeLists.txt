# j2me-engine: the bytecode-to-C translator (j2c) and the Java/J2ME runtime library.
# A game build adds its translated sources with j2me_add_game() (cmake/j2me.cmake).
cmake_minimum_required(VERSION 3.16)
project(j2me_engine C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include(cmake/warnings.cmake)
include(cmake/release.cmake)

# What every reader of files shares: the byte helpers (bytes.c) and the one DEFLATE codec of the engine (RFC 1951): JAR
# entries for j2c and the runtime, zlib sections and PNG data for the M3G module (src/m3g/CMakeLists.txt defines the same
# target when it is built alone, as by tools/m3gview).
add_library(j2me_deflate STATIC src/jar/bytes.c src/jar/inflate.c src/jar/deflate.c)
target_include_directories(j2me_deflate PUBLIC src/jar)
j2me_warnings(j2me_deflate)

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
)
target_link_libraries(j2c PRIVATE j2me_deflate)
j2me_warnings(j2c)

# Windows resources of a game from its JAR: icon (pixel-art enlargement), version information, manifest.
# No SDL2 needed: it reuses the PNG codec and Scale2x of the M3G module as plain sources.
add_executable(j2icon
    tools/j2icon/j2icon.c
    tools/j2icon/ico_write.c
    tools/j2icon/rc_write.c
    src/icon/icon_image.c
    src/jar/zip.c
    src/jar/manifest.c
    src/m3g/m3g_png.c
    src/m3g/m3g_zlib.c
    src/m3g/m3g_scale2x.c
)
target_include_directories(j2icon PRIVATE src/jar src/icon src/m3g)
target_link_libraries(j2icon PRIVATE j2me_deflate)
j2me_warnings(j2icon)

# The SoundFont of a game: only the samples that the MIDI files of its JAR play. It needs TinySoundFont, like the
# synthesizer (cmake/media.cmake); without it games get the whole SoundFont.
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tsf.h)
    add_executable(j2sf2
        tools/j2sf2/j2sf2.c
        tools/j2sf2/jar_songs.c
        tools/j2sf2/sf2_file.c
        tools/j2sf2/sf2_reduce.c
        tools/j2sf2/tsf_voices.c
        src/media/synth_tsf.c
        src/media/smf.c
        src/jar/zip.c
    )
    target_include_directories(j2sf2 PRIVATE src/jar src/media third_party)
    target_link_libraries(j2sf2 PRIVATE j2me_deflate)
    j2me_warnings(j2sf2)
    j2me_no_warnings(tools/j2sf2/tsf_voices.c)
endif()

# The Java runtime: core (rt), java.lang / java.util / java.io (java), resources of the JAR (jar). It has no
# platform dependency, so the translator tests link it alone.
add_library(j2me_rt STATIC
    src/rt/rt_gc.c
    src/rt/rt_class.c
    src/rt/rt_exc.c
    src/rt/rt_string.c
    src/rt/rt_clock.c
    src/rt/rt_platform.c
    src/rt/rt_main.c
    src/java/jl_object.c
    src/java/jl_number.c
    src/java/jl_string.c
    src/java/jl_string2.c
    src/java/jl_buffer.c
    src/java/jl_throwable.c
    src/java/jl_system.c
    src/java/ju_timer.c
    src/java/ju_vector.c
    src/java/ju_hashtable.c
    src/java/jio_input.c
    src/java/jio_data_in.c
    src/java/jio_output.c
    src/jar/zip.c
    src/jar/manifest.c
)
target_include_directories(j2me_rt PUBLIC src/rt src/java src/midp)
target_link_libraries(j2me_rt PUBLIC j2me_deflate)
j2me_warnings(j2me_rt)

# MIDP on SDL2: the MIDlet launcher, lcdui (window, Graphics, Image with HD, Font, keys, FullCanvas) and the M3G
# classes bound to the M3G module (src/m3gbind). PNG decoding and Scale2x come from the M3G module. Built only
# when SDL2 is found (-DSDL2_DIR=<folder with sdl2-config.cmake>): games need it, the translator tests do not.
find_package(SDL2 QUIET)
if(SDL2_FOUND)
    set_target_properties(SDL2::SDL2 PROPERTIES IMPORTED_GLOBAL TRUE) # j2me_add_game copies its DLL next to the game
    add_subdirectory(src/m3g)
    j2me_warnings(m3g)
    add_library(j2me_midp STATIC
        src/midp/midlet.c
        src/midp/midp_io.c
        src/m3gbind/m3gb_compositing.c
        src/m3gbind/m3gb_object.c
        src/m3gbind/m3gb_scene.c
        src/m3gbind/m3gb_transform.c
        src/m3gbind/m3gb_graphics3d.c
        src/lcdui/lcd_config.c
        src/lcdui/lcd_display.c
        src/lcdui/lcd_font.c
        src/lcdui/lcd_form.c
        src/lcdui/lcd_gamecanvas.c
        src/lcdui/lcd_glyphs.c
        src/lcdui/lcd_graphics.c
        src/lcdui/lcd_hd.c
        src/lcdui/lcd_high.c
        src/lcdui/lcd_icon.c
        src/icon/icon_image.c
        src/lcdui/lcd_image.c
        src/lcdui/lcd_keys.c
        src/lcdui/lcd_list.c
        src/lcdui/lcd_mouse.c
        src/lcdui/lcd_pointer.c
        src/lcdui/lcd_nokia.c
        src/lcdui/lcd_loop.c
        src/lcdui/lcd_raster.c
        src/lcdui/lcd_region.c
        src/lcdui/lcd_soft.c
        src/lcdui/lcd_script.c
        src/lcdui/lcd_window.c
    )
    target_include_directories(j2me_midp PUBLIC src/lcdui src/m3gbind src/icon)
    target_link_libraries(j2me_midp PUBLIC j2me_rt m3g SDL2::SDL2)
    j2me_warnings(j2me_midp)
endif()

# MMAPI, RMS and DeviceControl (src/media, src/rms, src/device), with optional SDL2 audio and TinySoundFont.
include(cmake/media.cmake)
j2me_add_media(j2me_rt)

include(cmake/j2me.cmake)
