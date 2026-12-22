# Build of one game: the C that j2c wrote from the user's JAR plus the engine, as <GAME_NAME>.exe in <GAME_OUT>.
# Driven by build.bat:  cmake -S port/cmake/game -B <dir> -DENGINE_PORT=<engine>/port -DGAME_NAME=<name>
#                       -DGAME_GEN=<folder of the generated C> -DGAME_OUT=<folder of the executable>
#                       [-DGAME_JAR=<jar> -DGAME_VERSION=<a.b.c> -DGAME_COPYRIGHT=<text>] (Windows resources)
#                       [-DGAME_SCREEN=<WxH>] (screen of a game whose manifest does not give it)
#                       [-DGAME_SOUNDFONT=<file.sf2>] (reduced to the samples the game plays, next to the executable)
# The generated C is never committed (see j2me.cmake).
cmake_minimum_required(VERSION 3.16)
project(j2me_game C)
if(WIN32)
    enable_language(RC) # resources of the executable (j2icon): windres with GCC, rc with MSVC
endif()

foreach(var ENGINE_PORT GAME_NAME GAME_GEN GAME_OUT)
    if(NOT ${var})
        message(FATAL_ERROR "${var} is not set")
    endif()
endforeach()

include(${ENGINE_PORT}/cmake/release.cmake)
add_subdirectory(${ENGINE_PORT} engine)
if(GAME_SCREEN AND TARGET j2me_midp)
    target_compile_definitions(j2me_midp PRIVATE LCD_GAME_SCREEN="${GAME_SCREEN}")
endif()
j2me_add_game(${GAME_NAME} "${GAME_GEN}" JAR "${GAME_JAR}" VERSION "${GAME_VERSION}" COPYRIGHT "${GAME_COPYRIGHT}")
# One folder for the executable with every generator (Visual Studio would add Release\ or Debug\)
set_target_properties(${GAME_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${GAME_OUT}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${GAME_OUT}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${GAME_OUT}")
if(GAME_SOUNDFONT)
    j2me_game_soundfont(${GAME_NAME} "${GAME_JAR}" "${GAME_SOUNDFONT}" "${GAME_OUT}")
endif()
