# j2me_add_game(<target> <dir> [JAR <jar>] [VERSION <a.b.c>] [COPYRIGHT <text>]): an executable from the C that
# j2c wrote in <dir> (j2c_game.h, j2c_entry.c and one file per class), linked with the runtime: with MIDP on SDL2
# (j2me_midp) when SDL2 was found, otherwise with the core runtime only (translator tests). The generated C is
# translated from the user's own JAR and is never committed. When the runtime uses SDL2 the DLL is copied next to
# the executable. On Windows, with JAR, j2icon writes the resources of the executable in <binary dir>/res (icon
# enlarged from the icon of the JAR, version information, manifest): they are derived from the game, never committed.
function(j2me_add_game target dir)
    cmake_parse_arguments(GAME "" "JAR;VERSION;COPYRIGHT" "" ${ARGN})
    file(GLOB game_sources CONFIGURE_DEPENDS "${dir}/*.c")
    add_executable(${target} ${game_sources})
    target_include_directories(${target} PRIVATE "${dir}")
    if(TARGET j2me_midp)
        target_link_libraries(${target} PRIVATE j2me_midp)
    else()
        target_link_libraries(${target} PRIVATE j2me_rt)
    endif()
    j2me_warnings(${target})
    if(TARGET SDL2::SDL2)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL2::SDL2>" "$<TARGET_FILE_DIR:${target}>")
    endif()
    if(WIN32 AND GAME_JAR)
        j2me_game_resources(${target} "${GAME_JAR}" "${GAME_VERSION}" "${GAME_COPYRIGHT}")
    endif()
endfunction()

# Resources of a game executable written by j2icon (needs the RC language: enable_language(RC) in the project).
function(j2me_game_resources target jar version copyright)
    if(NOT version)
        set(version 0.0.0)
    endif()
    set(args "${jar}" --out "${CMAKE_CURRENT_BINARY_DIR}/res" --name ${target} --version "${version}")
    if(copyright)
        list(APPEND args --copyright "${copyright}")
    endif()
    set(rc "${CMAKE_CURRENT_BINARY_DIR}/res/${target}.rc")
    add_custom_command(OUTPUT "${rc}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/res"
        COMMAND j2icon ${args}
        DEPENDS j2icon "${jar}"
        COMMENT "Resources of ${target} from the JAR (icon, version, manifest)" VERBATIM)
    if(MINGW)
        # windres starts gcc through cmd.exe and does not quote names well: with "(" in the path of the project or of the
        # tools it fails. So it runs in the folder of the script, with bare names and the gcc of the PATH
        set(object "${CMAKE_CURRENT_BINARY_DIR}/res/${target}.res.o")
        set(cpp --preprocessor=gcc --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED)
        add_custom_command(OUTPUT "${object}"
            COMMAND ${CMAKE_RC_COMPILER} ${cpp} -O coff ${target}.rc ${target}.res.o
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/res" DEPENDS "${rc}" VERBATIM)
        target_sources(${target} PRIVATE "${object}")
    else()
        target_sources(${target} PRIVATE "${rc}")
    endif()
    if(MSVC)
        target_link_options(${target} PRIVATE /MANIFEST:NO) # the manifest comes from the resource script
    endif()
endfunction()

# <dir>/<file name of font>: the SoundFont with only the samples that the music of the JAR plays (j2sf2), or a copy of
# it when the engine is built without TinySoundFont. It depends on the music of the game: never committed.
function(j2me_game_soundfont target jar font dir)
    get_filename_component(name "${font}" NAME)
    set(out "${dir}/${name}")
    if(TARGET j2sf2)
        set(make_font j2sf2 "${jar}" "${font}" --out "${out}")
        set(tool j2sf2)
    else()
        set(make_font ${CMAKE_COMMAND} -E copy "${font}" "${out}")
        set(tool)
    endif()
    add_custom_command(OUTPUT "${out}" COMMAND ${make_font} DEPENDS ${tool} "${jar}" "${font}"
        COMMENT "SoundFont of ${target}: the samples its music plays" VERBATIM)
    add_custom_target(${target}_soundfont ALL DEPENDS "${out}")
endfunction()
